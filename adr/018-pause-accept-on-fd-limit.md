# ADR 018: Stop accepting when there are no free fds

**Date:**  
**Recorded:** 2026-12-16  
**Deciders:** Tetiana

---

## Context

The number of fds is limited. When there are no free ones, accept() fails, but the new connection stays in the kernel backlog. poll() reports it again and again, and the loop runs without a pause.

## Decision

I decided to stop accepting new connections and wait for a free fd. Sooner or later a connection or a script finishes, or a timeout closes it. Then the server starts accepting again. New clients wait in the backlog during this time.

## Alternatives

- Do nothing, only write a warning to the log. Rejected: the loop runs without a pause and uses CPU for nothing.
- Set my own limit of connections and close everything above it. Rejected: I would have to guess the number. The real limit depends on the system, and getrlimit() is not allowed by the subject.

## Consequences

\+ Works with any fd limit  
\+ Open connections keep working  
\- New clients have to wait, and how long depends on the timeouts (ADR 017)
