# ADR 110: Sessions: LRU table and random id

**Date:**  
**Recorded:** 2026-12-16  
**Deciders:** Tetiana

---

## Context

The bonus part requires cookies and sessions. The format of the implementation is free.

## Decision

I decided to keep only the session id in the cookie. The session data, a request counter and the creation time, is kept on the server, in one table for all server blocks. CGI scripts get it in the environment: SESSION_ID, SESSION_REQUEST_COUNT, SESSION_CREATED.

The table has a limit, kMaxSessions. When it is full, the server deletes the session that was not used for the longest time (LRU). It is made with std::unordered_map (find by id) and std::list (order of use), so the server never goes through the whole table. A session also lives only kTtl after the last request.

The id is 32 random hex characters from std::random_device. This gives 2^128 combinations, so it can't be guessed.

## Alternatives

- Pass the cookies only to the scripts, without a session table. Rejected: I wanted to make sessions and cookies work together.
- Go through the whole table to delete old sessions. Rejected: slower, O(n) instead of O(1).
- A counter, time or rand() as an id. Rejected: easy to guess.

## Consequences

\+ The table can't grow without a limit  
\+ CGI scripts can use the session too  
\- Sessions are lost after a restart  
\- With many new clients, a session that is still needed can be deleted
