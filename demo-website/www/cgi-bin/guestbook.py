# Guestbook: in the 90s almost every home page had one, behind a link
# "Sign my guestbook". Visitors left a name and a few words.
#
# GET   -> show the form and all entries
# POST  name=...&message=...  -> add an entry, then show the same page
#
# The server sets the working directory to cgi-bin/ before it starts us,
# so the file is two folders up: demo-website/guestbook.txt (outside www/,
# nobody can download it directly).
import html
import os
import sys
from datetime import datetime
from urllib.parse import parse_qs

from _layout import send_page

DATA_FILE = os.path.join("..", "..", "guestbook.txt")
MAX_NAME = 40
MAX_MESSAGE = 300
SEP = "\t"


def read_body():
    raw = os.environ.get("CONTENT_LENGTH", "")
    length = int(raw) if raw.isdigit() else 0
    if length == 0:
        return ""
    return sys.stdin.buffer.read(length).decode("utf-8", errors="replace")


def clean(value):
    # One entry = one line, fields split by tabs: no tabs or newlines inside
    return value.replace(SEP, " ").replace("\r", " ").replace("\n", " ").strip()


def add_entry():
    # Returns an error text, or "" when the entry was saved
    form = parse_qs(read_body())
    name = clean(form.get("name", [""])[0])[:MAX_NAME]
    message = clean(form.get("message", [""])[0])
    if not name:
        name = "anonymous"
    if not message:
        return "Write a few words first."
    if len(message) > MAX_MESSAGE:
        return "Too long: " + str(MAX_MESSAGE) + " characters at most."

    stamp = datetime.now().strftime("%Y-%m-%d %H:%M")
    with open(DATA_FILE, "a", encoding="utf-8") as f:
        f.write(stamp + SEP + name + SEP + message + "\n")
    return ""


def render_entries():
    if not os.path.exists(DATA_FILE):
        return "<p><em>No entries yet. Be the first.</em></p>"
    items = []
    with open(DATA_FILE, encoding="utf-8") as f:
        for line in f:
            parts = line.rstrip("\n").split(SEP, 2)
            if len(parts) == 3:
                # html.escape: a message like <script>...</script> stays text
                stamp, name, message = (html.escape(p) for p in parts)
                items.append("<li><strong>" + name + "</strong> <small>" + stamp + "</small><br>"
                             + message + "</li>")
    # Newest first
    return "<ul>" + "".join(reversed(items)) + "</ul>"


def main():
    method = os.environ.get("REQUEST_METHOD", "")
    status = "200 OK"
    note = ""

    if method == "POST":
        error = add_entry()
        if error:
            status = "400 Bad Request"
            note = "<p><strong>" + error + "</strong></p>"
        else:
            status = "201 Created"
            note = "<p><strong>Thanks for signing!</strong></p>"

    body = """<article>
<h2>Guestbook</h2>
<p>Before comments and likes, a home page had a guestbook: a form at the bottom,
"Sign my guestbook!", and a list of everyone who passed by. Leave a line.</p>
""" + note + """
<form method="post" action="/cgi-bin/guestbook.py">
<input name="name" placeholder="Your name" maxlength=\"""" + str(MAX_NAME) + """\">
<textarea name="message" placeholder="A few words" maxlength=\"""" + str(MAX_MESSAGE) + """\" required></textarea>
<button type="submit">Sign</button>
</form>
<h3>Signed by</h3>
""" + render_entries() + """
</article>
<details class="hood" open><summary>Under the hood</summary><table>
<tr><th>Request</th><td><code>""" + method + """ /cgi-bin/guestbook.py</code> → <code>""" + status.split()[0] + """</code></td></tr>
<tr><th>Sign</th><td><code>POST /cgi-bin/guestbook.py</code>, body <code>name=...&amp;message=...</code>
on the script's stdin → <code>201</code>, or <code>400</code> for an empty message</td></tr>
</table></details>"""

    send_page("Guestbook", body, "guestbook", "/", status)


if __name__ == "__main__":
    main()
