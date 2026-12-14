#!/usr/bin/env python3
"""
Integration tests for webserv.

Starts the real ./webserv binary with tests/integration/configs/itest.conf,
sends real HTTP requests over TCP and checks status codes, bodies and
side effects (files on disk). Nothing is mocked.

Usage (from the repo root):
    python3 tests/integration/run.py           # fast suite (pre-push hook)
    python3 tests/integration/run.py --slow    # + slow cases like CGI timeout (CI)
    python3 tests/integration/run.py -k post   # only tests whose name contains "post"

Exit code: 0 if everything passed, 1 otherwise.
Standard library only, so it runs on macOS and on the CI runner as is.
"""
import argparse
import hashlib
import http.client
import os
import shutil
import socket
import subprocess
import sys
import threading
import time
from pathlib import Path

# --------------------------------------------------------------------------- #
#                                  Settings                                   #
# --------------------------------------------------------------------------- #

REPO = Path(__file__).resolve().parents[2]  # tests/integration/run.py -> repo
HERE = REPO / "tests" / "integration"
BINARY = REPO / "webserv"
CONFIG = HERE / "configs" / "itest.conf"
LOG_FILE = HERE / "webserv.log"
GENERATED_DIR = HERE / "www" / "generated"   # big test files, created if missing, git-ignored
BIG_FILE = GENERATED_DIR / "big.bin"
BIG_FILE_SIZE = 5_000_000
BROKEN_CONFIGS = HERE / "configs" / "broken"
TIMEOUT = 5            # seconds per request (CGI timeout test overrides it)


def read_config(path):
    """
    itest.conf is the single source of truth: host, port, body limit and
    upload dir are read from it, so run.py and the config cannot drift apart.

    Returns one dict per server block, in file order. Works because our test
    config has one directive per line ("listen 18080;") and "server" alone on
    its line. Inside a block the first occurrence of a directive wins.
    """
    servers = []
    for line in path.read_text().splitlines():
        words = line.split("#")[0].split()       # drop comment, split into words
        if words == ["server"]:                  # a new server block starts
            servers.append({})
        elif len(words) == 2 and servers:        # "listen 18080;"
            name, value = words[0], words[1].rstrip(";")
            servers[-1].setdefault(name, value)  # keep the first occurrence
    if len(servers) < 2:
        sys.exit(f"expected 2 server blocks in {path.relative_to(REPO)}, found {len(servers)}")
    return servers


def get(server, name):
    if name not in server:
        sys.exit(f"'{name}' not found in a server block of {CONFIG.relative_to(REPO)}")
    return server[name]


_main, _second = read_config(CONFIG)[:2]
HOST = get(_main, "hostname")
PORT = int(get(_main, "listen"))
MAX_BODY = int(get(_main, "client_max_body_size"))
UPLOAD_DIR = REPO / get(_main, "upload_store")
PORT_2 = int(get(_second, "listen"))
MAX_BODY_2 = int(get(_second, "client_max_body_size"))


# --------------------------------------------------------------------------- #
#                             Tiny test framework                             #
# --------------------------------------------------------------------------- #

TESTS = []


def test(area, desc, slow=False):
    """
    Register a function as a test case.
    area: short label shown in the output (GET, POST, DELETE, CGI, ROBUST)
    desc: what is checked, in human words
    slow: skipped unless run.py --slow
    """
    def wrap(fn):
        TESTS.append((fn, area, desc, slow))
        return fn
    return wrap


class Fail(Exception):
    pass


def check(cond, msg):
    if not cond:
        raise Fail(msg)


def check_status(got, expected):
    allowed = expected if isinstance(expected, tuple) else (expected,)
    check(got in allowed, f"expected status {' or '.join(map(str, allowed))}, got {got}")

# --------------------------------------------------------------------------- #
#                                HTTP helpers                                 #
# --------------------------------------------------------------------------- #


def request(method, path, body=None, headers=None, timeout=TIMEOUT, port=None):
    """
    Normal well-formed request. Returns (status, headers dict, body bytes).
    port: PORT (server 1) by default, PORT_2 for server 2.
    """
    conn = http.client.HTTPConnection(HOST, port or PORT, timeout=timeout)
    try:
        conn.request(method, path, body=body, headers=headers or {})
        resp = conn.getresponse()
        return resp.status, {k.lower(): v for k, v in resp.getheaders()}, resp.read()
    finally:
        conn.close()


def raw(parts, delay=0.0, timeout=TIMEOUT):
    """
    Send raw bytes, possibly split into several send() calls with a pause
    between them. Needed for things http.client refuses to do: broken
    requests, a request arriving in pieces, etc.
    Returns one full response. The server keeps HTTP/1.1 connections open,
    so we can't wait for it to close.
    """
    with socket.create_connection((HOST, PORT), timeout=timeout) as s:
        for part in parts:
            s.sendall(part)
            if delay:
                time.sleep(delay)
        return read_response(s)


def read_response(s):
    """Read headers up to the blank line, then Content-Length bytes of body."""
    data = b""
    while b"\r\n\r\n" not in data:
        chunk = s.recv(65536)
        if not chunk:
            return data                 # server closed before headers ended
        data += chunk
    head, _, body = data.partition(b"\r\n\r\n")
    length = 0
    for line in head.split(b"\r\n")[1:]:
        name, _, value = line.partition(b":")
        if name.strip().lower() == b"content-length":
            length = int(value.strip())
    while len(body) < length:
        chunk = s.recv(65536)
        if not chunk:
            break
        body += chunk
    return head + b"\r\n\r\n" + body


