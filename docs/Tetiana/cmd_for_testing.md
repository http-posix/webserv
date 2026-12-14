# Commands for testing

Host and port in the commands: `localhost:8080` / `127.0.0.1:8080`. Adjust them if another config is used.

**Reading `-v` output:**
- `>` is what curl sent to the socket (the request)
- `<` is what the server returned (status and response headers)
- `*` is curl's own info (connecting, connection reuse, etc.)

## Basic GET

Response body only

```bash
curl http://localhost:8080/
```

\+ status line and response headers

```bash
curl -i http://localhost:8080/
```

Full request/response exchange

```bash
curl -v http://localhost:8080/
```

Status code only

```bash
curl -s -o /dev/null -w "%{http_code}\n" http://localhost:8080/
```

> **Tip:** `-w "%{http_code}\n"` is handy for test scripts. Loop over requests and compare status codes without reading the full output.

## Methods

POST with a body

```bash
curl -X POST -d "name=value" http://localhost:8080/upload
```

POST a file as-is

```bash
curl -X POST --data-binary @file.txt http://localhost:8080/upload
```

Multipart upload (like a form)

```bash
curl -F "file=@photo.png" http://localhost:8080/upload
```

DELETE

```bash
curl -X DELETE http://localhost:8080/upload/file.txt
```

Unsupported method → expect 405/501

```bash
curl -X PUT http://localhost:8080/
```

> **Note:** `-d` without `-X` makes curl switch to POST on its own and add `Content-Type: application/x-www-form-urlencoded`. Worth knowing if your parser checks Content-Type.

## Headers

Different Host (server_name)

```bash
curl -H "Host: example.com" http://localhost:8080/
```

Chunked body

```bash
curl -H "Transfer-Encoding: chunked" -d "hello" http://localhost:8080/upload
```

No keep-alive

```bash
curl -H "Connection: close" http://localhost:8080/
```

Send as HTTP/1.0

```bash
curl --http1.0 http://localhost:8080/
```

## Errors and limits

404 + your custom error page?

```bash
curl -v http://localhost:8080/nope.html
```

Large body → 413

```bash
curl -d "$(head -c 2000000 /dev/zero | tr '\0' 'a')" http://localhost:8080/upload
```

Path traversal, must not serve the file

```bash
curl --path-as-is http://localhost:8080/../../etc/passwd
```

Follow redirect (301/302)

```bash
curl -L http://localhost:8080/old
```

## CGI

PATH_INFO + QUERY_STRING

```bash
curl -v "http://localhost:8080/cgi-bin/get/hello.py/extra/path?name=value"
```

Body → CGI stdin

```bash
curl -X POST -d "a=1&b=2" http://localhost:8080/cgi-bin/post/cgi_post.py
```

Status and errors from scripts (moved here from the section "different")


```bash
curl -i 127.0.0.1:8080/cgi-bin/get/status_404.py
```

```bash
curl -i 127.0.0.1:8080/cgi-bin/get/hello.py
```

```bash
curl -i 127.0.0.1:8080/cgi-bin/error/no_headers.py
```

```bash
curl -i 127.0.0.1:8080/cgi-bin/error/infinity_loop.py
```

```bash
curl -s -d "hello=world" http://127.0.0.1:8080/cgi-bin/post/echo_body.py
```

```bash
curl -s -d "a=12&b=5&op=div" http://127.0.0.1:8080/cgi-bin/post/calc.py
```

## Keep-alive

### curl: the same connection for two requests

Two requests, look for "Re-using existing connection"

```bash
curl -v http://localhost:8080/ http://localhost:8080/
```

Only the connection lines from `-v`

```bash
curl -v http://localhost:8080/ http://localhost:8080/ 2>&1 | grep -iE 'connected|re-?using|left intact|closing'
```

```bash
# * Connected to localhost ...
# * Connection #0 to host localhost left intact
# * Re-using existing connection #0 ...      (wording depends on curl version)
```

Client port and number of new connections. A TCP connection is "client IP + port, server IP + port", so the same local port = the same connection.

```bash
curl -s -o /dev/null -o /dev/null -w 'port=%{local_port} new_connects=%{num_connects}\n' http://localhost:8080/ http://localhost:8080/
```

