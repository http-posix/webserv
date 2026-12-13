"""
echo_body.py - body integrity check.

The server must pass exactly CONTENT_LENGTH bytes to stdin.
The script compares the declared length with the bytes actually read,
computes sha256 and, on a mismatch, shows the beginning of the body.

sha256 check, two ways:
- by hand: compare the printed sha256 with `shasum -a 256 file` on the client;
- by the script: the client sends the expected hash in the X-Body-Sha256
  header (webserv passes it as HTTP_X_BODY_SHA256), and the script prints
  MATCH or MISMATCH.

Catches: truncated body, extra bytes, wrong CONTENT_LENGTH,
body that never reached the child at all.
"""
import hashlib
import os
import sys

PREVIEW_BYTES = 200
EXPECTED_HASH_VAR = "HTTP_X_BODY_SHA256"	# from the X-Body-Sha256 header


def respond(status: str, content_type: str, body: bytes) -> None:
    out = sys.stdout.buffer
    out.write(f"Status: {status}\r\n".encode())
    out.write(f"Content-Type: {content_type}\r\n".encode())
    out.write(f"Content-Length: {len(body)}\r\n".encode())
    out.write(b"\r\n")
    out.write(body)
    out.flush()


def read_body() -> tuple[int, bytes]:
    raw = os.environ.get("CONTENT_LENGTH", "")
    expected = int(raw) if raw.isdigit() else 0
    # Read exactly `expected` bytes instead of waiting for EOF,
    # because the server might not close stdin in time.
    data = sys.stdin.buffer.read(expected) if expected > 0 else b""
    return expected, data


def hash_line(actual_hash: str, expected_hash: str) -> str:
    if not expected_hash:
        return f"sha256         : {actual_hash}  (no X-Body-Sha256 header, compare by hand)"
    result = "MATCH" if expected_hash == actual_hash else "MISMATCH"
    return f"sha256         : {actual_hash}  -> {result}"


def main() -> None:
    method = os.environ.get("REQUEST_METHOD", "")
    if method != "POST":
        respond("405 Method Not Allowed", "text/plain",
                f"Expected POST, got '{method}'\n".encode())
        return

    expected, data = read_body()
    match = "MATCH" if expected == len(data) else "MISMATCH"
    actual_hash = hashlib.sha256(data).hexdigest()
    expected_hash = os.environ.get(EXPECTED_HASH_VAR, "").strip().lower()

    lines = [
        f"REQUEST_METHOD : {method}",
        f"CONTENT_TYPE   : {os.environ.get('CONTENT_TYPE', '(unset)')}",
        f"CONTENT_LENGTH : {os.environ.get('CONTENT_LENGTH', '(unset)')}",
        f"bytes received : {len(data)}  -> {match}",
        hash_line(actual_hash, expected_hash),
    ]
    hash_mismatch = bool(expected_hash) and expected_hash != actual_hash
    if hash_mismatch:
        lines.append(f"expected       : {expected_hash}")
    if match == "MISMATCH" or hash_mismatch:
        lines.append(f"preview        : {data[:PREVIEW_BYTES]!r}")
    lines.append("")
    respond("200 OK", "text/plain; charset=utf-8", "\n".join(lines).encode())


if __name__ == "__main__":
    main()