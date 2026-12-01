# CGI that takes 2 s: the server must keep serving other clients meanwhile.
import time
time.sleep(2)
print("Content-Type: text/plain")
print()
print("slow done")