def status_of(raw_response):
    """b'HTTP/1.1 404 Not Found\\r\\n...' -> 404"""
    check(raw_response.startswith(b"HTTP/1."), f"no status line in response: {raw_response[:80]!r}")
    return int(raw_response.split(b" ", 2)[1])


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def request_cookies(path, cookie=None, port=None):
    """
    GET that keeps every Set-Cookie of the response: request() turns headers
    into a dict, and a dict keeps only one of several Set-Cookie lines.
    cookie: value for the Cookie request header, None = send no Cookie at all.
    Returns (status, list of Set-Cookie values, body bytes).
    """
    conn = http.client.HTTPConnection(HOST, port or PORT, timeout=TIMEOUT)
    try:
        conn.request("GET", path, headers={} if cookie is None else {"Cookie": cookie})
        resp = conn.getresponse()
        set_cookies = [v for k, v in resp.getheaders() if k.lower() == "set-cookie"]
        return resp.status, set_cookies, resp.read()
    finally:
        conn.close()


def session_id_of(set_cookies):
    """'session_id=<id>; Path=/' among Set-Cookie values -> '<id>', or None."""
    for value in set_cookies:
        name, _, rest = value.partition("=")
        if name.strip() == "session_id":
            return rest.split(";")[0].strip()
    return None


def new_session(path="/", port=None):
    """A first-time client: returns the session id the server gave it."""
    _, set_cookies, _ = request_cookies(path, port=port)
    sid = session_id_of(set_cookies)
    check(sid is not None, f"no session_id cookie for a new client: {set_cookies}")
    return sid

# --------------------------------------------------------------------------- #
#                                  Test cases                                 #
# --------------------------------------------------------------------------- #

# ---- GET ---- #

@test("GET", "index is served")
def get_index():
    r"""curl -i http://127.0.0.1:18080/                  # 200, body has itest-index"""
    status, _, body = request("GET", "/")
    check_status(status, 200)
    check(b"itest-index" in body, "index.html content not served")


@test("GET", "missing file → 404")
def get_missing_file_is_404():
    r"""curl -i http://127.0.0.1:18080/does-not-exist.html"""
    status, _, _ = request("GET", "/does-not-exist.html")
    check_status(status, 404)


@test("GET", "unknown method (PUT) is rejected")
def unknown_method_is_rejected():
    r"""curl -i -X PUT http://127.0.0.1:18080/          # 400 / 405 / 501"""
    status, _, _ = request("PUT", "/")
    check_status(status, (400, 405, 501))

@test("GET", "custom error page is served")
def custom_error_page():
    r"""curl -i http://127.0.0.1:18080/does-not-exist.html    # body = www/errors/404.html"""
    status, _, body = request("GET", "/does-not-exist.html")
    check_status(status, 404)
    expected = (HERE / "www" / "errors" / "404.html").read_bytes()
    check(body == expected, f"body is not the custom error page: {body[:80]!r}")


@test("GET", "redirect → 302 with Location")
def redirect():
    r"""curl -i http://127.0.0.1:18080/old     # 302, Location: /index.html"""
    status, headers, _ = request("GET", "/old")
    check_status(status, 302)
    check(headers.get("location") == "/index.html", f"wrong Location: {headers.get('location')!r}")


@test("GET", "path traversal is refused")
def path_traversal():
    r"""curl -i --path-as-is http://127.0.0.1:18080/../../../../etc/passwd     # 400 / 403 / 404"""
    resp = raw([b"GET /../../../../etc/passwd HTTP/1.1\r\nHost: localhost\r\n\r\n"])
    check(status_of(resp) in (400, 403, 404), f"expected 400/403/404, got {status_of(resp)}")
    check(b"root:" not in resp, "/etc/passwd was served")


@test("GET", "5 MB file arrives intact")
def big_file():
    r"""
    python3 tests/integration/run.py --prepare     # creates www/generated/big.bin
    curl -s -o /tmp/big.out http://127.0.0.1:18080/generated/big.bin
    cmp /tmp/big.out tests/integration/www/generated/big.bin && echo SAME
    """
    status, _, body = request("GET", "/generated/big.bin", timeout=15)
    check_status(status, 200)
    check(len(body) == BIG_FILE_SIZE, f"got {len(body)} bytes, expected {BIG_FILE_SIZE}")
    check(body == BIG_FILE.read_bytes(), "content differs from the file on disk")


# ---- POST upload ---- #

@test("POST", "upload saves exact bytes")
def post_upload_creates_file_with_same_bytes():
    r"""
    head -c 2048 /dev/urandom > /tmp/rt.bin
    curl -i -X POST -H 'Content-Disposition: attachment; filename="roundtrip.bin"' --data-binary @/tmp/rt.bin http://127.0.0.1:18080/upload
    cmp /tmp/rt.bin tests/integration/tmp_upload/roundtrip.bin && echo SAME
    """
    payload = os.urandom(2048)  # binary on purpose: catches '\0' / text-mode bugs
    status, _, _ = request("POST", "/upload", body=payload,
                           headers={"Content-Disposition": 'attachment; filename="roundtrip.bin"'})
    check_status(status, 201)
    saved = UPLOAD_DIR / "roundtrip.bin"
    check(saved.exists(), f"{saved.relative_to(REPO)} was not created")
    check(saved.read_bytes() == payload, "uploaded file differs from what was sent")


@test("POST", "upload without filename creates a file")
def post_upload_without_filename_still_creates_a_file():
    r"""
    curl -i -X POST --data-binary "no filename given" http://127.0.0.1:18080/upload
    ls tests/integration/tmp_upload       # one new file
    """
    before = set(UPLOAD_DIR.iterdir())
    status, _, _ = request("POST", "/upload", body=b"no filename given")
    check_status(status, 201)
    new = set(UPLOAD_DIR.iterdir()) - before
    check(len(new) == 1, f"expected 1 new file in upload dir, found {len(new)}")


