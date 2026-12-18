# ADR 017: Timeouts for connections and CGI

**Date:**  
**Recorded:** 2026-12-16  
**Deciders:** Tetiana

---

## Context

I looked at which behaviour of a connection is normal, and which is not and should be treated as an error.

There is a list of known error cases, which are caught by syscalls:

- poll() shows an error in revents
- recv() or send() returns an error
- read() from a CGI pipe shows that the script crashed and the pipe is closed

But there are cases which syscalls can't catch:

- the client lost the internet, so FIN never comes
- the client is malicious and holds the connection on purpose
- the network is very slow: the client connected, but no data comes
- a CGI script hangs, and its pipe stays open

Connections like these hold fds, but syscalls can't help to identify them as "bad" connections. So I needed my own logic to catch them.

## Decision

I decided to use timeouts for these cases. There are three of them, all are constants in Connection:

- idle (kIdleTimeout): there is no activity from the client
- headers (kHeaderTimeout): against the slowloris attack. The client is active, so the idle timeout does not help here, but its headers never end. A normal request has to end
- CGI (kCgiTimeout): the script runs too long. For example, it has a bug or waits for a database that does not answer

The headers and CGI timeouts are counted from the start, so new data does not restart them.

For CGI I tested two scripts: an infinite loop and endless printing. They behave differently: the first one is silent, the second one sends data all the time. So we can't rely on the number of bytes: a slow client or a slow script sends little data, but it is normal, and a broken script can send a lot.

What we can control on the server side is time: in normal conditions a script should not run longer than kCgiTimeout.

## Alternatives

- Do nothing. Rejected: bad connections would hold fds until there are no free ones for good clients.
- Only one idle timeout for everything. Rejected: it does not help against slowloris. And while a script is running, a silent client is normal, it waits for the response.

## Consequences

\+ Silent clients and scripts that hang don't hold fds forever  
\- If a client sends the request body very slowly, byte by byte, it can still hold a connection for a long time  
\- A good script that just needs more time is stopped too
