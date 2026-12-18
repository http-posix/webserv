# ADR 014: CGI interpreter comes from the config, not from shebang

**Date:**  
**Recorded:** 2026-12-16  
**Deciders:** Tetiana

---

## Context

I compared two ways to run a CGI script:

- with shebang: the server runs the script itself, and the system finds the interpreter in its first line
- with the interpreter from the config: the server runs the interpreter and gives it the script as an argument

## Decision

I decided to use the interpreter from the config. It is set for each file extension, for example: cgi .py /usr/bin/python3;

With shebang the server needs nothing from the config to run a script, so the config does not show which scripts are run and how. I chose the more readable version: I control which scripts I run directly from the config file, not from the first line of each script.

This solution is less safe, because scripts run without chmod +x. But at the scale of this project it looks like the optimal trade-off.

## Alternatives

- Shebang. Rejected: every script needs its own first line and chmod +x, and the config does not show which scripts are run.

## Consequences

\+ The config shows which scripts the server runs and with which interpreter  
\+ A new language is one new line in the config  
\- Safety depends on the config: if someone allows uploads in the folder with scripts, a client can run its own script
