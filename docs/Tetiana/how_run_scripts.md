| Script | Shows |
|---|---|
| [download.py](#wwwcgi-bindownloadpy) | PATH_INFO, file download |
| [path_info.py](#wwwcgi-binpath_infopy) | PATH_INFO, SCRIPT_NAME, QUERY_STRING |

---

### www/cgi-bin/download.py
>Sends a page as a download. PATH_INFO picks the page: index.html or about.html.
>```bash
>curl -i http://127.0.0.1:8080/cgi-bin/download.py/about.html
># header: Content-Disposition: attachment; filename="about.html"
>```
>Browser: open the URL above, or click "Download this page" on /about.html.

### www/cgi-bin/path_info.py
>Prints SCRIPT_NAME, PATH_INFO and QUERY_STRING from the server.
>```bash
>curl "http://127.0.0.1:8080/cgi-bin/path_info.py/extra/path?name=value"
># PATH_INFO = /extra/path
># SCRIPT_NAME = /cgi-bin/path_info.py
># QUERY_STRING = name=value
>```

