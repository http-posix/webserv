# Shows how webserv splits the URI for CGI (RFC 3875, 4.1.5).

import os


def get_var(name):
	return os.environ.get(name, "<not set>")


def main():
	body = (
		f"SCRIPT_NAME  = {get_var('SCRIPT_NAME')}\n"
		f"PATH_INFO    = {get_var('PATH_INFO')}\n"
		f"QUERY_STRING = {get_var('QUERY_STRING')}\n"
	)

	print("Content-Type: text/plain")
	print()
	print(body, end="")


if __name__ == "__main__":
	main()