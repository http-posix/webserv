*This project has been created as part of the 42 curriculum by tchernia, zivanov.*

# webserv

**A from-scratch HTTP/1.1 web server written in C++17.**

## Contents

- [Description](#description)
  - [Main features](#main-features)
- [Instructions](#instructions)
  - [Requirements](#requirements)
  - [Compilation](#compilation)
  - [Execution](#execution)
  - [Tests](#tests)
- [Protection](#protection)
- [Team and ownership](#team-and-ownership)
- [Documentation](#documentation)
- [Resources](#resources)
  - [How we used AI](#how-we-used-ai)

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

- `GET`, `POST` (file upload) and `DELETE`, allowed per location
- Autoindex, redirects, custom error pages
- Keep-alive: sequential requests over one connection
- `Content-Length` and chunked request bodies
- CGI with any interpreter installed on the machine, set in the config by file extension. Running scripts by shebang is not supported
- Cookies and sessions

## Instructions

### Requirements

- A POSIX system (Linux or macOS)
- A C++17 compiler (`c++`, `g++`, or `clang++`)
- GNU Make
- Python 3 (for the CGI scripts and the integration test runner; standard library only)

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

On macOS only `127.0.0.1` works by default. To use any other local address (like `127.1.0.1`), add it first:

```bash
sudo ifconfig lo0 alias 127.1.0.1 up
```

The address is removed after a restart, so you need to add it again.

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

## Protection

We also thought about how a client or a script could block or overload the server:

| Problem | What the server does | Controlled by |
|---|---|---|
| Client sends headers too slowly (Slowloris) | closes the connection | `kHeaderTimeout` |
| Client stops sending or reading | closes the connection | `kIdleTimeout` |
| Headers are too big | `431` | `kMaxHeaderSize` |
| Body is too big | `413` | `client_max_body_size` in the config |
| CGI script hangs | stops the script, `504` | `kCgiTimeout` |
| CGI script sends too much output | stops the script, `502` | `kMaxCgiOutput` |
| Path with `..` in URL or upload filename | `403` | `HasDotDotSegment()` in the router |

A slow client is not a problem: while data keeps moving, the connection stays open.

You can adjust the limits to your needs: `client_max_body_size` in the config file, the constants in the code. After changing a constant, run `make` and restart the server.

## Team and ownership

| Area | Owner |
|---|---|
| Event loop and connection handling | Tetiana |
| CGI execution | Tetiana |
| Sessions and cookies | Tetiana |
| Logger | Tetiana |
| Build system and conventions | Tetiana |
| HTTP request parsing | Zach |
| Request routing | Zach |
| Response generation and error pages | Zach |
| Config file format and parsing | Zach |

## Documentation

- [config/README.md](config/README.md) - configuration syntax and directives
- [adr/README.md](adr/README.md) - architecture decision records
- [docs/PROJECT_CONVENTIONS.md](docs/PROJECT_CONVENTIONS.md) - coding standards
- [tests/integration/README.md](tests/integration/README.md) - integration tests
- [docs/](docs/) - background notes on HTTP, CGI, sockets, and testing

## Resources

Classic references used while designing and implementing the project:

**HTTP and CGI**

- [RFC 9110: HTTP Semantics](https://www.rfc-editor.org/rfc/rfc9110)
- [RFC 9112: HTTP/1.1](https://www.rfc-editor.org/rfc/rfc9112)
- [RFC 3875: The Common Gateway Interface (CGI) Version 1.1](https://www.rfc-editor.org/rfc/rfc3875)
- [RFC 6265: HTTP State Management Mechanism (Cookies)](https://www.rfc-editor.org/rfc/rfc6265)
- [MDN: HTTP documentation](https://developer.mozilla.org/en-US/docs/Web/HTTP)
- [RFC 6266: Content-Disposition in HTTP](https://www.rfc-editor.org/rfc/rfc6266)
- [httpmemes](https://httpmemes.com/)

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

**Parsing**
- [Finite State Machine](https://en.wikipedia.org/wiki/Finite-state_machine)
- [Tokenizer](https://nan.fyi/tokenizer)

### How we used AI

We used AI as an assistant to speed up our work. We made the decisions and reviewed the results.

- advanced search for information
- writing unit tests and integration tests, based on what we wanted to check
- drafting documentation and pull request descriptions
- writing scripts for the CGI module
- creating the demo website
