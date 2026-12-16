# webserv

A from-scratch HTTP/1.1 web server written in C++17, built as part of the 42
School curriculum.

## Description

The goal of this project is to understand how web servers work by implementing
one from the ground up, without relying on an existing HTTP library or
framework. The server speaks HTTP/1.1 over TCP, serves static files, executes
CGI scripts, and is configured with an nginx-inspired configuration file.

The implementation is single-process and event-driven. All sockets are
non-blocking and multiplexed with `poll(2)`, so one process can serve multiple
clients, multiple server blocks, and CGI pipes concurrently. A slow or
misbehaving client or CGI script does not block the rest of the server.

### Main features

- HTTP/1.1 request parsing: request line, headers, `Content-Length` and
  chunked request bodies, query strings, and `PATH_INFO`
- Multiple `server` blocks and virtual hosts in one process
- nginx-inspired configuration with `server` and `location` blocks
- Static file serving with configurable `root` and `index`
- `GET`, `POST`, and `DELETE` methods, configurable per location
- File uploads (`POST`) and file deletion (`DELETE`) with size limits
- CGI/1.1 execution with per-extension interpreters (Python, Bash, ...)
- Redirects (`return`), custom error pages (`error_page`), autoindex
- Cookie-based sessions with LRU eviction
- Request body limits (`client_max_body_size`, `413`)
- Path traversal protection, malformed request handling (`400`), and
  configurable timeouts for CGI processes (`504`)
- Built-in logger with release/debug modes
- Unit tests, integration tests against the real binary, and CI
- Architecture Decision Records (ADRs) documenting the main technical choices

## Project structure

```
src/
	 main.cpp         # Entry point: signal setup and top-level error handling
	 app/             # Application startup and server orchestration
	 config/          # Configuration tokenizer and parser
	 http/            # HTTP parsing, routing, requests, responses, sessions
	 io/              # Sockets, connections, poll event loop, signals
	 cgi/             # CGI process execution and environment
	 utils/           # Logger, exceptions, POSIX helpers

adr/                 # Architecture Decision Records
config/              # Example configuration files and configuration manual
docs/                # Notes, conventions, and background material
error_pages/         # Default error pages
tests/               # Unit tests and integration tests
www/                 # Example website, CGI scripts, and upload targets
```

The code is organized one module per folder, inside `src/`. Include paths are
relative to `src/`. See [docs/PROJECT_CONVENTIONS.md](docs/PROJECT_CONVENTIONS.md)
for naming, formatting, and structure rules.

## Instructions

### Requirements

- A POSIX system (Linux or macOS)
- A C++17 compiler (`c++`, `g++`, or `clang++`)
- GNU Make
- Python 3 (only for the integration test runner; standard library only)

No external libraries are required.

### Compilation

From the repository root:

```bash
make
```

This produces the `webserv` binary in the repository root.

Other build targets:

| Command | Description |
|---|---|
| `make` | Release build (`-DNDEBUG`) |
| `make DBG=1` | Debug build with debug logging and assertions |
| `make DBG=1 LOG=1` | Debug build with logging written to a file |
| `make re` | Full rebuild |
| `make clean` | Remove object files |
| `make fclean` | Remove object files and the binary |

### Execution

```bash
./webserv [configuration_file]
```

If no configuration file is given, `config/default_config` is used (relative to
the current working directory). The server runs in the foreground; stop it with
`Ctrl+C` (`SIGINT`), which shuts it down cleanly.

Examples:

```bash
./webserv                              # use config/default_config
./webserv config/default_config        # explicit config
./webserv config/scripts.conf          # config for the CGI demo scripts
```

The default configuration starts two servers on `127.0.0.1:8080` and
`127.1.0.1:8080` and serves the `www/` directory.

### Tests

```bash
make test                    # unit tests (doctest)
make itest                   # integration tests against the real binary
make itest SLOW=1            # include slow cases (CGI timeout)
make itest K=cgi             # only tests matching an area or name
make test_clean              # remove test binaries and objects
```

Integration tests use their own configuration and fixtures under
`tests/integration/`. See
[tests/integration/README.md](tests/integration/README.md) for details.

## Configuration

The configuration syntax is inspired by nginx: directives end with `;`, blocks
are wrapped in `{ }`, and `#` starts a comment. A minimal configuration:

```nginx
server
{
    hostname 127.0.0.1;
    listen 8080;
    root www;
    index index.html;

    client_max_body_size 1mb;
    error_page 404 error_pages/404.html;

    location /upload
    {
        methods POST DELETE;
        upload_enable on;
        upload_store www/temp/;
    }

    location /cgi-bin
    {
        methods GET POST;
        cgi .py /usr/bin/python3;
    }
}
```

