# Integration tests

These tests run the real `./webserv` binary and talk to it over TCP,
the same way curl or a browser would. Nothing is mocked.
They complement the unit tests in `tests/*.cpp` (`make test`), which check
single classes in isolation.

## Running

From the repo root:

```bash
make itest                # fast suite
make itest SLOW=1         # + slow tests (CGI timeout, ~20 s)
make itest K=cgi          # only the CGI tests
make itest K=chunked      # only tests whose function name contains "chunked"
make itest K=cgi SLOW=1   # both
make itest-docs           # refresh the manual commands list in this README
```

`K` matches an area label (`GET`, `POST`, `DELETE`, `CGI`, `COOKIE`, `CONFIG`, `ROBUST`)
or any part of a test's function name, in any case. If nothing matches, the run stops with
`no tests match`.

`make itest` builds `./webserv` first if needed. The same without make:

```bash
python3 tests/integration/run.py
python3 tests/integration/run.py --slow -k cgi
```

Python 3 standard library only, nothing to install.

If a test fails (or no test matches `K`), `run.py` exits with code 1, so `make`
also prints `make: *** [itest] Error 1`. That is expected: CI uses this exit code to
mark the run as failed.

## What happens in one run

1. `run.py` creates a fresh `tmp_upload/` and the generated test files
   (see Layout), then starts `./webserv tests/integration/configs/itest.conf`
   from the repo root.
2. It waits until both ports (server 1 and server 2) accept connections
   (no fixed `sleep`).
3. Each test sends one or more requests and checks the status code, the body
   and side effects such as files on disk.
4. After every test it checks that the server is still alive.
5. It stops the server and prints a summary.

Server output goes to `tests/integration/webserv.log`.

## Layout

```
tests/integration/
├── README.md           this file
├── run.py              test runner and all test cases
├── configs/
│   ├── itest.conf      server config used by the tests
│   └── broken/         invalid configs, webserv must refuse each of them
├── www/                fixture files served by the test server
│   ├── index.html
│   ├── errors/         custom error page
│   ├── cgi-bin/        CGI scripts used by the tests
│   └── generated/      big files created by run.py (git-ignored)
├── tmp_upload/         created on each run, upload target (git-ignored)
└── webserv.log         server output of the last run (git-ignored)
```

Big test files are not committed: `run.py` creates them (random bytes) in
`www/generated/` if they are missing. To add one, extend `prepare_files()`
in `run.py`.

The tests use their own `www/` on purpose, so changes to the demo website
in the repo root do not break them.

## Config

`itest.conf` has two server blocks, both served by one `./webserv` process:

| Block | Port | What it is for |
|---|---|---|
| server 1 (main) | 18080 | every feature on: custom error page, redirect, upload, CGI. Most tests use it |
| server 2 | 18081 | same files, other settings: no `error_page`, smaller `client_max_body_size`. For checks that depend on the server block |

`itest.conf` is the single source of truth. The broken configs in `configs/broken/` use port 18089, so they never clash
with the test servers even if one of them is accepted by mistake.

## Manual equivalents

Every test has its manual curl / nc equivalent in its docstring (the string
in triple quotes right under the function name). It is printed when the test
fails, and the list below is generated from the same docstrings.

Before pasting the commands below, build and start the server with the test
config, from the repo root:

```bash
make
python3 tests/integration/run.py --prepare    # creates tmp_upload/ and generated files
./webserv tests/integration/configs/itest.conf
```

Then paste the commands in another terminal, also from the repo root.
They are written for `itest.conf`. With another config, adjust them to match it.

After adding or changing a test, run `make itest-docs` to refresh this list.
CI fails if the list is out of date.

<!-- BEGIN GENERATED: manual commands. Do not edit, run `make itest-docs` -->

#### [GET] index is served

```bash
curl -i http://127.0.0.1:18080/                  # 200, body has itest-index
```

#### [GET] missing file → 404

```bash
curl -i http://127.0.0.1:18080/does-not-exist.html
```

#### [GET] unknown method (PUT) is rejected

```bash
curl -i -X PUT http://127.0.0.1:18080/          # 400 / 405 / 501
```

#### [GET] custom error page is served

```bash
curl -i http://127.0.0.1:18080/does-not-exist.html    # body = www/errors/404.html
```

#### [GET] redirect → 302 with Location

```bash
curl -i http://127.0.0.1:18080/old     # 302, Location: /index.html
```