@test("POST", "POST outside upload location is refused")
def post_where_upload_is_not_allowed():
    r"""curl -i -X POST -d x http://127.0.0.1:18080/index.html     # 403 / 405"""
    status, _, _ = request("POST", "/index.html", body=b"x")
    check_status(status, (403, 405))


@test("POST", "body over limit → 413")
def post_body_over_limit_is_413():
    r"""head -c 100001 /dev/zero | curl -i -X POST --data-binary @- http://127.0.0.1:18080/upload"""
    status, _, _ = request("POST", "/upload", body=b"a" * (MAX_BODY + 1))
    check_status(status, 413)


@test("POST", "filename with ../ is refused")
def post_upload_rejects_dotdot_filename():
    r"""
    curl -i -X POST -H 'Content-Disposition: attachment; filename="../evil.txt"' --data-binary evil http://127.0.0.1:18080/upload
    ls tests/integration/evil.txt         # must not exist
    """
    status, _, _ = request("POST", "/upload", body=b"evil",
                           headers={"Content-Disposition": 'attachment; filename="../evil.txt"'})
    check_status(status, (400, 403))
    check(not (HERE / "evil.txt").exists(), "file escaped the upload dir")

# ---- DELETE ---- #

@test("DELETE", "removes file")
def delete_removes_file():
    r"""
    echo bye > tests/integration/tmp_upload/to_delete.txt
    curl -i -X DELETE http://127.0.0.1:18080/upload/to_delete.txt     # 200 / 204, file is gone
    """
    target = UPLOAD_DIR / "to_delete.txt"
    target.write_text("bye")  # created directly, so this test does not depend on POST
    status, _, _ = request("DELETE", "/upload/to_delete.txt")
    check_status(status, (200, 202, 204))
    check(not target.exists(), "file still exists after DELETE")


@test("DELETE", "missing file → 404")
def delete_missing_file_is_404():
    r"""curl -i -X DELETE http://127.0.0.1:18080/upload/nope.txt"""
    status, _, _ = request("DELETE", "/upload/nope.txt")
    check_status(status, 404)

# ---- CGI ---- #

@test("CGI", "GET with query string")
def cgi_get():
    r"""curl -i "http://127.0.0.1:18080/cgi-bin/hello.py?name=itest"     # hello itest"""
    status, _, body = request("GET", "/cgi-bin/hello.py?name=itest")
    check_status(status, 200)
    check(b"hello itest" in body, f"unexpected CGI output: {body[:100]!r}")

@test("CGI", "PATH_INFO is split from script path")
def cgi_path_info():
    r"""curl -i http://127.0.0.1:18080/cgi-bin/path_info.py/extra/path     # PATH_INFO=/extra/path"""
    status, _, body = request("GET", "/cgi-bin/path_info.py/extra/path")
    check_status(status, 200)
    check(b"PATH_INFO=/extra/path\n" in body, f"wrong PATH_INFO: {body[:200]!r}")
    check(b"SCRIPT_NAME=/cgi-bin/path_info.py\n" in body, f"tail leaked into SCRIPT_NAME: {body[:200]!r}")

@test("CGI", "repeated slashes still run the script")
def cgi_repeated_slashes():
    r"""curl -i --path-as-is http://127.0.0.1:18080//cgi-bin//path_info.py/extra/path     # same output as without //"""
    status, _, body = request("GET", "//cgi-bin//path_info.py/extra/path")
    check_status(status, 200)
    check(b"import os" not in body, f"script source code was served: {body[:200]!r}")
    check(b"PATH_INFO=/extra/path\n" in body, f"wrong PATH_INFO: {body[:200]!r}")
    check(b"SCRIPT_NAME=/cgi-bin/path_info.py\n" in body, f"slashes not collapsed in SCRIPT_NAME: {body[:200]!r}")

@test("CGI", "POST body reaches script")
def cgi_post_body_reaches_script():
    r"""
    curl -i -d "a=1&b=2" http://127.0.0.1:18080/cgi-bin/echo_body.py
    printf 'a=1&b=2' | shasum -a 256      # sha256 must match
    """
    payload = b"a=1&b=2"
    status, _, body = request("POST", "/cgi-bin/echo_body.py", body=payload)
    check_status(status, 200)
    check(sha256(payload).encode() in body, f"script got a different body: {body[:200]!r}")


@test("CGI", "chunked body is decoded")
def cgi_post_chunked_body():
    r"""
    (printf 'POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\nE\r\n chunked world\r\n0\r\n\r\n'; sleep 1) | nc 127.0.0.1 18080
    printf 'hello chunked world' | shasum -a 256
    """
    payload = b"hello chunked world"
    req = (b"POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\n"
           b"Transfer-Encoding: chunked\r\n\r\n"
           b"5\r\nhello\r\n" b"E\r\n chunked world\r\n" b"0\r\n\r\n")
    resp = raw([req])
    check(status_of(resp) == 200, f"expected 200, got {status_of(resp)}")
    check(sha256(payload).encode() in resp, "chunks were not glued together correctly")


@test("CGI", "90 KB body sent in pieces")
def cgi_post_large_body_in_pieces():
    r"""
    head -c 90000 /dev/urandom > /tmp/body.bin
    curl -i --limit-rate 30k --data-binary @/tmp/body.bin http://127.0.0.1:18080/cgi-bin/echo_body.py   # slow send -> many recv()
    shasum -a 256 /tmp/body.bin
    """
    # ~90 KB sent in 30 separate send() calls -> many partial recv() on the server
    payload = os.urandom(90_000)
    head = (f"POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\n"
            f"Content-Length: {len(payload)}\r\n\r\n").encode()
    step = 3000
    parts = [head] + [payload[i:i + step] for i in range(0, len(payload), step)]
    resp = raw(parts, delay=0.01)
    check(status_of(resp) == 200, f"expected 200, got {status_of(resp)}")
    check(sha256(payload).encode() in resp, "body was corrupted or truncated on the way to CGI")


