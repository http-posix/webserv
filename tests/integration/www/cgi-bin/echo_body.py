# POST test: reads CONTENT_LENGTH bytes from stdin, prints their length and sha256.
# run.py compares the sha256 with what it sent.
import hashlib
import os
import sys

length = int(os.environ.get("CONTENT_LENGTH") or 0)
data = sys.stdin.buffer.read(length) if length else b""
body = f"length {len(data)}\nsha256 {hashlib.sha256(data).hexdigest()}\n"
print("Content-Type: text/plain")
print(f"Content-Length: {len(body)}")
print()
print(body, end="")