#### [GET] path traversal is refused

```bash
curl -i --path-as-is http://127.0.0.1:18080/../../../../etc/passwd     # 400 / 403 / 404
```

#### [GET] 5 MB file arrives intact

```bash
python3 tests/integration/run.py --prepare     # creates www/generated/big.bin
curl -s -o /tmp/big.out http://127.0.0.1:18080/generated/big.bin
cmp /tmp/big.out tests/integration/www/generated/big.bin && echo SAME
```

#### [POST] upload saves exact bytes

```bash
head -c 2048 /dev/urandom > /tmp/rt.bin
curl -i -X POST -H 'Content-Disposition: attachment; filename="roundtrip.bin"' --data-binary @/tmp/rt.bin http://127.0.0.1:18080/upload
cmp /tmp/rt.bin tests/integration/tmp_upload/roundtrip.bin && echo SAME
```

#### [POST] upload without filename creates a file

```bash
curl -i -X POST --data-binary "no filename given" http://127.0.0.1:18080/upload
ls tests/integration/tmp_upload       # one new file
```

#### [POST] POST outside upload location is refused

```bash
curl -i -X POST -d x http://127.0.0.1:18080/index.html     # 403 / 405
```

#### [POST] body over limit → 413

```bash
head -c 100001 /dev/zero | curl -i -X POST --data-binary @- http://127.0.0.1:18080/upload
```

#### [POST] filename with ../ is refused

```bash
curl -i -X POST -H 'Content-Disposition: attachment; filename="../evil.txt"' --data-binary evil http://127.0.0.1:18080/upload
ls tests/integration/evil.txt         # must not exist
```

#### [DELETE] removes file

```bash
echo bye > tests/integration/tmp_upload/to_delete.txt
curl -i -X DELETE http://127.0.0.1:18080/upload/to_delete.txt     # 200 / 204, file is gone
```

#### [DELETE] missing file → 404

```bash
curl -i -X DELETE http://127.0.0.1:18080/upload/nope.txt
```

#### [CGI] GET with query string

```bash
curl -i "http://127.0.0.1:18080/cgi-bin/hello.py?name=itest"     # hello itest
```

#### [CGI] PATH_INFO is split from script path

```bash
curl -i http://127.0.0.1:18080/cgi-bin/path_info.py/extra/path     # PATH_INFO=/extra/path
```

#### [CGI] repeated slashes still run the script

```bash
curl -i --path-as-is http://127.0.0.1:18080//cgi-bin//path_info.py/extra/path     # same output as without //
```

#### [CGI] POST body reaches script

```bash
curl -i -d "a=1&b=2" http://127.0.0.1:18080/cgi-bin/echo_body.py
printf 'a=1&b=2' | shasum -a 256      # sha256 must match
```

#### [CGI] chunked body is decoded

```bash
(printf 'POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\nE\r\n chunked world\r\n0\r\n\r\n'; sleep 1) | nc 127.0.0.1 18080
printf 'hello chunked world' | shasum -a 256
```

#### [CGI] 90 KB body sent in pieces

```bash
head -c 90000 /dev/urandom > /tmp/body.bin
curl -i --limit-rate 30k --data-binary @/tmp/body.bin http://127.0.0.1:18080/cgi-bin/echo_body.py   # slow send -> many recv()
shasum -a 256 /tmp/body.bin
```

#### [CGI] Status header from script is used

```bash
curl -i http://127.0.0.1:18080/cgi-bin/status_404.py     # 404, <h1>itest-cgi-404</h1>
```

#### [CGI] output without headers → 502

```bash
curl -i http://127.0.0.1:18080/cgi-bin/no_headers.py
```

#### [CGI] crashing script → 502

```bash
curl -i http://127.0.0.1:18080/cgi-bin/divide_by_zero.py
```

#### [CGI] other clients served while CGI is slow

```bash
curl -s http://127.0.0.1:18080/cgi-bin/slow.py &     # takes 2 s
curl -s -o /dev/null -w "%{time_total}s\n" http://127.0.0.1:18080/     # must be fast
```

#### [CGI] infinite loop → 504 (slow)

```bash
curl -i --max-time 30 http://127.0.0.1:18080/cgi-bin/infinite.py     # 504 after ~20 s
```

#### [COOKIE] new client gets session_id (32 hex, Path=/)

```bash
curl -i http://127.0.0.1:18080/                 # Set-Cookie: session_id=<32 hex>; Path=/
```

