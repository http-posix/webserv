# Cookie test: sets two cookies of its own and prints what the server passed in
import os

print("Content-Type: text/plain")
print("Set-Cookie: theme=dark; Path=/")
print("Set-Cookie: lang=uk; Path=/")
print()
for key in ("HTTP_COOKIE", "SESSION_ID", "SESSION_REQUEST_COUNT", "SESSION_CREATED"):
    print(key + "=" + os.environ.get(key, ""))