@test("CGI", "Status header from script is used")
def cgi_status_from_script():
    r"""curl -i http://127.0.0.1:18080/cgi-bin/status_404.py     # 404, <h1>itest-cgi-404</h1>"""
    status, _, body = request("GET", "/cgi-bin/status_404.py")
    check_status(status, 404)
    check(b"itest-cgi-404" in body, f"script body not passed through: {body[:80]!r}")


@test("CGI", "output without headers → 502")
def cgi_no_headers():
    r"""curl -i http://127.0.0.1:18080/cgi-bin/no_headers.py"""
    status, _, _ = request("GET", "/cgi-bin/no_headers.py")
    check_status(status, 502)


@test("CGI", "crashing script → 502")
def cgi_crash():
    r"""curl -i http://127.0.0.1:18080/cgi-bin/divide_by_zero.py"""
    status, _, _ = request("GET", "/cgi-bin/divide_by_zero.py")
    check_status(status, 502)


@test("CGI", "other clients served while CGI is slow")
def cgi_does_not_block_server():
    r"""
    curl -s http://127.0.0.1:18080/cgi-bin/slow.py &     # takes 2 s
    curl -s -o /dev/null -w "%{time_total}s\n" http://127.0.0.1:18080/     # must be fast
    """
    slow = {}

    def call_slow():
        slow["status"], _, slow["body"] = request("GET", "/cgi-bin/slow.py")

    t = threading.Thread(target=call_slow)
    t.start()
    time.sleep(0.3)                       # make sure the CGI is already running
    start = time.time()
    status, _, _ = request("GET", "/")
    elapsed = time.time() - start
    t.join()
    check_status(status, 200)
    check(elapsed < 1.0, f"GET / took {elapsed:.1f} s while CGI was running - event loop is blocked")
    check(slow.get("status") == 200 and b"slow done" in slow.get("body", b""), "slow CGI itself failed")


@test("CGI", "infinite loop → 504", slow=True)
def cgi_infinite_loop_times_out():
    r"""curl -i --max-time 30 http://127.0.0.1:18080/cgi-bin/infinite.py     # 504 after ~20 s"""
    # kCgiTimeout is 20 s in connection.hpp
    resp = raw([b"GET /cgi-bin/infinite.py HTTP/1.1\r\nHost: localhost\r\n\r\n"], timeout=30)
    check(status_of(resp) == 504, f"expected 504, got {status_of(resp)}")

# ---- Cookies & sessions ---- #

@test("COOKIE", "new client gets session_id (32 hex, Path=/)")
def cookie_new_client_gets_session_id():
    r"""curl -i http://127.0.0.1:18080/                 # Set-Cookie: session_id=<32 hex>; Path=/"""
    status, set_cookies, _ = request_cookies("/")
    check_status(status, 200)
    sid = session_id_of(set_cookies)
    check(sid is not None, f"no session_id in Set-Cookie: {set_cookies}")
    check(len(sid) == 32 and all(c in "0123456789abcdef" for c in sid), f"bad id format: {sid!r}")
    check(any("Path=/" in v for v in set_cookies if v.startswith("session_id=")), "no Path=/ on session_id")


@test("COOKIE", "returning client keeps session, no new Set-Cookie")
def cookie_returning_client_same_session():
    r"""curl -i -c jar.txt http://127.0.0.1:18080/
    curl -i -b jar.txt http://127.0.0.1:18080/          # no Set-Cookie (new TCP connection, same session)"""
    sid = new_session()
    _, set_cookies, _ = request_cookies("/", cookie=f"session_id={sid}")
    check(session_id_of(set_cookies) is None, f"known session got a new cookie: {set_cookies}")


@test("COOKIE", "two clients get different ids")
def cookie_two_clients_differ():
    r"""curl -i -c jar1.txt http://127.0.0.1:18080/
    curl -i -c jar2.txt http://127.0.0.1:18080/          # other session_id"""
    check(new_session() != new_session(), "two new clients got the same id")


@test("COOKIE", "session_id found among other cookies and spaces")
def cookie_found_among_others():
    r"""curl -i -H "Cookie: theme=dark;  session_id = <id> ; lang=uk" http://127.0.0.1:18080/   # no Set-Cookie"""
    sid = new_session()
    _, set_cookies, _ = request_cookies("/", cookie=f"theme=dark;  session_id = {sid} ; lang=uk")
    check(session_id_of(set_cookies) is None, f"id not found among other cookies: {set_cookies}")


@test("COOKIE", "garbage Cookie header → new session, no crash")
def cookie_garbage_header():
    r"""curl -i -H 'Cookie: ;;;' http://127.0.0.1:18080/          # 200, new Set-Cookie
    curl -i -H 'Cookie: session_id' http://127.0.0.1:18080/
    curl -i -H 'Cookie: theme=dark' http://127.0.0.1:18080/"""
    for value in ("", ";;;", "session_id", "=", " ; = ; ", "session_id=", "theme=dark",
                  "session_id=" + "a" * 5000):
        status, set_cookies, _ = request_cookies("/", cookie=value)
        check_status(status, 200)
        check(session_id_of(set_cookies) is not None, f"no new session for Cookie: {value[:40]!r}")


@test("COOKIE", "forged or unknown id is ignored")
def cookie_forged_id_ignored():
    r"""curl -i -H 'Cookie: session_id=../../etc/passwd' http://127.0.0.1:18080/   # new Set-Cookie
    curl -i -H 'Cookie: session_id=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa' http://127.0.0.1:18080/"""
    for forged in ("abc", "../../etc/passwd", "A" * 32, "g" * 32, "a" * 31, "a" * 33,
                   "a" * 32):  # last one: right format, but the server never issued it
        _, set_cookies, _ = request_cookies("/", cookie=f"session_id={forged}")
        sid = session_id_of(set_cookies)
        check(sid is not None and sid != forged, f"forged id {forged[:40]!r} was accepted")


