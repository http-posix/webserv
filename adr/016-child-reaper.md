# ADR 016: ChildReaper for CGI processes

**Date:**  
**Recorded:** 2026-12-16  
**Deciders:** Tetiana

---

## Context

A finished CGI process stays a zombie until the server calls waitpid().

## Decision

I decided to make a separate class, ChildReaper, with one responsibility: keep the pids of CGI processes and reap them. On every loop iteration it checks all of them once with waitpid() and WNOHANG.

A zombie does not create extra load, so it is fine to reap it on the next loop iteration, and not right away, for example in OnWritable(). But OnWritable() is not called if the connection is closed, for example when the client leaves while the script is running. Then the server kills the script, and ChildReaper reaps it later.

With a separate class I can also call it in the destructor of EventLoop. It kills the scripts that are still running and reaps them, so zombies are reaped even if the server shuts down immediately.

## Alternatives

- Blocking waitpid() in the server. Rejected: the whole server waits for one script.
- One waitpid() with WNOHANG in the parent. Rejected: if the script has not finished yet, the server never comes back to it.
- Reap in the destructor of Connection. Rejected: with keep-alive a connection can live long, and its zombies would live as long as the connection.

## Consequences

\+ No zombies, and one script does not block the others  
\+ Reaping does not depend on how the script ended  
\- A zombie can live until the next loop iteration  
