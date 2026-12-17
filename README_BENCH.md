## Benchmarks

webserv was load-tested with [wrk](https://github.com/wg/wrk), with nginx (1 worker,
keep-alive) running next to it on the same laptop as a reference. How the tests work, how to
run them and how to read the numbers: [`bench/README.md`](bench/README.md).

### webserv vs nginx (keep-alive)

| | Small page (968 B)<br>webserv | Small page (968 B)<br>nginx | Large file (10 MB)<br>webserv | Large file (10 MB)<br>nginx |
|---|---|---|---|---|
| Requests/sec | 28 087 | 65 896 | 30.8 | 647 |
| Throughput | 30 MB/s | 76 MB/s | 311 MB/s | 6.32 GB/s |
| p50 latency | 1.77 ms | 0.75 ms | 1.53 s | 74 ms |
| p99 latency | 2.06 ms | 0.88 ms | 6.43 s | 173 ms |
| Errors | 0 | 0 | 5 of 1 850 took > 10 s | 0 |

- **Small page:** webserv handles ~2.3× fewer requests per second than nginx, with no
  errors. Latency is steady: a typical request takes 1.77 ms, and even the slowest 1 in 100
  takes 2.06 ms.
- **Large file:** ~21× lower throughput than nginx. Profiling with macOS `sample` shows that
  most of the time goes to reading the whole file into memory before sending it, while the
  `poll()` loop itself takes only ~8 %. Sending the file in small pieces would be the next
  step to make this faster.

### What keep-alive gives webserv

*close* means every request opens a new TCP connection.

| | Small page<br>close | Small page<br>keep-alive | Large file<br>close | Large file<br>keep-alive |
|---|---|---|---|---|
| Requests/sec | 21 056 | 28 087 | 31.4 | 30.8 |
| p50 latency | 2.17 ms | 1.77 ms | 1.58 s | 1.53 s |
| p99 latency | 49.6 ms | 2.06 ms | 1.72 s | 6.43 s |

- **Small page:** keep-alive gives +33 % requests per second, and the slowest 1 % of
  requests wait ~24× less. Opening a TCP connection for every tiny answer is expensive.
- **Large file:** the same throughput, but with keep-alive some connections get served less
  often than others, so the slowest answers wait longer (p99 6.4 s vs 1.7 s).