@test("COOKIE", "error page: cookie only for a new client")
def cookie_on_error_page():
    r"""curl -i http://127.0.0.1:18080/nope               # 404 + Set-Cookie
    curl -i -b jar.txt http://127.0.0.1:18080/nope       # 404, no Set-Cookie"""
    status, set_cookies, _ = request_cookies("/does-not-exist.html")
    check_status(status, 404)
    sid = session_id_of(set_cookies)
    check(sid is not None, "404 for a new client has no session_id")
    status, set_cookies, _ = request_cookies("/does-not-exist.html", cookie=f"session_id={sid}")
    check_status(status, 404)
    check(session_id_of(set_cookies) is None, "404 for a known client got a new cookie")


@test("COOKIE", "one session table for both server blocks")
def cookie_shared_between_servers():
    r"""curl -i -c jar.txt http://127.0.0.1:18080/
    curl -i -b jar.txt http://127.0.0.1:18081/          # no Set-Cookie: same session on the other port"""
    sid = new_session(port=PORT)
    _, set_cookies, _ = request_cookies("/", cookie=f"session_id={sid}", port=PORT_2)
    check(session_id_of(set_cookies) is None, "server 2 does not know the session of server 1")


@test("COOKIE", "least recently used session is evicted at the limit")
def cookie_lru_eviction():
    r"""# kMaxSessions = 1000: ~1100 clients without cookies push the oldest session out
    # manual: lower kMaxSessions to 3, then see docs in claude/cookies-test-guide.md"""
    old = new_session()      # A: never used again -> must be evicted
    kept = new_session()     # B: used again in the middle -> must survive
    for _ in range(500):
        request_cookies("/")
    _, set_cookies, _ = request_cookies("/", cookie=f"session_id={kept}")
    check(session_id_of(set_cookies) is None, "B lost its session before the limit")
    for _ in range(600):     # A is now behind 1101 newer sessions, B behind 600
        request_cookies("/")
    _, set_cookies, _ = request_cookies("/", cookie=f"session_id={kept}")
    check(session_id_of(set_cookies) is None, "recently used session was evicted")
    _, set_cookies, _ = request_cookies("/", cookie=f"session_id={old}")
    check(session_id_of(set_cookies) is not None, "oldest session was not evicted at the limit")


@test("COOKIE", "first request on CGI gets session_id")
def cookie_cgi_first_request():
    r"""curl -i http://127.0.0.1:18080/cgi-bin/cookies.py    # Set-Cookie: session_id=... among the headers"""
    status, set_cookies, body = request_cookies("/cgi-bin/cookies.py")
    check_status(status, 200)
    sid = session_id_of(set_cookies)
    check(sid is not None, f"CGI response has no session_id: {set_cookies}")
    check(f"SESSION_ID={sid}".encode() in body, "script did not get SESSION_ID")
    check(b"SESSION_REQUEST_COUNT=1" in body, "first request count is not 1")


@test("COOKIE", "CGI sees cookies and the same session")
def cookie_cgi_sees_session():
    r"""curl -i -c jar.txt http://127.0.0.1:18080/cgi-bin/cookies.py
    curl -i -b jar.txt http://127.0.0.1:18080/cgi-bin/cookies.py   # HTTP_COOKIE=..., SESSION_REQUEST_COUNT=2"""
    sid = new_session("/cgi-bin/cookies.py")
    _, set_cookies, body = request_cookies("/cgi-bin/cookies.py", cookie=f"session_id={sid}; theme=dark")
    check(session_id_of(set_cookies) is None, "known session got a new cookie on CGI")
    check(f"HTTP_COOKIE=session_id={sid}; theme=dark".encode() in body, f"HTTP_COOKIE not passed: {body!r}")
    check(f"SESSION_ID={sid}".encode() in body, "SESSION_ID differs")
    check(b"SESSION_REQUEST_COUNT=2" in body, f"request count is not 2: {body!r}")


@test("COOKIE", "script cookies and server cookie all arrive")
def cookie_cgi_several_set_cookie():
    r"""curl -i http://127.0.0.1:18080/cgi-bin/cookies.py    # 3 Set-Cookie lines: theme, lang, session_id"""
    _, set_cookies, _ = request_cookies("/cgi-bin/cookies.py")
    names = sorted(v.split("=")[0] for v in set_cookies)
    check(names == ["lang", "session_id", "theme"], f"expected theme, lang and session_id, got {set_cookies}")


# ---- Config ---- #

@test("CONFIG", "server 2 without error_page: built-in 404")
def second_server_builtin_404():
    r"""curl -i http://127.0.0.1:18081/does-not-exist.html     # 404, NOT the custom page"""
    status, _, body = request("GET", "/does-not-exist.html", port=PORT_2)
    check_status(status, 404)
    check(b"itest-custom-404" not in body, "server 2 used server 1's custom error page")
    check(b"404" in body, f"body does not look like an error page: {body[:80]!r}")


@test("CONFIG", "body limit is per server")
def body_limit_per_server():
    r"""
    head -c 2000 /dev/zero > /tmp/b2000.bin
    curl -i --data-binary @/tmp/b2000.bin http://127.0.0.1:18080/cgi-bin/echo_body.py     # 200
    curl -i --data-binary @/tmp/b2000.bin http://127.0.0.1:18081/cgi-bin/echo_body.py     # 413
    """
    payload = b"a" * (MAX_BODY_2 * 2)    # fits server 1's limit, not server 2's
    check(len(payload) <= MAX_BODY, "itest.conf: server 2 limit must be under half of server 1 limit")
    status, _, _ = request("POST", "/cgi-bin/echo_body.py", body=payload)
    check(status == 200, f"server 1 (limit {MAX_BODY}): expected 200, got {status}")
    status, _, _ = request("POST", "/cgi-bin/echo_body.py", body=payload, port=PORT_2)
    check(status == 413, f"server 2 (limit {MAX_BODY_2}): expected 413, got {status}")