#### [COOKIE] returning client keeps session, no new Set-Cookie

```bash
curl -i -c jar.txt http://127.0.0.1:18080/
curl -i -b jar.txt http://127.0.0.1:18080/          # no Set-Cookie (new TCP connection, same session)
```

#### [COOKIE] two clients get different ids

```bash
curl -i -c jar1.txt http://127.0.0.1:18080/
curl -i -c jar2.txt http://127.0.0.1:18080/          # other session_id
```

#### [COOKIE] session_id found among other cookies and spaces

```bash
curl -i -H "Cookie: theme=dark;  session_id = <id> ; lang=uk" http://127.0.0.1:18080/   # no Set-Cookie
```

#### [COOKIE] garbage Cookie header → new session, no crash

```bash
curl -i -H 'Cookie: ;;;' http://127.0.0.1:18080/          # 200, new Set-Cookie
curl -i -H 'Cookie: session_id' http://127.0.0.1:18080/
curl -i -H 'Cookie: theme=dark' http://127.0.0.1:18080/
```

#### [COOKIE] forged or unknown id is ignored

```bash
curl -i -H 'Cookie: session_id=../../etc/passwd' http://127.0.0.1:18080/   # new Set-Cookie
curl -i -H 'Cookie: session_id=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa' http://127.0.0.1:18080/
```

#### [COOKIE] error page: cookie only for a new client

```bash
curl -i http://127.0.0.1:18080/nope               # 404 + Set-Cookie
curl -i -b jar.txt http://127.0.0.1:18080/nope       # 404, no Set-Cookie
```

#### [COOKIE] one session table for both server blocks

```bash
curl -i -c jar.txt http://127.0.0.1:18080/
curl -i -b jar.txt http://127.0.0.1:18081/          # no Set-Cookie: same session on the other port
```

#### [COOKIE] least recently used session is evicted at the limit

```bash
# kMaxSessions = 1000: ~1100 clients without cookies push the oldest session out
# manual: lower kMaxSessions to 3, then see docs in claude/cookies-test-guide.md
```

#### [COOKIE] first request on CGI gets session_id

```bash
curl -i http://127.0.0.1:18080/cgi-bin/cookies.py    # Set-Cookie: session_id=... among the headers
```

#### [COOKIE] CGI sees cookies and the same session

```bash
curl -i -c jar.txt http://127.0.0.1:18080/cgi-bin/cookies.py
curl -i -b jar.txt http://127.0.0.1:18080/cgi-bin/cookies.py   # HTTP_COOKIE=..., SESSION_REQUEST_COUNT=2
```

#### [COOKIE] script cookies and server cookie all arrive

```bash
curl -i http://127.0.0.1:18080/cgi-bin/cookies.py    # 3 Set-Cookie lines: theme, lang, session_id
```

#### [CONFIG] server 2 without error_page: built-in 404

```bash
curl -i http://127.0.0.1:18081/does-not-exist.html     # 404, NOT the custom page
```

#### [CONFIG] body limit is per server

```bash
head -c 2000 /dev/zero > /tmp/b2000.bin
curl -i --data-binary @/tmp/b2000.bin http://127.0.0.1:18080/cgi-bin/echo_body.py     # 200
curl -i --data-binary @/tmp/b2000.bin http://127.0.0.1:18081/cgi-bin/echo_body.py     # 413
```

#### [CONFIG] broken configs are rejected

```bash
for f in tests/integration/configs/broken/*.conf; do
./webserv "$f" > /dev/null 2>&1; echo "$f: exit $?"     # every exit must be != 0
done
```

#### [ROBUST] malformed request → 400

```bash
(printf 'THIS IS NOT HTTP\r\n\r\n'; sleep 1) | nc 127.0.0.1 18080
```

#### [ROBUST] request sent byte by byte

```bash
(printf 'GET / HTT'; sleep 1; printf 'P/1.1\r\nHost: local'; sleep 1; printf 'host\r\n\r\n'; sleep 1) | nc 127.0.0.1 18080
```

#### [ROBUST] client disconnects mid-request

```bash
printf 'POST /upload HTTP/1.1\r\nHost: localhost\r\nContent-Length: 1000\r\n\r\nonly a bit' | nc -w 1 127.0.0.1 18080
curl -s -o /dev/null -w "%{http_code}\n" http://127.0.0.1:18080/     # 200, server still alive
```

