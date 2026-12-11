import os

# Two cookies of its own: both must reach the browser next to the
# server's session_id cookie (multiple Set-Cookie in one response).
print("Content-Type: text/plain")
print("Set-Cookie: theme=dark; Path=/")
print("Set-Cookie: lang=uk; Path=/")
print()

for key in ("HTTP_COOKIE", "SESSION_ID", "SESSION_REQUEST_COUNT", "SESSION_CREATED"):
    print(key + "=" + os.environ.get(key, ""))
