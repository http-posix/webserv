# Finish: the score.
# The answer pages store the first answer per card in a cookie (q1995=right).
# The browser sends all cookies back in the Cookie header,
# and the server passes that header to this script as HTTP_COOKIE.
import os
from http.cookies import SimpleCookie

from _layout import send_page, CARDS

TITLES = {
    "1980": "Byte order", "1990": "The first web server", "1991": "HTTP/0.9",
    "1993": "CGI", "1995": "Apache", "1999": "The C10k problem", "2009": "Slowloris",
}

raw = os.environ.get("HTTP_COOKIE", "")
cookies = SimpleCookie()
cookies.load(raw)

right = wrong = skipped = 0
rows = ""
for num, year, href in CARDS:
    morsel = cookies.get("q" + year)
    result = morsel.value if morsel else "skipped"
    if result == "right":
        right += 1
    elif result == "wrong":
        wrong += 1
    else:
        result = "skipped"
        skipped += 1
    rows += ("<tr><td>" + year + "</td><td><a href=\"" + href + "\">" + TITLES[year]
             + "</a></td><td class=\"" + result + "\">" + result + "</td></tr>")

total = len(CARDS)
if right + wrong == 0:
    verdict = "You haven't answered anything yet. Pick a year at the top."
elif right == total:
    verdict = "Flawless. You could have written RFC 1945."
elif right >= 5:
    verdict = "Solid. The Apache Group would have accepted your patch."
elif right >= 3:
    verdict = "Not bad. Somewhere between HTTP/0.9 and HTTP/1.0."
elif right >= 1:
    verdict = "Like CGI before 2004: it works, but the details are up for debate."
else:
    verdict = "Zero. Like HTTP/0.9: no status codes, just vibes."

body = """<article>
<h2>Your score</h2>
<p class="score"><strong>""" + str(right) + """</strong> right ·
<strong>""" + str(wrong) + """</strong> wrong ·
<strong>""" + str(skipped) + """</strong> skipped
<small>out of """ + str(total) + """ cards</small></p>
<p>""" + verdict + """</p>
<p><small>Only your first answer on each card counts.</small></p>
<table>
<thead><tr><th>Year</th><th>Card</th><th>First answer</th></tr></thead>
<tbody>""" + rows + """</tbody>
</table>
<p class="answers">
<a role="button" href="/finale.html">All tests, with curl</a>
<button type="button" class="secondary" onclick="resetScore()">Reset my answers</button>
</p>
</article>
<details class="hood" open><summary>Under the hood</summary><table>
<tr><th>Request</th><td><code>GET /cgi-bin/finish.py</code>, the browser adds a <code>Cookie</code> header</td></tr>
<tr><th>HTTP_COOKIE</th><td><code>""" + (raw if raw else "(empty)") + """</code></td></tr>
<tr><th>Who does what</th><td>The browser stores the cookies. The server passes them to the script.
The script counts.</td></tr>
</table></details>
<script>
// Delete our cookies: same name, expired, then reload the score
function resetScore() {
  for (const c of document.cookie.split("; ")) {
    const name = c.split("=")[0];
    if (name.startsWith("q")) document.cookie = name + "=; path=/; max-age=0";
  }
  location.reload();
}
</script>"""

send_page("Your score", body, "finish", "/slowloris.html")
