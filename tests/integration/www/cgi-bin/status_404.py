# CGI sets its own status: server must answer 404 with this body.
print("Content-Type: text/html")
print("Status: 404 Not Found")
print()
print("<h1>itest-cgi-404</h1>")
