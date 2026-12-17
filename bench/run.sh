#!/bin/bash
set -e
OUT=bench/results/$(date +%Y-%m-%d_%H%M)
mkdir -p "$OUT"

# Wait until closed connections leave TIME_WAIT; otherwise the next test
# may run out of client ports and get connect errors.
# Number of sockets in TIME_WAIT: netstat on macOS, ss on Linux (netstat is
# often not installed there).
time_wait() {
  if command -v netstat >/dev/null 2>&1; then
    netstat -an | grep -c TIME_WAIT
  else
    ss -tan state time-wait | tail -n +2 | wc -l
  fi
}
wait_ports() {
  while [ "$(time_wait)" -gt 500 ]; do
    echo "  waiting for TIME_WAIT to drain: $(time_wait)"
    sleep 5
  done
}

# Machine and tool versions, so the numbers can be put in context.
{ sw_vers 2>/dev/null || uname -a
  sysctl -n machdep.cpu.brand_string 2>/dev/null
  nginx -v 2>&1
  wrk -v 2>&1 | head -1; } > "$OUT/env.txt"

# keepalive: wrk reuses its 50 connections for the whole test (default HTTP/1.1).
# close:     wrk sends "Connection: close", so every request opens a new TCP connection.
for mode in keepalive close; do
  [ $mode = close ] && HDR=(-H "Connection: close") || HDR=()
  for port in 8080 8081; do
    [ $port = 8080 ] && srv=webserv || srv=nginx
    # close mode is measured for webserv only: on macOS nginx hits the client
    # port limit in this mode, so its numbers would measure the OS, not nginx.
    [ $mode = close ] && [ $srv = nginx ] && continue
    for path in index.html bench/big.bin; do
      url=http://localhost:$port/$path
      # few 10 MB responses fit in 20 s, so measure longer to get a usable p99
      [ $path = bench/big.bin ] && dur=60s || dur=20s
      echo "== $mode $srv $path ($dur)"
      wait_ports
      wrk -t2 -c10 -d5s "${HDR[@]}" "$url" > /dev/null          # warm-up, output discarded
      wait_ports
      # --timeout 10s: wrk's default 2 s would count slow 10 MB answers as timeouts
      wrk -t2 -c50 -d$dur --latency --timeout 10s "${HDR[@]}" "$url" \
        > "$OUT/wrk-$mode-$srv-$(basename $path).txt"
    done
  done
done
echo "Saved to $OUT"

# Build the summary table for this run.
"$(dirname "$0")/summary.sh" "$OUT"
