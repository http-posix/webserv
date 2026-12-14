# Card 1999, test 1: sleeps 5 seconds, then answers.
# Open it in two tabs at once: both should finish after about 5 seconds, not 10.
import os
import time

from _layout import send_page

start = time.strftime("%H:%M:%S")
time.sleep(5)
end = time.strftime("%H:%M:%S")

body = """<article>
<h2>Woke up after 5 seconds</h2>
<table>
<tr><th>Process</th><td><code>""" + str(os.getpid()) + """</code></td></tr>
<tr><th>Started</th><td><code>""" + start + """</code></td></tr>
<tr><th>Finished</th><td><code>""" + end + """</code></td></tr>
</table>
<p>Compare the times with the other tab. If they overlap, the server did not wait.</p>
<a role="button" href="/c10k-answer.html">Back to the card</a>
</article>
<details class="hood" open><summary>Under the hood</summary><table>
<tr><th>Request</th><td><code>GET /cgi-bin/slow.py</code> → <code>200</code> after 5 s,
from pid <code>""" + str(os.getpid()) + """</code></td></tr>
<tr><th>Back to the card</th><td><code>GET /c10k-answer.html</code> → <code>200</code></td></tr>
</table></details>"""

send_page("slow.py", body, 6, "/c10k-answer.html")
