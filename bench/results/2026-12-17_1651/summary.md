| | index.html<br>keepalive webserv | index.html<br>keepalive nginx | index.html<br>close webserv | big.bin<br>keepalive webserv | big.bin<br>keepalive nginx | big.bin<br>close webserv |
|---|---|---|---|---|---|---|
| Requests/sec | 28087.45 | 65896.13 | 21056.10 | 30.79 | 646.78 | 31.42 |
| Transfer/sec | 30.32MB | 75.85MB | 22.63MB | 311.06MB | 6.32GB | 314.39MB |
| p50 latency | 1.77ms | 752.00us | 2.17ms | 1.53s | 73.77ms | 1.58s |
| p99 latency | 2.06ms | 0.88ms | 49.62ms | 6.43s | 172.56ms | 1.72s |
| Socket errors | 0 | 0 | 0 | timeout 5 | 0 | 0 |
