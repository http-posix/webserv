# ADR 011: Error on a listening socket stops the server

**Date:**  
**Recorded:** 2026-12-16  
**Deciders:** Tetiana

---

## Context

The server can listen on several host:port pairs. One of these sockets can fail while the others still work.

## Decision

I decided to write the error to the log and stop the whole server.

The list of addresses comes from the config file. A server without one of them is already a different server, not the one from the config.

## Alternatives

- Close only the broken socket and keep the others. Rejected: it would not be the server from the config.

## Consequences

\+ The list of listening sockets never changes while the server is running, so the code is simpler  
\- One broken address stops the working ones too  
\- Open connections are closed at once
