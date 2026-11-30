# Shared page layout for our CGI scripts, so they look like the static pages.
# Not a CGI script itself: the scripts import it (Python finds it next to them).
import sys

GITHUB = "https://github.com/http-posix/webserv"

CARDS = [
    (1, "1980", "/byte-order.html"),
    (2, "1990", "/first-server.html"),
    (3, "1991", "/http09.html"),
    (4, "1993", "/cgi.html"),
    (5, "1995", "/apache.html"),
    (6, "1999", "/c10k.html"),
    (7, "2009", "/slowloris.html"),
]


def card_nav(current):
    links = ""
    for num, year, href in CARDS:
        cur = ' aria-current="page"' if num == current else ""
        links += '<a href="' + href + '"' + cur + ">" + year + "</a>\n"
    cur = ' aria-current="page"' if current == "finish" else ""
    links += '<a class="finish" href="/cgi-bin/finish.py"' + cur + ">Finish</a>"

    return '<p class="cards">' + links + "</p>"


def send_page(title, body, card, back, status="200 OK"):
    # CGI output: headers, empty line, body (RFC 3875, section 6)
    sys.stdout.write("Status: " + status + "\r\n")
    sys.stdout.write("Content-Type: text/html\r\n")
    sys.stdout.write("\r\n")
    sys.stdout.write("""<!DOCTYPE html>
<html lang="en" data-theme="dark">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>""" + title + """ · webserv</title>
<link rel="icon" href="/logo.png">
<link rel="stylesheet" href="/pico.classless.min.css">
<link rel="stylesheet" href="/site.css">
</head>
<body>
<header>
<nav>
<ul><li><a class="brand" href="/"><img src="/logo-wave.png" alt="">webserv</a></li></ul>
<ul><li><a href=\"""" + back + """\">&larr; Back</a></li><li><a href=\"""" + GITHUB + """\">GitHub</a></li></ul>
</nav>
""" + card_nav(card) + """
</header>
<main>
""" + body + """
</main>
<footer>http-posix · Codam · one thread, one <code>poll()</code> loop · <a href=\"""" + GITHUB + """\">source on GitHub</a></footer>
</body>
</html>
""")


def read_more(items):
    lis = ""
    for text, href in items:
        lis += '<li><a href="' + href + '" target="_blank" rel="noopener">' + text + "</a></li>"
    return "<h3>Read more</h3><ul>" + lis + "</ul>"


def record(year, result):
    # Remember the FIRST answer for a card in a cookie, e.g. q1993=wrong.
    # The browser stores it and sends it back with every request (Cookie header).
    name = "q" + year + "="
    return ("<script>\n"
            "(function () {\n"
            "  const name = '" + name + "';\n"
            "  if (document.cookie.split('; ').some(c => c.startsWith(name))) return;\n"
            "  document.cookie = name + '" + result + "; path=/; max-age=86400; SameSite=Lax';\n"
            "})();\n"
            "</script>")
