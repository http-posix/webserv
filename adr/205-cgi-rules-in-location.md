# ADR 205: CGI rules only inside a location

**Date:**  
**Recorded:** 2026-12-16  
**Deciders:** Tetiana, Zach

---

## Context

The config has to say which requests are handled by CGI.  

## Decision

We decided to allow CGI rules only inside a separate location block, and never to allow uploads in such a location. CGI rules are not allowed in the server block, and other locations do not inherit them.

There is no separate flag. If a location has a cgi rule, CGI works there. If not, it does not.

## Alternatives

- CGI rules for the whole server. Rejected: every location would run scripts, /uploads too. A client could upload a .py file and then run it.
- A separate flag. Rejected: the cgi rule already says that CGI is on. In Apache the flag makes sense: a .htaccess file can set rules for each folder, and not only the admin can change it. So the admin uses the flag to decide if CGI is allowed at all. We have one config file, and the server reads it once at start.


## Consequences

\+ CGI works only where it is written in the config  
\+ Simpler config parser: no flag and no inheritance  
\- If several locations need CGI, the rule has to be repeated in each of them  
\- If two server blocks use the same root, and only one of them is allowed to run CGI, the other one gives the scripts as plain files, so a client can read their code. To prevent it, the server block without CGI needs an empty location for the folder with scripts: no methods are allowed there, so the server answers 405 Method Not Allowed
