# ADR 015: Close inherited fds in the CGI child

**Date:**  
**Recorded:** 2026-12-16  
**Deciders:** Tetiana

---

## Context

After fork() the CGI child gets copies of all fds of the server: listening sockets, other clients, pipes of other scripts. The script does not need them. But while the script runs, these sockets and pipes stay open, even if the server has already closed its own copies.

The usual solution is FD_CLOEXEC. The subject allows this flag, but it does not allow F_SETFD, and without it I can't set the flag.

## Decision

I decided to close all fds from 3 to kAssumedMaxFds in the child, before execve(). The script keeps only stdin, stdout and stderr.

## Alternatives

- FD_CLOEXEC on every fd. Rejected: F_SETFD is not allowed.
- Close fds up to the real limit of the system. Rejected: getrlimit() and sysconf() are not allowed, so I can't find the limit.

## Consequences

\+ The script gets only its own stdin, stdout and stderr  
\- Many close() calls for fds that are not open  
\- If the system allows more fds than kAssumedMaxFds, the ones above stay open
