# Benchmarks

I wanted to see how our webserv behaves under load: how many requests it can
handle, how long clients wait, and whether it breaks. Numbers on their own
don't say much, so I ran nginx next to it on the same laptop as a reference.

Results and the takeaways are in the main [README](../README.md#benchmarks).
The run used there is in [`results/2026-12-17_1651/`](results/2026-12-17_1651/).

## What's in here

| File | What it is |
|---|---|
| `nginx.conf` | nginx set up to be close to webserv: 1 worker, no access log, keep-alive on, same `www` folder, port 8081 |
| `run.sh` | runs all the tests, saves the raw output and builds the summary table |
| `summary.sh` | turns the raw output of one run into a markdown table (`summary.md`) |
| `results/<run>/` | raw wrk output of one run plus `summary.md` |

## How to run it

You need `wrk` and `nginx`:

- **macOS:** `brew install wrk nginx`
- **Ubuntu:** `sudo apt install wrk nginx`. Without sudo (e.g. on school
  machines) wrk can be built from source: `git clone https://github.com/wg/wrk`,
  run `make` in that folder and add it to `PATH` (`export PATH="$PWD:$PATH"`),
  because `run.sh` calls `wrk` by name. nginx needs to be installed already.
  The Ubuntu package also starts its own nginx service on port 80; it doesn't
  get in the way, our nginx runs separately on 8081.

Run everything from the repository root.

1. Create the large test file (10 MB of random bytes, it's in `.gitignore`):
   ```bash
   mkdir -p www/bench
   head -c 10485760 /dev/urandom > www/bench/big.bin
   ```
2. In `bench/nginx.conf`, set `root` to the absolute path of your `www` folder.
3. Terminal 1: start webserv on port 8080 (release build, no debug logs).
4. Terminal 2: start nginx on port 8081 (Ctrl+C stops it):
   ```bash
   nginx -c "$PWD/bench/nginx.conf" -g 'daemon off;'
   ```
5. Terminal 3:
   ```bash
   bench/run.sh      # ~7 minutes, prints the summary table at the end
   ```

To run a single test by hand, with the servers running:
```bash
wrk -t2 -c50 -d20s --latency --timeout 10s http://localhost:8080/index.html
```

## How the tests work

wrk and both servers run on the same laptop and talk over localhost.

The load comes from [wrk](https://github.com/wg/wrk). With `-c50` it keeps 50
connections open, and each one sends the next request as soon as it gets an
answer. So the server is always 100 % busy, and we measure how much it can do
at most and how long clients wait while it's that busy.

Two files:

- `index.html` (968 B): how many requests per second the server handles.
- `bench/big.bin` (10 MB): how fast it sends data.

Two modes:

- **keep-alive**: normal HTTP/1.1, each client reuses one connection for all
  its requests. Measured for webserv and nginx.
- **close**: wrk sends `Connection: close`, so every request opens a new TCP
  connection. Measured for webserv only, to see what keep-alive gives us. I
  skipped nginx here: on macOS it ran out of client ports in this mode, so the
  numbers showed a limit of the OS, not of nginx.

Before each test the script:

1. **Waits for free ports.** A closed TCP connection stays in `TIME_WAIT` for
   about 30 s on macOS (60 s on Linux) and keeps its port. Without the wait, a test could start
   with no ports left and get connect errors.
2. **Warms up** for 5 s and throws that result away. The first seconds are
   slower for reasons that have nothing to do with the server code: the OS
   still has to load the file into its page cache, the program code into
   memory, and so on. Load-testing tools do the same: they send requests
   during a warm-up time but don't collect the results, e.g.
   [ReadyAPI test warm-up](https://support.smartbear.com/readyapi/docs/performance-tests/set-up-load-tests/test-warm-up/).

Then it measures: 20 s for the small page, 60 s for the big file (fewer
answers per second, so it needs more time to collect enough). wrk waits up to
10 s per answer (`--timeout 10s`); its default of 2 s was too short for 10 MB
answers under full load and hid the real latency.

## How to read the numbers

- **Requests/sec**: answers per second, all connections together.
- **Transfer/sec**: bytes per second. The main number for the 10 MB file.
- **p50 latency**: the typical wait. Half of the requests were faster.
- **p99 latency**: line up 100 requests from fastest to slowest, p99 is the
  99th. It shows how long the unlucky clients wait. p99 close to p50 means the
  server is steady.
- **Socket errors**: failed connections. `timeout` means an answer took longer
  than 10 s; it still arrived, wrk just didn't count it as normal.

A sanity check I used: with 50 busy connections, the typical wait should be
about `50 / Requests per second`. For webserv: 50 / 28 087 ≈ 1.78 ms, measured
p50 is 1.77 ms. If these are far apart, connections were idle for some reason
and the run should be repeated.

## Warnings in the webserv log during the tests

At the end of each test webserv logs `recv failed` or `send failed`, about one
per wrk connection. This is expected.

When the test time is up, wrk just closes its sockets, even if an answer is
still on its way. If a socket is closed with unread data in it, the kernel
doesn't end the connection with a normal FIN but resets it with an RST. On the
server side the next `recv()` or `send()` on that socket returns -1
(`ECONNRESET`, see `man 2 recv` and `man 2 send`), and webserv closes it.

Which of the two shows up depends on what the connection was doing at that
moment:

- **small page**: the answer is tiny and goes out in one `send()`. Most of the
  time the connection is waiting for the next request, so the reset shows up
  in `recv()`.
- **10 MB file**: the connection is in the middle of sending the file, so the
  reset shows up in `send()`.
