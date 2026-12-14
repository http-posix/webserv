# Sends a page of the site as a file download.
# Browser: /cgi-bin/get/download.py/about.html
#   PATH_INFO -> which page to download (only pages from ALLOWED_PAGES)

import os
import sys

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
SITE_DIR = os.path.join(SCRIPT_DIR, "..", "..") # www/
ALLOWED_PAGES = {"index.html", "about.html"}


def get_page_name():
	path_info = os.environ.get("PATH_INFO", "")
	return path_info.lstrip("/")	# "/about.html" -> "about.html"


def send(headers, body):
	head = "".join(f"{line}\r\n" for line in headers) + "\r\n"
	sys.stdout.buffer.write(head.encode() + body)


def send_not_found(page_name):
	body = f"No page to download: '{page_name}'\n".encode()
	send(["Status: 404 Not Found", "Content-Type: text/plain"], body)


def main():
	page_name = get_page_name()
	if page_name not in ALLOWED_PAGES:
		send_not_found(page_name)
		return

	try:
		with open(os.path.join(SITE_DIR, page_name), "rb") as file:
			body = file.read()
	except OSError:
		send_not_found(page_name)
		return

	send([
		"Content-Type: text/html; charset=utf-8",
		f'Content-Disposition: attachment; filename="{page_name}"',
	], body)


if __name__ == "__main__":
	main()