#### [ROBUST] no fd leak after 100 requests

```bash
lsof -p $(pgrep webserv) | wc -l     # before
for i in $(seq 100); do curl -s -o /dev/null http://127.0.0.1:18080/; done
lsof -p $(pgrep webserv) | wc -l     # after: about the same
```

#### [ROBUST] headers over 8 KB → 431, no wait for timeout

```bash
(printf 'GET / HTTP/1.1\r\nHost: localhost\r\nX-Big: '; head -c 9000 /dev/zero | tr '\0' a; sleep 1) | nc 127.0.0.1 18080    # 431
(printf 'GET /'; head -c 9000 /dev/zero | tr '\0' a; sleep 1) | nc 127.0.0.1 18080                                        # 431
```

#### [ROBUST] headers just under 8 KB still work

```bash
curl -i -H "X-Big: $(head -c 7000 /dev/zero | tr '\0' a)" http://127.0.0.1:18080/     # 200
```

#### [KEEP-ALIVE] two requests in one connection

```bash
curl -s -o /dev/null -o /dev/null -w '%{num_connects}\n' http://127.0.0.1:18080/ http://127.0.0.1:18080/   # 1, then 0
```

#### [KEEP-ALIVE] Connection: close -> server closes after response

```bash
curl -s -o /dev/null -o /dev/null -H "Connection: close" -w '%{num_connects}\n' http://127.0.0.1:18080/ http://127.0.0.1:18080/   # 1, then 1
```

#### [KEEP-ALIVE] no body + next request in one packet -> 200, then close

```bash
(printf 'GET / HTTP/1.1\r\nHost: localhost\r\n\r\nGET / HTTP/1.1\r\nHost: localhost\r\n\r\n'; sleep 3) | nc 127.0.0.1 18080   # one 200, Connection: close
```

#### [KEEP-ALIVE] Content-Length body + next request in one packet -> 200, then close

```bash
(printf 'POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\nContent-Length: 5\r\n\r\nhelloGET / HTTP/1.1\r\nHost: localhost\r\n\r\n'; sleep 3) | nc 127.0.0.1 18080   # one 200, Connection: close
```

#### [KEEP-ALIVE] chunked body + next request in one packet -> 200, then close

```bash
(printf 'POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n0\r\n\r\nGET / HTTP/1.1\r\nHost: localhost\r\n\r\n'; sleep 3) | nc 127.0.0.1 18080   # one 200, Connection: close
```

#### [KEEP-ALIVE] Content-Length and chunked together -> 400, then close

```bash
(printf 'POST /cgi-bin/echo_body.py HTTP/1.1\r\nHost: localhost\r\nContent-Length: 5\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n0\r\n\r\n'; sleep 3) | nc 127.0.0.1 18080   # 400, Connection: close
```
<!-- END GENERATED -->

## Adding a test

```python
@test("GET", "missing file → 404")
def get_missing_file_is_404():
    """curl -i http://127.0.0.1:18080/does-not-exist.html"""
    status, _, _ = request("GET", "/does-not-exist.html")
    check_status(status, 404)
```

- `@test(area, description)` registers the test. `area` is the label in the
  output (`GET`, `POST`, `DELETE`, `CGI`, `COOKIE`, `CONFIG`, `ROBUST`).
  Add `slow=True` for tests that take long; they run only with `SLOW=1`.
- The docstring holds the manual equivalent. Write it as `r"""..."""` when the
  command has backslashes (`\r\n`), so Python keeps them as they are.
  After adding or changing a test,
  run `make itest-docs` and commit the test and README together.
- `request()` sends a normal HTTP request. `raw()` sends raw bytes, for things
  `http.client` cannot send: broken requests, a request split into pieces.
- `check()` and `check_status()` fail the test with a readable message.
- Tests run in the order they appear in the file and share one `webserv`
  process.
  Do not rely on files created by another test.

## CI

`.github/workflows/ci.yml` runs on pushes and pull requests to `main`:

1. `python3 tests/integration/run.py --check-readme` - the manual commands
   list in this README matches the tests.
2. `make itest SLOW=1` - all integration tests, after the unit tests.

## Disabled for now

All POST tests are commented out. POST upload currently returns 403 because of
a router bug, so a passing POST test could pass by coincidence. They are not in
the generated list above either.
When POST is fixed: uncomment their `@test(...)` lines, run `make itest-docs`,
commit.
