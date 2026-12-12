## download.py — PATH_INFO

Takes the page name from PATH_INFO and sends that page as a download.
Only `index.html` and `about.html` are allowed.


```bash
curl -i http://127.0.0.1:8080/cgi-bin/download.py/about.html
```
In the headers: `Content-Disposition: attachment; filename="about.html"`.

In the browser:  
  **http://127.0.0.1:8080/cgi-bin/download.py/about.html** -  The browser offers to save the file.  
  **http://127.0.0.1:8080/about.html** - and click `Download this page`  

---