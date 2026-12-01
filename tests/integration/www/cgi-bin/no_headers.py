# CGI output without a header block (no empty line): server must answer 502.
import sys
sys.stdout.write("This is a body without any headers.\n")
