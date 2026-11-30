# Card 1993: guess the year CGI became a standard (RFC 3875, 2004).
# The answer comes in QUERY_STRING, e.g. "year=1997".
# Not a number -> the script itself answers "Status: 400".
import os
from urllib.parse import parse_qs

from _layout import send_page, read_more, record

ANSWER = 2004


def form():
    return """<form method="get" action="/cgi-bin/guess.py">
<input type="text" name="year" inputmode="numeric" placeholder="e.g. 1997" required>
<button type="submit">Guess again</button></form>"""


def hint():
    # Hidden answer, so nobody has to guess forever
    return """<details><summary>Want to know the right year?</summary>
<p>2004. <a href="/cgi-bin/guess.py?year=2004">See it</a></p></details>"""


def hood():
    # Shows what the server passed to this script
    rows = ""
    for name in ("REQUEST_METHOD", "SCRIPT_NAME", "QUERY_STRING"):
        rows += "<tr><th>" + name + "</th><td><code>" + os.environ.get(name, "") + "</code></td></tr>"
    rows += "<tr><th>pid</th><td><code>" + str(os.getpid()) + "</code></td></tr>"
    return """<details class="hood" open><summary>Under the hood</summary><table>""" + rows + """</table>
<p>The pid changes with every guess: plain CGI starts a new process for each request.</p></details>"""


CORRECT = """<article><h2>Correct: 2004</h2>
<p>RFC 3875, October 2004. CGI ran a big part of the web for about 11 years without a spec.</p>
<p>Plot twist: RFC 3875 is an <em>Informational</em> RFC. Strictly speaking,
CGI never became an Internet Standard. It just got written down.</p>
<h3>The story</h3>
<p>Before CGI, a web page could only be a file on disk. CGI let the server run a program
and send back whatever it printed. Suddenly pages could change: hit counters, guestbooks,
search forms, most of them written in Perl.</p>
<p>The price: a new process for every request. FastCGI (1996) kept the process alive instead,
and the idea lives on in PHP-FPM today. We implement plain CGI, because
fork, pipes and environment variables are the part worth understanding.</p>
<p>CGI works with any language, as long as the server knows the interpreter.
<a href="/cgi-bin/hello.rb">Try Ruby</a>. We never installed it.</p>
""" + read_more([("RFC 3875: The Common Gateway Interface (CGI) Version 1.1",
                  "https://www.rfc-editor.org/rfc/rfc3875")]) + """
<a role="button" href="/apache.html">Next card</a></article>"""


params = parse_qs(os.environ.get("QUERY_STRING", ""))
text = params.get("year", [""])[0].strip()

if not text.isdigit():
    body = ("<article><h2>400: that is not a year</h2>"
            "<p>This status came from the script, not from the server. "
            "The server read the <code>Status</code> header and used it.</p>" + form() + "</article>")
    send_page("CGI", body + hood(), 4, "/cgi.html", "400 Bad Request")
elif int(text) < ANSWER:
    send_page("CGI", "<article><h2>" + text + "? Later.</h2>" + form() + hint() + "</article>" + hood() + record("1993", "wrong"), 4, "/cgi.html")
elif int(text) > ANSWER:
    send_page("CGI", "<article><h2>" + text + "? Earlier.</h2>" + form() + hint() + "</article>" + hood() + record("1993", "wrong"), 4, "/cgi.html")
else:
    send_page("CGI", CORRECT + hood() + record("1993", "right"), 4, "/cgi.html")
