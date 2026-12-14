# Demo website

A six-card quiz about web server history. Every answer is a real HTTP request,
so clicking through the site also tests the server.

## Run

From the repo root:

```sh
./webserv demo-website/webserv.conf
```

Open http://127.0.0.1:8090/

## Layout

```
webserv.conf               config for this site
www/                       document root
  index.html               start page
  <topic>.html             question cards, in time order:
                           byte-order, first-server, http09, cgi, apache, c10k, slowloris
  <topic>-answer.html      answer pages with the story and links
  http09/answer.html       GET-only location (1991)
  finale.html              every test with its curl command
  secret/                  no index, no autoindex -> 403
  errors/                  custom error pages
  errors/errors.js         "Go back", also in a tab opened with target="_blank"
  cgi-bin/                 byteorder.py, guess.py, slow.py, loop.py, crash.py, hello.rb, finish.py,
                           guestbook.py (POST, link in every footer)
  cgi-bin/_layout.py       shared page layout, imported by the Python scripts
  pico.classless.min.css   Pico CSS v2.1.1, MIT, https://picocss.com
  site.css                 our colours and layout
uploads/                   upload_store for the 1995 card and the 404 picture
guestbook.txt              guestbook entries (not in git)
```

## What each card tests

| Card | Feature | Expected |
|---|---|---|
| start | index, MIME types | 200 |
| 1980 | CGI environment (`REMOTE_ADDR`, `SERVER_PORT`) | 200 |
| 1990 | missing file, custom error page, redirect | 404, 302 |
| 1991 | method not allowed in location | 405 |
| 1993 | CGI, `QUERY_STRING`, `Status` from script, missing interpreter | 200, 400, 500 |
| 1995 | upload, autoindex, delete, body limit | 201, 200, 204, 413 |
| 1999 | non-blocking CGI, CGI timeout, CGI crash | 200, 504, 502 |
| 2009 | header timeout (Slowloris) | connection closed |
| finale | folder without index | 403 |
| Finish | cookies reach CGI as `HTTP_COOKIE` | 200 |
| Finish | download: `PATH_INFO`, `Content-Disposition: attachment` | 200 |
| 1995 | 2 MB upload from the page | 413 |
| 404 page | upload / delete `my-404.png`, shown on every 404 | 201, 204 |
| Guestbook | CGI POST, body on stdin | 201, 400 |

The finale page has a curl command for each row.

## Score (cookies)

Each answer page stores your first answer for that card in a cookie
(`q1995=right`, set by a few lines of JS). The browser sends all cookies back
in the `Cookie` header, the server passes it to CGI as `HTTP_COOKIE`,
and `cgi-bin/finish.py` counts right, wrong and skipped cards.
Wrong answers end on 404 or 405: those error pages use `document.referrer`
to know which card you came from.
