# ADR 001: I/O multiplexing: poll() over select(), epoll(), kqueue()

**Date:** 2026-05-20  
**Recorded:** 2026-12-18  
**Deciders:** Tetiana, Zach

---

## Context

The event loop has to watch many fds at the same time without blocking: listening sockets, client connections, CGI pipes. The subject allows select(), poll(), epoll and kqueue.

The project is evaluated on Linux, but Tetiana works at home on macOS. So the same code has to work on both systems.

## Decision

We decided to use poll(). It is POSIX, so the same code works on Linux and macOS.

## Alternatives

- epoll. Rejected: only on Linux.
- kqueue. Rejected: only on macOS and BSD.
- select(). Rejected: it works only with fds below FD_SETSIZE (1024).

## Consequences

\+ One version of the event loop for Linux and macOS  
\- poll() checks every fd on each call, so it gets slower with many connections. At the scale of this project this is fine
