# CGI scripts

All commands run from the repository root.

Run the server:

```bash
./webserv config/scripts.conf
```

Host and port: `127.0.0.1:8080`. All scripts are under `/cgi-bin`; adjust the URLs if another config is used.

Interpreters (set in the config, `cgi <extension> <interpreter>`):

| Extension | Interpreter |
|---|---|
| `.py` | `/usr/bin/python3` |
| `.sh` | `/bin/bash` |
| `.zxc` | `/usr/zxc` (does not exist on purpose) |

| Script | Shows |
|---|---|
| [get/hello.py](#wwwcgi-bingethellopy) | minimal CGI response |
| [get/print.py](#wwwcgi-bingetprintpy) | CGI environment variables |
| [path_info.py](#wwwcgi-binpath_infopy) | PATH_INFO, SCRIPT_NAME, QUERY_STRING |
| [download.py](#wwwcgi-bindownloadpy) | file download picked by PATH_INFO |
| [get/query_basic.py](#wwwcgi-bingetquery_basicpy) | query string parsing |
| [get/query_greeting.py](#wwwcgi-bingetquery_greetingpy) | query string → HTML page |
| [get/download.py](#wwwcgi-bingetdownloadpy) | PATH_INFO, file download |
| [get/path_info.py](#wwwcgi-bingetpath_infopy) | PATH_INFO, SCRIPT_NAME, QUERY_STRING |
| [get/cookies.py](#wwwcgi-bingetcookiespy) | Set-Cookie from script, session variables |
| [get/status_404.py](#wwwcgi-bingetstatus_404py) | Status header from script |
| [get/sleep.py](#wwwcgi-bingetsleeppy) | slow script within timeout |
| [get/almost_too_big.py](#wwwcgi-bingetalmost_too_bigpy) | output just below the output limit |
| [print.sh](#wwwcgi-binprintsh) | Bash CGI script |
| [error/infinity_loop.py](#wwwcgi-binerrorinfinity_looppy) | CGI timeout (504) |
| [error/infinity_loop_streaming.py](#wwwcgi-binerrorinfinity_loop_streamingpy) | CGI timeout with streaming output (504) |
| [error/divide_by_zero.py](#wwwcgi-binerrordivide_by_zeropy) | crashing script (502) |
| [error/no_headers.py](#wwwcgi-binerrorno_headerspy) | output without headers (502) |
| [error/too_big.py](#wwwcgi-binerrortoo_bigpy) | output over the output limit (502) |
| [error/test.zxc](#wwwcgi-binerrortestzxc) | missing interpreter (500) |
| [post/cgi_post.py](#wwwcgi-binpostcgi_postpy) | POST body on stdin |
| [post/calc.py](#wwwcgi-binpostcalcpy) | urlencoded POST body |
| [post/echo_body.py](#wwwcgi-binpostecho_bodypy) | POST body integrity |
| [post/guestbook.py](#wwwcgi-binpostguestbookpy) | state between requests |

---

## GET

### www/cgi-bin/get/hello.py
> Returns a fixed plain-text greeting.
> ```bash
> curl -i http://127.0.0.1:8080/cgi-bin/get/hello.py
> ```
> ```bash
> # 200 OK
> # body: Hello, World!
> ```

### www/cgi-bin/get/print.py
> Lists the CGI environment variables set by the server (RFC 3875) as an HTML page.
> ```bash
> curl -s "http://127.0.0.1:8080/cgi-bin/get/print.py/extra/path?x=1"
> ```
> ```bash
> # <li>GATEWAY_INTERFACE = CGI/1.1</li>
> # <li>PATH_INFO = /extra/path</li>
> # <li>QUERY_STRING = x=1</li>, REQUEST_METHOD, SERVER_PORT, HTTP_* ...
> ```
> Browser: open the URL above.

### www/cgi-bin/path_info.py
> Prints SCRIPT_NAME, PATH_INFO and QUERY_STRING from the server.
> ```bash
> curl -s "http://127.0.0.1:8080/cgi-bin/path_info.py/extra/path?name=value"
> ```
> ```bash
> # SCRIPT_NAME = /cgi-bin/path_info.py
> # PATH_INFO = /extra/path
> # QUERY_STRING = name=value
> ```

### www/cgi-bin/download.py
> Sends a page as a download. PATH_INFO picks the page: `index.html` or `about.html`.
> ```bash
> curl -i http://127.0.0.1:8080/cgi-bin/download.py/about.html
> ```
> ```bash
> # header: Content-Disposition: attachment; filename="about.html"
> ```
> Browser: open the URL above, or click "Download this page" on `/about.html`.

### www/cgi-bin/get/query_basic.py
> Prints QUERY_STRING and each parsed parameter as plain text.
> ```bash
> curl -s "http://127.0.0.1:8080/cgi-bin/get/query_basic.py?name=Tetiana&lang=uk"
> ```
> ```bash
> # QUERY_STRING: 'name=Tetiana&lang=uk'
> # name = Tetiana
> # lang = uk
> ```

### www/cgi-bin/get/query_greeting.py
> Builds a greeting page: a fixed greeting for the chosen language, then one phrase picked at random from three in that language.
> Query parameters:
> - `name`: any text, default `stranger`;
> - `lang`: `en`, `nl`, `uk` or `fr` (case does not matter), default `en`; an unknown value also gives `en`.
> ```bash
> curl -s "http://127.0.0.1:8080/cgi-bin/get/query_greeting.py?name=Tetiana&lang=nl"
> ```
> ```bash
> # <h1>Hallo, Tetiana!</h1><p>one of 3 Dutch phrases, picked again on each request</p>
> ```
> Browser: open the URL above.

### www/cgi-bin/get/download.py
> Sends a page as a download. PATH_INFO picks the page: `index.html` or `about.html`.
> ```bash
> curl -i http://127.0.0.1:8080/cgi-bin/get/download.py/about.html
> ```
> ```bash
> # 200 OK
> # header: Content-Disposition: attachment; filename="about.html"
> ```
> Browser: open the URL above, or click "Download this page" on /about.html.

### www/cgi-bin/get/path_info.py
> Prints SCRIPT_NAME, PATH_INFO and QUERY_STRING set by the server.
> ```bash
> curl -s "http://127.0.0.1:8080/cgi-bin/get/path_info.py/extra/path?name=value"
> ```
> ```bash
> # PATH_INFO = /extra/path
> # SCRIPT_NAME = /cgi-bin/get/path_info.py
> # QUERY_STRING = name=value
> ```

### www/cgi-bin/get/cookies.py
> Sets two cookies of its own (`theme`, `lang`) and prints the cookie and session variables from the server.
> Tests that the script's `Set-Cookie` headers reach the client next to the server's `session_id` cookie (several `Set-Cookie` in one response).
> ```bash
> curl -i -c jar.txt http://127.0.0.1:8080/cgi-bin/get/cookies.py
> ```
> ```bash
> # Set-Cookie: session_id=<32 hex>; Path=/; HttpOnly
> # Set-Cookie: theme=dark; Path=/
> # Set-Cookie: lang=uk; Path=/
> # HTTP_COOKIE=
> # SESSION_ID=<id>
> # SESSION_REQUEST_COUNT=1
> # SESSION_CREATED=<HH:MM:SS>
> ```
> Second request with the saved cookies:
> ```bash
> curl -i -b jar.txt -c jar.txt http://127.0.0.1:8080/cgi-bin/get/cookies.py
> ```
> ```bash
> # no new session_id cookie, only theme and lang
> # HTTP_COOKIE=session_id=<id>; theme=dark; lang=uk
> # SESSION_ID=<same id>
> # SESSION_REQUEST_COUNT=2
> ```
> The same in one command, without a file: `-b ""` turns on curl's cookie engine, so the second URL gets the cookies from the first answer.
> ```bash
> curl -s -b "" http://127.0.0.1:8080/cgi-bin/get/cookies.py http://127.0.0.1:8080/cgi-bin/get/cookies.py
> ```
> ```bash
> # first answer:  SESSION_REQUEST_COUNT=1, HTTP_COOKIE=
> # second answer: same SESSION_ID, SESSION_REQUEST_COUNT=2, HTTP_COOKIE=session_id=<id>; theme=dark; lang=uk
> ```
> Without `-b` curl sends no cookies, so every call starts a new session (SESSION_REQUEST_COUNT stays 1).
> Browser: open the URL above and reload, SESSION_REQUEST_COUNT grows by 1.

### www/cgi-bin/get/status_404.py
> Sets the response status with a `Status: 404 Not Found` header.
> ```bash
> curl -i http://127.0.0.1:8080/cgi-bin/get/status_404.py
> ```
> ```bash
> # HTTP/1.1 404 Not Found
> # body: <h1>nope</h1>
> ```

### www/cgi-bin/get/sleep.py
> Sleeps 10 seconds before answering, which is below the CGI timeout.
> ```bash
> curl -i http://127.0.0.1:8080/cgi-bin/get/sleep.py
> ```
> ```bash
> # after ~10 s: 200 OK, body: Woke up after 10 seconds
> ```
> Constants: CGI timeout `kCgiTimeout` = 20 s; sleep time 10 s in the script. The sleep must stay below the timeout.

### www/cgi-bin/get/almost_too_big.py
> Writes output 1 KiB below the CGI output limit.
> ```bash
> curl -s -o /dev/null -w "%{http_code} %{size_download}\n" http://127.0.0.1:8080/cgi-bin/get/almost_too_big.py
> ```
> ```bash
> # 200 10484708
> ```
> Constant: output limit `kMaxCgiOutput` = 10 MiB , `LIMIT` in the script must match it.

---

## Bash

Not only Python: webserv runs each script with the interpreter set for its extension in the config, so any language with an interpreter works.

### www/cgi-bin/print.sh
> Prints a greeting, all environment variables and the current date as plain text.
> ```bash
> curl -s http://127.0.0.1:8080/cgi-bin/print.sh
> ```
> ```bash
> # Hello from Bash CGI
> # environment variables, sorted (GATEWAY_INTERFACE=CGI/1.1, ...)
> # Date: <current date>
> ```
> Browser: open the URL above.

---

## Errors

The server must answer with 5xx and keep serving other clients.

### www/cgi-bin/error/infinity_loop.py
> Loops forever without output.
> Tests a hung script that never answers, e.g. it waits forever for a database or an external API, or loops on some input.
> ```bash
> curl -i http://127.0.0.1:8080/cgi-bin/error/infinity_loop.py
> ```
> ```bash
> # after ~20 s: 504 Gateway Timeout, child is killed
> ```
> Constant: CGI timeout `kCgiTimeout` = 20 s.

### www/cgi-bin/error/infinity_loop_streaming.py
> Prints "test" every second forever.
> Tests that output does not extend the deadline: the CGI timeout counts from the script start, not from the last output. The server collects the whole output before it answers, so an endless script would hold a process, pipes and memory forever, while the client gets nothing.
> This is more in case of a bug in the script or a slow endpoint, which in the end can be used for a denial-of-service attack.
> ```bash
> curl -i http://127.0.0.1:8080/cgi-bin/error/infinity_loop_streaming.py
> ```
> ```bash
> # after ~20 s: 504 Gateway Timeout (output does not extend the deadline)
> ```
> Constant: CGI timeout `kCgiTimeout` = 20 s.

### www/cgi-bin/error/divide_by_zero.py
> Crashes with ZeroDivisionError before writing any output.
> ```bash
> curl -i http://127.0.0.1:8080/cgi-bin/error/divide_by_zero.py
> ```
> ```bash
> # 502 Bad Gateway
> ```

### www/cgi-bin/error/no_headers.py
> Writes a body without a header block.
> Tests that the server rejects invalid CGI output. RFC 3875 (6.2, 6.3) requires headers with at least one CGI field (Content-Type, Location or Status), then an empty line, then the body.
> ```bash
> curl -i http://127.0.0.1:8080/cgi-bin/error/no_headers.py
> ```
> ```bash
> # 502 Bad Gateway
> ```

### www/cgi-bin/error/too_big.py
> Writes output 1 byte over the CGI output limit.
> ```bash
> curl -i http://127.0.0.1:8080/cgi-bin/error/too_big.py
> ```
> ```bash
> # 502 Bad Gateway, child is killed
> ```
> Constant: output limit `kMaxCgiOutput` = 10 MiB, `LIMIT` in the script must match it.

### www/cgi-bin/error/test.zxc
> Empty script whose interpreter from the config (`/usr/zxc`) does not exist.
> ```bash
> curl -i http://127.0.0.1:8080/cgi-bin/error/test.zxc
> ```
> ```bash
> # 500 Internal Server Error 
> ```

---

## POST

Opening a URL in the browser always sends GET, so the scripts below answer 405 there (except `guestbook.py`, which shows its entries on GET).
POST can be sent with curl (commands below), an HTML form with `method="post"`, or the DevTools console on any page of `127.0.0.1:8080`:

```js
fetch("/cgi-bin/post/calc.py", {method: "POST", body: new URLSearchParams({a: 12, b: 5, op: "div"})}).then(r => r.text()).then(console.log)
```

`URLSearchParams` builds the urlencoded body and sets its Content-Type. For other scripts, change the URL and the body.

### www/cgi-bin/post/cgi_post.py
> Reads the POST body from stdin and echoes it back.
> ```bash
> curl -s -d "hello" http://127.0.0.1:8080/cgi-bin/post/cgi_post.py
> ```
> ```bash
> # Received: hello
> ```

### www/cgi-bin/post/calc.py
> Calculates `a op b` from a urlencoded form body, the format an HTML form sends.
> Body fields:
> - `a`, `b`: numbers;
> - `op`: `add`, `sub`, `mul` or `div`.
> ```bash
> curl -s -d "a=12&b=5&op=div" http://127.0.0.1:8080/cgi-bin/post/calc.py
> ```
> ```bash
> # <h1>12 / 5 = 2.4</h1>
> ```

### www/cgi-bin/post/echo_body.py
> Checks that the POST body arrived unchanged: compares CONTENT_LENGTH with the bytes received, and the body's sha256 with the expected one.
>
> By hand: send a file, then compare the printed sha256 with the local one.
> ```bash
> curl -s --data-binary @www/cgi-bin/post/echo_body.py http://127.0.0.1:8080/cgi-bin/post/echo_body.py
> ```
> ```bash
> shasum -a 256 www/cgi-bin/post/echo_body.py
> ```
> ```bash
> # bytes received : <file size>  -> MATCH
> # sha256         : <hash>  (no X-Body-Sha256 header, compare by hand)
> # <hash> is the same as in the shasum output
> ```
>
> By the script: send the expected hash in the `X-Body-Sha256` header, the script compares it.
> ```bash
> curl -s --data-binary @www/cgi-bin/post/echo_body.py -H "X-Body-Sha256: $(shasum -a 256 www/cgi-bin/post/echo_body.py | cut -d' ' -f1)" http://127.0.0.1:8080/cgi-bin/post/echo_body.py
> ```
> ```bash
> # sha256         : <hash>  -> MATCH
> ```
>
> `shasum -a 256`: `-a` picks the algorithm (the default is SHA-1). On Ubuntu, `sha256sum www/cgi-bin/post/echo_body.py` does the same.

### www/cgi-bin/post/guestbook.py
> Appends a guestbook entry to `data/guestbook.txt` next to the script and lists all entries.
> The script takes two methods: POST adds an entry, GET only shows the entries. So the entries are added with POST (curl below), and the result is viewed with GET, by opening the page in the browser.
> Body fields:
> - `name`: any text, default `anonymous`;
> - `message`: 1 to 500 characters (constant `MAX_MESSAGE` in the script).
> ```bash
> curl -i -d "name=Tetiana&message=Hello" http://127.0.0.1:8080/cgi-bin/post/guestbook.py
> ```
> ```bash
> # 201 Created, page lists the new entry
> # file created: www/cgi-bin/post/data/guestbook.txt
> ```
> Browser (GET): open http://127.0.0.1:8080/cgi-bin/post/guestbook.py to see all entries.