@test("CONFIG", "broken configs are rejected")
def broken_configs_rejected():
    r"""
    for f in tests/integration/configs/broken/*.conf; do
        ./webserv "$f" > /dev/null 2>&1; echo "$f: exit $?"     # every exit must be != 0
    done
    """
    # A broken config must make webserv exit with an error, not start and not hang.
    bad = []
    for conf in sorted(BROKEN_CONFIGS.glob("*.conf")):
        try:
            proc = subprocess.run([str(BINARY), str(conf)], cwd=REPO, timeout=3,
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            if proc.returncode == 0:
                bad.append(f"{conf.name} (exit 0)")
        except subprocess.TimeoutExpired:
            bad.append(f"{conf.name} (did not exit, server started?)")
    check(not bad, "accepted: " + ", ".join(bad))


# ---- Robustness ---- #

@test("ROBUST", "malformed request → 400")
def malformed_request_line_is_400():
    r"""(printf 'THIS IS NOT HTTP\r\n\r\n'; sleep 1) | nc 127.0.0.1 18080"""
    resp = raw([b"THIS IS NOT HTTP\r\n\r\n"])
    check(status_of(resp) == 400, f"expected 400, got {status_of(resp)}")


@test("ROBUST", "request sent byte by byte")
def request_split_byte_by_byte():
    r"""(printf 'GET / HTT'; sleep 1; printf 'P/1.1\r\nHost: local'; sleep 1; printf 'host\r\n\r\n'; sleep 1) | nc 127.0.0.1 18080"""
    req = b"GET / HTTP/1.1\r\nHost: localhost\r\n\r\n"
    resp = raw([bytes([b]) for b in req], delay=0.002)
    check(status_of(resp) == 200, f"expected 200, got {status_of(resp)}")


@test("ROBUST", "client disconnects mid-request")
def client_disconnects_mid_request():
    r"""
    printf 'POST /upload HTTP/1.1\r\nHost: localhost\r\nContent-Length: 1000\r\n\r\nonly a bit' | nc -w 1 127.0.0.1 18080
    curl -s -o /dev/null -w "%{http_code}\n" http://127.0.0.1:18080/     # 200, server still alive
    """
    with socket.create_connection((HOST, PORT), timeout=TIMEOUT) as s:
        s.sendall(b"POST /upload HTTP/1.1\r\nHost: localhost\r\nContent-Length: 1000\r\n\r\nonly a bit")
    time.sleep(0.2)
    # the "server is still alive" check after every test does the real work here


@test("ROBUST", "no fd leak after 100 requests")
def many_connections_do_not_leak_fds():
    r"""
    lsof -p $(pgrep webserv) | wc -l     # before
    for i in $(seq 100); do curl -s -o /dev/null http://127.0.0.1:18080/; done
    lsof -p $(pgrep webserv) | wc -l     # after: about the same
    """
    before = open_fds()
    if before is None:
        return  # no /proc and no lsof: skip quietly
    for _ in range(100):
        request("GET", "/")
    time.sleep(0.3)
    after = open_fds()
    check(after <= before + 2, f"open fds grew from {before} to {after} after 100 requests")

@test("ROBUST", "headers over 8 KB → 431, no wait for timeout")
def headers_too_large_is_431():
    r"""
    (printf 'GET / HTTP/1.1\r\nHost: localhost\r\nX-Big: '; head -c 9000 /dev/zero | tr '\0' a; sleep 1) | nc 127.0.0.1 18080    # 431
    (printf 'GET /'; head -c 9000 /dev/zero | tr '\0' a; sleep 1) | nc 127.0.0.1 18080                                        # 431
    """
    # kMaxHeaderSize is 8 KB in parser.hpp. No final \r\n\r\n on purpose:
    # without the limit the server would wait for the 60 s header timeout.
    # ~9 KB, not more: the server reads all of it before it closes, so the
    # close does not turn into a TCP reset that would hide the response.
    cases = {
        "big header":       b"GET / HTTP/1.1\r\nHost: localhost\r\nX-Big: " + b"a" * 9000,
        "big request line": b"GET /" + b"a" * 9000,
    }
    for name, req in cases.items():
        start = time.time()
        resp = raw([req], timeout=3)
        elapsed = time.time() - start
        check(status_of(resp) == 431, f"{name}: expected 431, got {status_of(resp)}")
        check(elapsed < 1.0, f"{name}: answer took {elapsed:.1f} s, looks like a timeout, not the limit")


@test("ROBUST", "headers just under 8 KB still work")
def headers_under_limit_are_fine():
    r"""curl -i -H "X-Big: $(head -c 7000 /dev/zero | tr '\0' a)" http://127.0.0.1:18080/     # 200"""
    status, _, _ = request("GET", "/", headers={"X-Big": "a" * 7000})
    check_status(status, 200)

# ---- Keep-alive ---- #

@test("KEEP-ALIVE", "two requests in one connection")
def keep_alive_two_requests():
    r"""curl -s -o /dev/null -o /dev/null -w '%{num_connects}\n' http://127.0.0.1:18080/ http://127.0.0.1:18080/   # 1, then 0"""
    with socket.create_connection((HOST, PORT), timeout=TIMEOUT) as s:
        for _ in range(2):
            s.sendall(b"GET / HTTP/1.1\r\nHost: localhost\r\n\r\n")
            resp = read_response(s)
            check_status(status_of(resp), 200)
            check(b"Connection: keep-alive" in resp, "no Connection: keep-alive in response")


@test("KEEP-ALIVE", "Connection: close -> server closes after response")
def keep_alive_client_asks_close():
    r"""curl -s -o /dev/null -o /dev/null -H "Connection: close" -w '%{num_connects}\n' http://127.0.0.1:18080/ http://127.0.0.1:18080/   # 1, then 1"""
    with socket.create_connection((HOST, PORT), timeout=TIMEOUT) as s:
        s.sendall(b"GET / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n")
        resp = read_response(s)
        check_status(status_of(resp), 200)
        check(s.recv(1) == b"", "server kept the connection open")

def pipelined(first):
    """
    Send `first` and a GET right after it in one send() (pipelining).
    Returns the response to `first` and whether the server closed the connection.
    """
    second = b"GET / HTTP/1.1\r\nHost: localhost\r\n\r\n"
    with socket.create_connection((HOST, PORT), timeout=TIMEOUT) as s:
        s.sendall(first + second)
        resp = read_response(s)
        try:
            closed = s.recv(1) == b""
        except socket.timeout:
            closed = False
    return resp, closed


@test("KEEP-ALIVE", "no body + next request in one packet -> 200, then close")
def pipelined_no_body():
    r"""(printf 'GET / HTTP/1.1\r\nHost: localhost\r\n\r\nGET / HTTP/1.1\r\nHost: localhost\r\n\r\n'; sleep 3) | nc 127.0.0.1 18080   # one 200, Connection: close"""
    resp, closed = pipelined(b"GET / HTTP/1.1\r\nHost: localhost\r\n\r\n")
    check_status(status_of(resp), 200)
    check(b"Connection: close" in resp, "no Connection: close after pipelined request")
    check(closed, "server kept the connection open")


@test("KEEP-ALIVE", "Content-Length body + next request in one packet -> 200, then close")
def pipelined_content_length():
    r"""(printf 'POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\nContent-Length: 5\r\n\r\nhelloGET / HTTP/1.1\r\nHost: localhost\r\n\r\n'; sleep 3) | nc 127.0.0.1 18080   # one 200, Connection: close"""
    payload = b"hello"
    first = (b"POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\n"
             b"Content-Length: 5\r\n\r\n" + payload)
    resp, closed = pipelined(first)
    check_status(status_of(resp), 200)
    check(sha256(payload).encode() in resp, "script got a different body")
    check(b"Connection: close" in resp, "no Connection: close after pipelined request")
    check(closed, "server kept the connection open")


@test("KEEP-ALIVE", "chunked body + next request in one packet -> 200, then close")
def pipelined_chunked():
    r"""(printf 'POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n0\r\n\r\nGET / HTTP/1.1\r\nHost: localhost\r\n\r\n'; sleep 3) | nc 127.0.0.1 18080   # one 200, Connection: close"""
    payload = b"hello"
    first = (b"POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\n"
             b"Transfer-Encoding: chunked\r\n\r\n"
             b"5\r\nhello\r\n0\r\n\r\n")
    resp, closed = pipelined(first)
    check_status(status_of(resp), 200)
    check(sha256(payload).encode() in resp, "chunks were not glued together correctly")
    check(b"Connection: close" in resp, "no Connection: close after pipelined request")
    check(closed, "server kept the connection open")


@test("KEEP-ALIVE", "Content-Length and chunked together -> 400, then close")
def content_length_and_chunked():
    r"""(printf 'POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\nContent-Length: 5\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n0\r\n\r\n'; sleep 3) | nc 127.0.0.1 18080   # 400, Connection: close"""
    first = (b"POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\n"
             b"Content-Length: 5\r\nTransfer-Encoding: chunked\r\n\r\n"
             b"5\r\nhello\r\n0\r\n\r\n")
    resp, closed = pipelined(first)
    check_status(status_of(resp), 400)
    check(b"Connection: close" in resp, "no Connection: close after 400")
    check(closed, "server kept the connection open")

# --------------------------------------------------------------------------- #
#                               Server control                                #
# --------------------------------------------------------------------------- #

SERVER = None


def open_fds():
    pid = SERVER.pid
    proc = Path(f"/proc/{pid}/fd")
    if proc.exists():                       # Linux (CI)
        return len(list(proc.iterdir()))
    if shutil.which("lsof"):                # macOS
        out = subprocess.run(["lsof", "-p", str(pid)], capture_output=True, text=True).stdout
        return len(out.splitlines()) - 1
    return None


def port_open(port=None):
    try:
        with socket.create_connection((HOST, port or PORT), timeout=0.2):
            return True
    except OSError:
        return False


def prepare_files():
    """Fresh upload dir and generated big file. Nothing here is committed to git."""
    shutil.rmtree(UPLOAD_DIR, ignore_errors=True)
    UPLOAD_DIR.mkdir()
    GENERATED_DIR.mkdir(exist_ok=True)
    if not BIG_FILE.exists() or BIG_FILE.stat().st_size != BIG_FILE_SIZE:
        BIG_FILE.write_bytes(os.urandom(BIG_FILE_SIZE))


def start_server():
    global SERVER
    for port in (PORT, PORT_2):
        if port_open(port):
            sys.exit(f"port {port} is already in use - is another webserv running?")
    prepare_files()
    log = open(LOG_FILE, "w")
    SERVER = subprocess.Popen([str(BINARY), str(CONFIG)], cwd=REPO, stdout=log, stderr=subprocess.STDOUT)
    deadline = time.time() + 5
    while time.time() < deadline:           # wait for the port, no fixed sleep
        if SERVER.poll() is not None:
            sys.exit(f"webserv exited at startup (code {SERVER.returncode}), see {LOG_FILE.relative_to(REPO)}")
        if port_open(PORT) and port_open(PORT_2):
            return
        time.sleep(0.05)
    sys.exit("webserv did not start listening within 5 s")


def stop_server():
    if SERVER and SERVER.poll() is None:
        SERVER.terminate()
        try:
            SERVER.wait(timeout=3)
        except subprocess.TimeoutExpired:
            SERVER.kill()


def server_alive():
    return SERVER.poll() is None and port_open()

# --------------------------------------------------------------------------- #
#                     Manual commands list for README.md                      #
# --------------------------------------------------------------------------- #

# The list of manual commands in README.md is generated from the docstrings,
# so the commands are written only once (in the tests) and README cannot drift.
README = HERE / "README.md"
BEGIN = "<!-- BEGIN GENERATED: manual commands. Do not edit, run `make itest-docs` -->"
END = "<!-- END GENERATED -->"


def manual_commands_markdown():
    """Every registered test with its docstring, as markdown."""
    out = []
    for fn, area, desc, slow in TESTS:
        out.append(f"#### [{area}] {desc}" + (" (slow)" if slow else ""))
        out.append("")
        out.append("```bash")
        for cmd in (fn.__doc__ or "(no manual command yet)").strip().splitlines():
            out.append(cmd.strip())
        out.append("```")
        out.append("")
    return "\n".join(out)


def readme_with_fresh_list():
    """README.md text with the part between BEGIN and END regenerated."""
    text = README.read_text()
    if BEGIN not in text or END not in text:
        sys.exit(f"markers not found in {README.relative_to(REPO)}")
    head = text[:text.index(BEGIN) + len(BEGIN)]
    tail = text[text.index(END):]
    return f"{head}\n\n{manual_commands_markdown()}{tail}"


def update_readme():
    README.write_text(readme_with_fresh_list())
    print(f"{README.relative_to(REPO)} updated")


def check_readme():
    """For CI: exit 1 if somebody changed a test but did not run make itest-docs."""
    if README.read_text() != readme_with_fresh_list():
        sys.exit(f"{README.relative_to(REPO)} is out of date: run `make itest-docs` and commit")
    print(f"{README.relative_to(REPO)} is up to date")


# --------------------------------------------------------------------------- #
#                                    Main                                     #
# --------------------------------------------------------------------------- #

GREEN, RED, YELLOW, DIM, RESET = "\033[32m", "\033[31m", "\033[33m", "\033[2m", "\033[0m"
AREA_WIDTH = max(len(area) for _, area, _, _ in TESTS) + 2  # "[DELETE]"


COUNTER = ""  # "[ 7/23]", set by main() before each test


def line(result, color, area, desc):
    print(f"{DIM}{COUNTER}{RESET} {color}{result}{RESET}  {f'[{area}]':<{AREA_WIDTH}}  {desc}")


def fail_details(fn, reason):
    """Where the test is, what went wrong, how to repeat it by hand and rerun it."""
    pad = " " * (len(COUNTER) + 1)   # align under PASS/FAIL
    print(f"{pad}      └─ {fn.__name__}  tests/integration/run.py:{fn.__code__.co_firstlineno}")
    print(f"{pad}      └─ {reason}")
    if fn.__doc__:
        print(f"{pad}      └─ {DIM}manual:{RESET}")
        for cmd in fn.__doc__.strip().splitlines():
            print(f"{pad}           {DIM}{cmd.strip()}{RESET}")
    print(f"{pad}      └─ {DIM}rerun: make itest K={fn.__name__}{RESET}")


def main():
    global COUNTER
    ap = argparse.ArgumentParser()
    ap.add_argument("--slow", action="store_true", help="also run slow tests (CGI timeout)")
    ap.add_argument("-k", default="", help="only tests of this area (CGI, POST...) or whose function name contains this; case-insensitive")
    ap.add_argument("--prepare", action="store_true", help="only create upload dir and generated files, for manual testing")
    ap.add_argument("--update-readme", action="store_true", help="regenerate manual commands in README.md")
    ap.add_argument("--check-readme", action="store_true", help="exit 1 if README.md is out of date (CI)")
    args = ap.parse_args()

    # these two only read the test list, no server needed
    if args.prepare:
        prepare_files()
        return print(f"created {UPLOAD_DIR.relative_to(REPO)}/ and {BIG_FILE.relative_to(REPO)}")
    if args.update_readme:
        return update_readme()
    if args.check_readme:
        return check_readme()

    # -k cgi / -k CGI: area label or part of the function name, any case
    k = args.k.lower()
    selected = [t for t in TESTS if k in t[0].__name__.lower() or k == t[1].lower()]
    if not selected:
        sys.exit(f"no tests match -k {args.k}")

    if not BINARY.exists():
        sys.exit("./webserv not found - run make first")

    start_server()
    passed, failed, skipped = 0, [], 0
    try:
        width = len(str(len(selected)))
        for i, (fn, area, desc, slow) in enumerate(selected, 1):
            COUNTER = f"[{i:>{width}}/{len(selected)}]"
            if slow and not args.slow:
                line("SKIP", YELLOW, area, f"{desc}  {DIM}(slow: make itest SLOW=1){RESET}")
                skipped += 1
                continue
            try:
                fn()
                if not server_alive():
                    raise Fail("server died after this test")
                line("PASS", GREEN, area, desc)
                passed += 1
            except Exception as e:  # Fail, or a socket error / timeout
                reason = str(e) if isinstance(e, Fail) else f"{type(e).__name__}: {e}"
                line("FAIL", RED, area, desc)
                fail_details(fn, reason)
                failed.append(fn.__name__)
                if not server_alive():
                    print(f"{RED}server is dead, stopping here{RESET} (see {LOG_FILE.relative_to(REPO)})")
                    break
    finally:
        stop_server()

    print(f"\n{passed}/{passed + len(failed)} passed", end="")
    print(f", {YELLOW}{skipped} skipped{RESET}" if skipped else "")
    if failed:
        sys.exit(1)


if __name__ == "__main__":
    main()
