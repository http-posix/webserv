# GET test: prints "hello <name>" from QUERY_STRING (name=...)
import os
from urllib.parse import parse_qs

name = parse_qs(os.environ.get("QUERY_STRING", "")).get("name", ["world"])[0]
body = f"hello {name}\n"
print("Content-Type: text/plain")
print(f"Content-Length: {len(body)}")
print()
print(body, end="")