Supported directives include `hostname`, `listen`, `root`, `index`,
`error_page`, `client_max_body_size`, `methods`, `return`, `autoindex`,
`upload_enable`, `upload_store`, and `cgi`. See
[config/README.md](config/README.md) for the full configuration manual and
example files.

## Usage examples

With the server running on `127.0.0.1:8080`:

```bash
# Serve the index page
curl -i http://127.0.0.1:8080/

# Trigger a custom 404 page
curl -i http://127.0.0.1:8080/does-not-exist.html

# Follow the configured redirect
curl -i http://127.0.0.1:8080/google

# Upload a file
curl -i -X POST \
  -H 'Content-Disposition: attachment; filename="hello.txt"' \
  --data-binary @hello.txt \
  http://127.0.0.1:8080/upload

# Delete an uploaded file
curl -i -X DELETE http://127.0.0.1:8080/delete/hello.txt

# Run a CGI script
curl -i "http://127.0.0.1:8080/cgi-bin/get/hello.py?name=webserv"
```

## Documentation

- [config/README.md](config/README.md) - configuration syntax and directives
- [adr/README.md](adr/README.md) - architecture decision records
- [docs/PROJECT_CONVENTIONS.md](docs/PROJECT_CONVENTIONS.md) - coding standards
- [tests/integration/README.md](tests/integration/README.md) - integration tests
- [docs/](docs/) - background notes on HTTP, CGI, sockets, and testing

## Team and ownership

| Area | Owner |
|---|---|
| Event loop and connection handling | Tetiana |
| CGI execution | Tetiana |
| Build system and conventions | Tetiana |
| HTTP parsing | Zach |
| Request routing and response generation | Zach |
| Configuration | Zach |

## Resources

Classic references used while designing and implementing the project:

**HTTP and CGI**

- [RFC 9110: HTTP Semantics](https://www.rfc-editor.org/rfc/rfc9110)
- [RFC 9112: HTTP/1.1](https://www.rfc-editor.org/rfc/rfc9112)
- [RFC 3875: The Common Gateway Interface (CGI) Version 1.1](https://www.rfc-editor.org/rfc/rfc3875)
- [RFC 6265: HTTP State Management Mechanism (Cookies)](https://www.rfc-editor.org/rfc/rfc6265)
- [MDN: HTTP documentation](https://developer.mozilla.org/en-US/docs/Web/HTTP)
- [RFC 6266: Content-Disposition in HTTP](https://www.rfc-editor.org/rfc/rfc6266)

**Network programming and I/O**

- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/)
- [The Linux Programming Interface (TLPI)](https://man7.org/tlpi/)
- [poll(2) - Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
- [The Open Group: poll, ppoll](https://pubs.opengroup.org/onlinepubs/9799919799/functions/poll.html)
- [The C10K Problem](https://www.kegel.com/c10k.html)
- [POSIX.1-2024 / Single UNIX Specification](https://pubs.opengroup.org/onlinepubs/9799919799/)

**Web servers and configuration**

- [nginx documentation](https://nginx.org/en/docs/)
- [nginx: Managing Configuration Files](https://docs.nginx.com/nginx/admin-guide/basic-functionality/managing-configuration-files/)
- [ngx_http_core_module](https://nginx.org/en/docs/http/ngx_http_core_module.html)
- [Apache mod_cgi](https://httpd.apache.org/docs/current/mod/mod_cgi.html)

**C++**

- [cppreference](https://en.cppreference.com/)
- [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines)
- [Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html)
- [learncpp.com](https://www.learncpp.com/)

A longer, annotated list is kept in [docs/Tetiana/articles.md](docs/Tetiana/articles.md).

## AI usage

AI assistants were used as a supporting development tool. In the interest of
transparency, this section documents where AI was involved and which parts of
the project were affected.

> **Note:** adjust the entries below to reflect the team's actual usage before
> submitting the project. Remove anything that does not apply.

| Task | Where AI was used | How the result was handled |
|---|---|---|
| Learning concepts | Explaining HTTP/1.1, CGI, `poll`, sockets, and session handling | Used as a starting point for reading the RFCs and reference material |
| Design discussions | Comparing approaches for the event loop, parser states, and config structures | Decisions and trade-offs recorded in `adr/` after team review |
| Debugging | Analyzing compiler errors, `poll` edge cases, and CGI process issues | Fixes were understood, tested, and adapted by the author of the code |
| Tests | Drafting unit test cases and integration test scenarios | Reviewed and run locally and in CI |
| Documentation | Drafting parts of the README, ADRs, and code comments | Reviewed and edited for accuracy by the team |
| Code review | Spotting edge cases and suggesting simplifications | Accepted only after the team verified the behavior |

AI was **not** used to replace the team's understanding of the code: all
generated or suggested code was reviewed, tested, and adapted before being
merged. The architectural decisions and their justifications are recorded in
[adr/](adr/).

## License

This project was created for educational purposes as part of the 42 School
curriculum.