```bash
# port=54321 new_connects=1
# port=54321 new_connects=0     the same port -> no new connection
```

The same with `Connection: close`

```bash
curl -s -o /dev/null -o /dev/null -H "Connection: close" -w 'port=%{local_port} new_connects=%{num_connects}\n' http://localhost:8080/ http://localhost:8080/
```

```bash
# different ports, both are new_connects=1
```

HTTP/1.0 always closes: expect 1, then 1

```bash
curl -0 -s -o /dev/null -o /dev/null -w 'port=%{local_port} new_connects=%{num_connects}\n' http://localhost:8080/ http://localhost:8080/
```

### Server log: the same `conn=N`

`conn` is better proof than `fd`: fd numbers are reused after close, `conn` is unique. Needs a `DEBUG_MODE` build.

```bash
./webserv config/mac_os.conf 2>&1 | grep -E 'accept from|recv|fully sent|closed'
```

```bash
# conn=1 fd=5 READ ... accept from 127.0.0.1:54321
# conn=1 fd=5 READ ... recv 78 bytes
# conn=1 fd=5 READ ... response fully sent, waiting for next request
# conn=1 fd=5 READ ... recv 78 bytes          second request, same conn, no accept
```

### nc: sequential requests by hand

Second request goes after the first response (keep-alive, not pipelining). Expect two `HTTP/1.1 200` responses and one `conn` in the log.

```bash
(printf 'GET / HTTP/1.1\r\nHost: localhost\r\n\r\n'; sleep 1; printf 'GET / HTTP/1.1\r\nHost: localhost\r\n\r\n'; sleep 1) | nc localhost 8080
```

Interactive: type a request, get the response, type the next one

```bash
nc localhost 8080
```

In a second terminal at the same time: one client line the whole time

```bash
lsof -iTCP:8080 -sTCP:ESTABLISHED
```

Idle timeout: type nothing, the server closes the connection after 30 s

```bash
nc localhost 8080
```

### Under load: accepts vs requests

200 requests. With keep-alive about 10 `accept from` lines, without it about 200. Check `siege -C` first: keep-alive depends on `connection` in the siege config. `ab -k` sends HTTP/1.0, which we always close.

```bash
siege -c 10 -r 20 http://localhost:8080/
```

```bash
grep -c 'accept from' server.log
```

## Pipelining

Two requests in one packet. We don't support pipelining: the second request is lost with the old parser.

```bash
(printf 'GET / HTTP/1.1\r\nHost: localhost\r\n\r\nGET / HTTP/1.1\r\nHost: localhost\r\n\r\n'; sleep 3) | nc 127.0.0.1 8080
```

Check pipelining during CGI: one response with `Connection: close`, in the log "data during cgi discarded", then "closing"

```bash
(printf 'GET /cgi-bin/get/sleep.py HTTP/1.1\r\nHost: localhost\r\n\r\n'; sleep 1;  printf 'GET / HTTP/1.1\r\nHost: localhost\r\n\r\n'; sleep 15) | nc 127.0.0.1 8080
```

## Timeouts

Give up if it hangs

```bash
curl --max-time 5 http://localhost:8080/cgi-bin/get/sleep.py
```

### Idle send

To create `/big.bin` change root to `www` or what is in config:

```bash
dd if=/dev/zero of=<root>/big.bin bs=1m count=50
```

```bash
(printf 'GET /big.bin HTTP/1.1\r\nHost: localhost\r\n\r\n'; sleep 120) | nc localhost 8080 | sleep 120
```

or

```bash
python3 tests/script/idle_send.py
```

## strace in notes

## bash scripts

```text
The logger writes to the file only what passes through Logger::Log.
External stderr output does not end up there.
To intercept it at startup:
```

```bash
./webserv config/cgi 2>&1 | tee -a run.log
```

### Processes

> awk 'NR==1 || /[.]py/' - prints the header and lines containing `.py`;
>          the brackets stop `awk` from matching itself
> [.]py -  script type
> pid - process
> ppid - parent process
> stat - process state
>        Z - zombie, finished but still in table
>        R - running; if it lasts long, maybe an infinite loop,
>        S - sleep and wait for event,
>        T - stopped
> etime - process lifetime  [[dd-]hh:]mm:ss

