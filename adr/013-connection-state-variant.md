# ADR 013: Connection state in std::variant

**Date:**  
**Recorded:** 2026-12-16  
**Deciders:** Tetiana

---

## Context

Connection reads a request, could run a CGI script, and sends a response. Every step needs different data.

## Decision

I used std::variant with three states: StateReading, StateCGI and StateWriting. Each state has only its own data.

In a project of this size it is hard to mix the data up. But this protection is cheap, and I wanted to practise std::variant.

## Alternatives

- Keep everything as private members of Connection, without a state. Rejected: too many private variables (pipes, pid, buffers, offsets) in one class. It is harder to read the code and to see which variable belongs to which step.

## Consequences

\+ It is easy to see which data belongs to which step  
\+ CGI pipes are closed automatically when the state changes  
\- std::get throws an exception if the state is wrong  
\- New syntax: std::get, std::get_if, std::holds_alternative