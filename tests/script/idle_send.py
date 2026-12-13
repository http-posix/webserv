# Client test: idle send timeout.
# 
# slow-read attack or client lost connection 
#
# The script is a client. It connects to webserv, asks for a big file and then never reads the response.
# The server cannot send any more data, so after the idle timeout it must close the connection and keep 
# serving other clients.
# 
# Set by constant: kIdleTimeout
# 
# How to use (from the repo root):
#   1. Create a big file, so the response does not fit into the socket buffer:
#        head -c 52428800 /dev/urandom > www/big.bin   # 50 MiB
#   2. Terminal 1: start the server with a config that serves www/ on port 8080
#   3. Terminal 2: python3 tests/script/idle_send.py
#   Expected: after ~30 s the server log shows "timeout: idle send"
#   and the connection is closed. The script itself just exits after 120 s.
#
# Without www/big.bin, or with a small one, the whole response fits into
# the socket buffers at once, and the timeout is not tested.
# 
# it doesn't affect connections with slow internet,
# because the timer resets after every successful send()

import socket
import time

def main():
	s = socket.create_connection(("localhost", 8080))
	s.sendall(b"GET /big.bin HTTP/1.1\r\nHost: localhost\r\n\r\n")
	time.sleep(120)

if __name__ == "__main__":
	main()