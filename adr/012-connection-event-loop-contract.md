# ADR 012: Connection decides, EventLoop executes

**Date:**  
**Recorded:** 2026-12-16  
**Deciders:** Tetiana

---

## Context

poll() gives us events, and an event changes something in a connection. Depending on what happened there, the poll set has to change too: wait for writing, add a CGI pipe, or remove a closed connection.

So the question was: who says that it is time to do it, and who does it?

## Decision

I used the single responsibility principle. Responsibilities we have here:

- manage poll(): PollManager
- work inside a connection: Connection
- connect them together: EventLoop

EventLoop manages the other two with a common language: instructions. Connection returns instructions, EventLoop executes them. All instructions are in one enum with readable names, so the flow is easy to follow.

## Alternatives

- One big class that does everything (god class). Rejected: hard to read and hard to change.
- Reactor pattern: a class with virtual methods for each type of fd. Rejected: a lot of new syntax, I decided not to make the task more complicated.

## Consequences

\+ Connection does not need to know how poll() works  
\+ PollManager knows nothing about connections, it only has a list of fds  
\+ Connection never deletes itself, EventLoop does it  
\- To follow one event, you have to read three classes: EventLoop, Connection and PollManager
