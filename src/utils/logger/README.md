## Logger

A simple logger for development and debugging.  
Implemented as a Meyers Singleton — a function-local static instance, constructed on first use and destroyed at exit.

**Build flags:**  
`make` — INFO / WARN / ERROR to terminal. LOG_DEBUG compiles to nothing.  
`make DBG=1` — adds DEBUG level
`make DBG=1 LOG=1` — adds a copy in log/ directory  

**PrintMsg:**  
Logger::PrintMsg("message") — static helper for standard output.

**Macros:**  
LOG_DEBUG("message") — development only
LOG_INFO("message") — normal lifecycle events
LOG_WARN("message") — the client or the environment misbehaved, we handled it
LOG_ERROR("message") — webserv itself failed

**Usage**
```
#include "utils/logger/logger.hpp"

LOG_INFO("server started");                 // no context
LOG_INFO("server built", srv_id_);          // server context
LOG_DEBUG("recv 96 bytes", LogCtx());       // connection context (inside Connection)
```

Every macro takes the message first. The second argument is optional: a `LogContext`.

`LogContext` has two fields:
 - `srv_id` — the server, `host:port`. Printed as `[127.0.0.1:8080]`.
 - `fields` — the connection: `conn=N fd=N STATE pid=N`. Empty for logs without a connection.

You can pass a plain string (like `srv_id_`). It becomes a `LogContext` with only `srv_id` set.

`Connection::LogCtx()` builds the full context of a connection:
 - `conn` — connection number. Starts at 1 and is never reused, even if the fd is.
 - `fd` — socket fd of the connection
 - `STATE` — `READ`, `WRITE` or `CGI`
 - `pid` — CGI child process, `-` when not in CGI

Who passes what:
 - Connection, and EventLoop for a connection: `LogCtx()`
 - Server, and EventLoop for a listener: `srv_id_`
 - PollManager, Socket, poll() errors, startup: no context

Each macro also adds the file name and line number of the call.

**Output format**
```
time         level       file:line              [srv_id]          fields                          message
18:16:48.586 [--DEBUG--] connection.cpp:98      [127.0.0.1:8080]  conn=1   fd=6   READ  pid=-     recv 96 bytes
18:16:48.587 [--DEBUG--] connection.cpp:165     [127.0.0.1:8080]  conn=1   fd=6   CGI   pid=55734 request parsed, body 3 bytes
18:16:48.650 [--INFO---] server.cpp:38          Server built for: 127.0.0.1:8080
```
Columns have a fixed width, so they line up.
If a log has no context, the `[srv_id]` and `fields` columns are skipped.

To find one server or one connection in a log file:
```
grep "127.0.0.1:8080" log/<file>.log
grep "conn=2 " log/<file>.log
```

Run `make demo` to see it in action.

**Notes**
 - STDERR contains ANSI codes, while file output does not.
 - PrintMsg writes to stdout and is meant for user-facing greetings, not for log records.
