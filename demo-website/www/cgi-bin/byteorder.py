# Card 1980: byte order.
# Shows the client's own address and port, byte by byte,
# in network order (big-endian) and in this CPU's memory order.
import os
import sys
from urllib.parse import parse_qs

from _layout import send_page, read_more, record


def hex_bytes(values):
    return " ".join("%02X" % v for v in values)


def in_memory(values):
    # How this CPU stores the number: reversed on little-endian machines
    if sys.byteorder == "little":
        return values[::-1]
    return values


answer = parse_qs(os.environ.get("QUERY_STRING", "")).get("answer", [""])[0]
addr = os.environ.get("REMOTE_ADDR", "0.0.0.0")
port = int(os.environ.get("SERVER_PORT", "0"))

# Network order: the big end first
addr_bytes = [int(part) for part in addr.split(".")]
port_bytes = [port >> 8, port & 0xFF]

if answer == "big":
    verdict = "<h2>Correct: big end first</h2>"
else:
    verdict = "<h2>Not quite: big end first</h2>"

body = "<article>" + verdict + """
<p>Network byte order is big-endian. And this CPU is <strong>""" + sys.byteorder + """-endian</strong>.
That is why the server calls <code>ntohs()</code> and <code>ntohl()</code>: <em>network to host</em>, flip the bytes.</p>
<h3>The story</h3>
<p>In <em>Gulliver's Travels</em>, eleven thousand people chose to die rather than break
their eggs at the small end. Danny Cohen published his paper on 1 April 1980, and his point
was the same joke: the order does not matter, as long as everyone agrees.</p>
<p>The internet agreed on big-endian and called it network byte order.
Intel CPUs went little-endian. So every network program on your laptop flips bytes,
all day long.</p>
<h3>Your request, in bytes</h3>
<table>
<thead><tr><th></th><th>Value</th><th>On the wire</th><th>In this CPU's memory</th></tr></thead>
<tbody>
<tr><th>Your address</th><td><code>""" + addr + """</code></td>
<td><code>""" + hex_bytes(addr_bytes) + """</code></td>
<td><code>""" + hex_bytes(in_memory(addr_bytes)) + """</code></td></tr>
<tr><th>Our port</th><td><code>""" + str(port) + """</code></td>
<td><code>""" + hex_bytes(port_bytes) + """</code></td>
<td><code>""" + hex_bytes(in_memory(port_bytes)) + """</code></td></tr>
</tbody></table>
""" + read_more([
    ("Danny Cohen, On Holy Wars and a Plea for Peace (IEN 137, 1 April 1980)", "https://www.rfc-editor.org/ien/ien137.txt"),
    ("Jonathan Swift, Gulliver's Travels (Project Gutenberg)", "https://www.gutenberg.org/ebooks/829"),
]) + """
<a role="button" href="/first-server.html">Next card</a></article>
<details class="hood" open><summary>Under the hood</summary><table>
<tr><th>Request</th><td><code>GET /cgi-bin/byteorder.py?""" + os.environ.get("QUERY_STRING", "") + """</code> → <code>200</code>,
the server passed <code>REMOTE_ADDR</code> and <code>SERVER_PORT</code> to the script</td></tr>
<tr><th>Read more</th><td>external links to <code>www.rfc-editor.org</code> and <code>www.gutenberg.org</code>, in a new tab. The browser asks those servers directly: webserv is not involved</td></tr>
<tr><th>Next card</th><td><code>GET /first-server.html</code> → <code>200</code></td></tr>
</table></details>"""

result = "right" if answer == "big" else "wrong"
send_page("Byte order", body + record("1980", result), 1, "/byte-order.html")