```bash
ps -ax -o pid,ppid,stat,etime,%cpu,command | awk 'NR==1 || /[w]ebserv|[.]py/ || $3 ~ /^Z/'
```

The same every second

```bash
while true; do
  clear
  date
  ps -ax -o pid,ppid,stat,etime,%cpu,command | awk 'NR==1 || /[w]ebserv|[.]py/ || $3 ~ /^Z/'
  sleep 1
done
```

## siege

Config file
~/.siege/siege.conf (created on first run) MacOS
~/.siege/siege.conf or /etc/siege/siegerc Ubuntu

Useful config keys in siege.conf:
• connection = keep-alive (default) reuses one TCP connection for several requests. Set connection = close if keep-alive is not implemented yet.
• protocol = HTTP/1.1 is the HTTP version siege sends.
• parser = false stops siege from also fetching images and CSS linked in the page.

| Flag | Meaning | Example |
| --- | --- | --- |
| `-c N` | Concurrent: N virtual clients at the same time (up to N open connections) | `-c 50` |
| `-t T` | Time: run for T, then stop and print the report. `S` = seconds, `M` = minutes, `H` = hours | `-t 30S`, `-t 1M` |
| `-r N` | Repetitions: each client sends N requests, then stop. Total = c × r. Use either `-t` or `-r`, not both | `-r 100` |
| `-b` | Benchmark: no pause between requests (maximum load) | `-b` |
| `-d N` | Delay: each client waits a random 0–N seconds between requests. Ignored with `-b` | `-d 1` |
| `-v` | Verbose: print every request and its status line | `-v` |
| `-f FILE` | Read URLs from a file, one per line | `-f urls.txt` |

Without `-t` and `-r`, siege runs until you press Ctrl+C. Ctrl+C at any time also prints the report.

Commands used for webserv:

1. Smoke test: does the basic path work?

```bash
siege -c 1 -r 10 http://localhost:8080/
```

2. Several clients at once

```bash
siege -c 10 -r 100 http://localhost:8080/
```

3. Eval-style stress test on a simple page

```bash
siege -b -c 50 -t 1M http://localhost:8080/
```

4. Large file: tests partial send() and the write offset

macOS

```bash
mkfile 10m www/big.bin
```

Ubuntu

```bash
fallocate -l 10M www/big.bin
```

```bash
siege -b -c 20 -t 1M http://localhost:8080/big.bin
```

5. Endurance: "siege indefinitely" - stop with Ctrl+C

```bash
siege -b -c 50 http://localhost:8080/
```

Optional: POST

```bash
siege -c 5 -r 10 "http://localhost:8080/upload POST data=1"
```

## Monitoring the server

Run the server in one terminal, siege in a second, and the monitors below in a third. macOS has no `/proc` and no `watch` command, so it uses `lsof` and a shell loop.

| What | macOS | Ubuntu |
| --- | --- | --- |
| Open fd count, every second | `while true; do lsof -p $(pgrep webserv) \| wc -l; sleep 1; done` | `watch -n1 "ls /proc/$(pgrep webserv)/fd \| wc -l"` |
| TCP sockets only | `lsof -a -p $(pgrep webserv) -i TCP` | `lsof -a -p $(pgrep webserv) -i TCP` or `ss -tanp \| grep webserv` |
| Hanging connections | `lsof -a -p $(pgrep webserv) -i TCP \| grep CLOSE_WAIT` | same, or `ss -tanp state close-wait \| grep webserv` |
| Memory and CPU | `top -pid $(pgrep webserv)` | `top -p $(pgrep webserv)` |
| Zombie processes (CGI) | `while true; do ps -ef \| grep defunct \| grep -v grep; sleep 1; done` | `watch -n1 "ps -ef \| grep defunct \| grep -v grep"` |

`ulimit -n` controls how many file descriptors one process may open. It works the same on macOS and Ubuntu.

| Command | Effect |
| --- | --- |
| `ulimit -n` | Show the current limit |
| `ulimit -n 4096` | Set the limit for this terminal and the programs started from it |
| `ulimit -Hn` | Show the hard limit; the soft limit cannot go above it |
