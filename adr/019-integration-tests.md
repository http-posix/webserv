# ADR 019: Integration tests in Python

**Date:**  
**Recorded:** 2026-12-16  
**Deciders:** Tetiana

---

## Context

We tested the server by hand, with the scripts and commands we already had. This takes long, and it is easy to miss something. This happened with POST: we fixed one thing, but broke the method in general.

## Decision

I decided to make integration tests based on these scripts and commands. A Python script starts the real server, sends requests and checks the responses. We run it with make itest.

The tests also run in GitHub Actions, so on every pull request we see if something is broken.

## Alternatives

- Bash and curl. Rejected: fine for a few checks, but with many edge cases it takes too much time.

## Consequences

\+ Every pull request is checked automatically  
\+ Only the Python standard library, nothing to install  
\- Python 3 is needed to run the tests  
\- Load tests (siege) and leak checks are still done by hand: they are slow and need extra tools
