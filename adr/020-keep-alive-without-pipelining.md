# ADR 020: Keep-alive without pipelining

**Date:**  
**Recorded:** 2026-12-16  
**Deciders:** Tetiana

---

## Context

In HTTP/1.1 the connection stays open after a response. The client can send the next request after it gets the response (keep-alive), or send several requests at once without waiting (pipelining).

## Decision

I decided to support keep-alive, but not pipelining.

[RFC 9112](https://www.rfc-editor.org/rfc/rfc9112.html) has no direct requirement to support pipelining (9.3.2). But the client must know what happened to its requests. If the server answers with Connection: close, it does not process any more requests from this connection (9.6), and the client can send them again.

So if the buffer is not empty after a complete request, the server answers this request with Connection: close and closes the connection.

## Alternatives

- Support pipelining. Rejected: more complicated, and browsers and curl don't use it.
- Close the connection after every response, as we did before. Rejected: every new connection needs a new three-way TCP handshake, and this extra time makes the processing slower.

## Consequences

\+ Fewer new connections  
\+ No request is lost silently  
\- A client with pipelining has to send the other requests again  
\- An open connection holds its fd until the idle timeout, even if there are no more requests
