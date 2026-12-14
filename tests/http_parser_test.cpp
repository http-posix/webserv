#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "../src/http/parser/parser.hpp"

TEST_CASE("Incomplete request requiring more data") {
	HttpParser	p;

	CHECK(p.Feed("GET") == NeedMoreData);
}

TEST_CASE("InvalidMethod") {
	HttpParser p;

	p.Feed("GETT / HTTP/1.1\r\n");
	CHECK(p.GetExternalState() == InvalidRequest);
}

TEST_CASE("Empty Method") {
	HttpParser p;

	p.Feed(" / HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("\r\n");

	CHECK(p.GetExternalState() == InvalidRequest);
}

TEST_CASE("Content-length with trailing zero's") {
	HttpParser p;

	std::string body = "Hello, World!";
	
	p.Feed("POST / HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("Content-Length: 00013\r\n");
	p.Feed("\r\n");
	p.Feed(body.c_str());

	CHECK(p.GetBodyExpectedLength() == 13);
	CHECK(p.GetBody() == "Hello, World!");
	CHECK(p.GetExternalState() == Complete);
}

TEST_CASE("Zero-length body with extra trailing data") {
	// Content-Length is 0 but there's data after headers
	HttpParser p;

	p.Feed("POST / HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("Content-Length: 0\r\n");
	p.Feed("\r\n");
	p.Feed("UNEXPECTED_DATA");

	// Should succeed with zero-length body and ignore trailing data
	CHECK(p.GetBodyExpectedLength() == 0);
	CHECK(p.GetBody() == "");
	CHECK(p.GetExternalState() == Complete);
}

TEST_CASE("Incomplete body (partial data)") {
	// If body is incomplete, should stay in NeedMoreData
	HttpParser p;

	p.Feed("POST / HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("Content-Length: 13\r\n");
	p.Feed("\r\n");
	p.Feed("Hello");  // Only 5 bytes of 13

	CHECK(p.GetExternalState() == NeedMoreData);

	p.Feed(", World!"); // Final 8 bytes
	CHECK(p.GetExternalState() == Complete);
}

TEST_CASE("Multiple colons in header value") {
	// Edge case: URL-like header value with colons
	HttpParser p;

	p.Feed("GET / HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("X-URL: http://example.com:8080\r\n");
	p.Feed("\r\n");

	auto headers = p.GetHeaders();
	CHECK(headers.find("x-url") != headers.end());
	CHECK(headers["x-url"] == "http://example.com:8080");
	CHECK(p.GetExternalState() == Complete);
}

TEST_CASE("Valid Simple GET Request") {
	HttpParser p;

	p.Feed("GET / HTTP/1.1\r\n");
	p.Feed("Connection: Close\r\n");
	p.Feed("Host: google.com\r\n");
	p.Feed("Accept: */*\r\n");
	p.Feed("User-agent: iamroot.tech\r\n");
	p.Feed("\r\n");

	CHECK(p.GetMethod() == Get);
	CHECK(p.GetExternalState() == Complete);
	CHECK(p.GetBodyExpectedLength() == 0);
	CHECK(p.GetVersion() == "HTTP/1.1");
}

TEST_CASE("Valid Simple POST Request")
{
	HttpParser p;

	p.Feed("POST /somefilegoeshere HTTP/1.1");
	p.Feed("\r\n");
	p.Feed("Host: httpbin.org");
	p.Feed("\r\n");
	p.Feed("Content-Type: application/json");
	p.Feed("\r\n");
	p.Feed("Content-Length: 35");
	p.Feed("\r\n");
	p.Feed("\r\n");
	p.Feed("{\"request\":\"give me some response\"}");
	p.Feed("\r\n\r\n");

	CHECK(p.GetExternalState() == Complete);
	
	CHECK(p.GetMethod() == Post);
	CHECK(p.GetPath() == "/somefilegoeshere");
	CHECK(p.GetVersion() == "HTTP/1.1");
	CHECK(p.GetBodyExpectedLength() == 35);
	CHECK(p.GetBody() == "{\"request\":\"give me some response\"}");
}
TEST_CASE("Valid DELETE Request") {
	HttpParser p;

	p.Feed("DELETE /resource/123 HTTP/1.0\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("Connection: Close\r\n");
	p.Feed("\r\n");

	CHECK(p.GetMethod() == Delete);
	CHECK(p.GetPath() == "/resource/123");
	CHECK(p.GetVersion() == "HTTP/1.0");
	CHECK(p.GetExternalState() == Complete);
	CHECK(p.GetBodyExpectedLength() == 0);
}

TEST_CASE("Header with tab as OWS") {
	HttpParser p;

	p.Feed("GET / HTTP/1.1\r\n");
	p.Feed("Host:\texample.com\r\n");  // Tab instead of space
	p.Feed("\r\n");

	auto headers = p.GetHeaders();
	CHECK(headers.find("host") != headers.end());
	CHECK(headers["host"] == "example.com");
	CHECK(p.GetExternalState() == Complete);
}

TEST_CASE("Invalid request of Both Transfer-Encoding and Content-Length present") {
	// According to RFC, you cannot have both Transfer-Encoding and Content-Length
	HttpParser p;

	p.Feed("POST / HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("Transfer-Encoding: chunked\r\n");
	p.Feed("Content-Length: 5\r\n");
	p.Feed("\r\n");

	CHECK(p.GetExternalState() == InvalidRequest);
}

TEST_CASE("Very large Content-Length value (near size_t max)") {
	// Edge case with overflow protection
	HttpParser p;

	p.Feed("POST / HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("Content-Length: 99999999999999999999\r\n");
	p.Feed("\r\n");

	// ParseDecimalSize should handle overflow
	CHECK(p.GetExternalState() == InvalidRequest);
}

TEST_CASE("GET request with root path and extra whitespace") {
	HttpParser p;

	p.Feed("GET /    HTTP/1.1\r\n");
	p.Feed("Host: localhost:8080\r\n");
	p.Feed("\r\n");

	CHECK(p.GetPath() == "/");
	CHECK(p.GetMethod() == Get);
	CHECK(p.GetExternalState() == Complete);
}

TEST_CASE("Path with only whitespace should be rejected") {
	HttpParser p;

	p.Feed("GET  HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("\r\n");

	// TODO
	// This should either fail or handle it gracefully
	// Current behavior: path_ = "" (single space)
	CHECK(p.GetPath() == "");  // Should be empty, not a space
}

TEST_CASE("Multiple headers with same name (combined with comma)") {
	HttpParser p;

	p.Feed("GET / HTTP/1.1\r\n");
	p.Feed("Accept: text/html\r\n");
	p.Feed("Accept: application/json\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("\r\n");

	auto headers = p.GetHeaders();
	CHECK(headers.find("accept") != headers.end());
	CHECK(headers["accept"] == "text/html,application/json");
	CHECK(p.GetExternalState() == Complete);
}

TEST_CASE("POST request with large Content-Length") {
	HttpParser p;

	std::string large_body(1000, 'a');
	
	p.Feed("POST /upload HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("Content-Length: 1000\r\n");
	p.Feed("\r\n");
	p.Feed(large_body.c_str());

	CHECK(p.GetMethod() == Post);
	CHECK(p.GetBodyExpectedLength() == 1000);
	CHECK(p.GetBody() == large_body);
	CHECK(p.GetExternalState() == Complete);
}
TEST_CASE("Invalid header with leading whitespace") {
	HttpParser p;

	p.Feed("GET / HTTP/1.1\r\n");
	p.Feed(" Host: example.com\r\n");
	p.Feed("\r\n");
	
	// Leading whitespace in header should cause InvalidRequest
	CHECK(p.GetExternalState() == InvalidRequest);
}

TEST_CASE("Invalid Content-Length (non-numeric value)") {
	HttpParser p;

	p.Feed("POST / HTTP/1.1\r\n");
	p.Feed("Content-Length: abc\r\n");
	p.Feed("\r\n");

	CHECK(p.GetExternalState() == InvalidRequest);
}

TEST_CASE("Content-Length at client max body size") {
	HttpParser p(5);

	p.Feed("POST /upload HTTP/1.1\r\n");
	p.Feed("Content-Length: 5\r\n");
	p.Feed("\r\n");
	p.Feed("Hello");

	CHECK(p.GetExternalState() == Complete);
	CHECK(p.GetBody() == "Hello");
}

TEST_CASE("Content-Length above client max body size") {
	HttpParser p(4);

	p.Feed("POST /upload HTTP/1.1\r\n");
	p.Feed("Content-Length: 5\r\n");
	p.Feed("\r\n");

	CHECK(p.GetExternalState() == ContentLengthTooLarge);
	CHECK(p.GetBody().empty());

	p.Feed("Hello");
	CHECK(p.GetExternalState() == ContentLengthTooLarge);
}

TEST_CASE("GET request with query string") {
	HttpParser p;

	p.Feed("GET /script.py?name=value HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("\r\n");

	CHECK(p.GetExternalState() == Complete);
	CHECK(p.GetMethod() == Get);
	CHECK(p.GetPath() == "/script.py");
	CHECK(p.GetQuery() == "name=value");
}

TEST_CASE("Request without query string has an empty query") {
	HttpParser p;

	p.Feed("GET /index.html HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("\r\n");

	CHECK(p.GetExternalState() == Complete);
	CHECK(p.GetPath() == "/index.html");
	CHECK(p.GetQuery() == "");
}

TEST_CASE("POST request with query string and body") {
	HttpParser p;

	p.Feed("POST /upload?token=abc&kind=image HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("Content-Length: 5\r\n");
	p.Feed("\r\n");
	p.Feed("hello");

	CHECK(p.GetExternalState() == Complete);
	CHECK(p.GetMethod() == Post);
	CHECK(p.GetPath() == "/upload");
	CHECK(p.GetQuery() == "token=abc&kind=image");
	CHECK(p.GetBody() == "hello");
}

TEST_CASE("Empty query string after question mark") {
	HttpParser p;

	p.Feed("GET /script.py? HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("\r\n");

	CHECK(p.GetExternalState() == Complete);
	CHECK(p.GetPath() == "/script.py");
	CHECK(p.GetQuery() == "");
}

TEST_CASE("Only the first question mark separates path and query") {
	HttpParser p;

	p.Feed("GET /script.py?a=1?b=2 HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("\r\n");

	CHECK(p.GetExternalState() == Complete);
	CHECK(p.GetPath() == "/script.py");
	CHECK(p.GetQuery() == "a=1?b=2");
}

TEST_CASE("Query string is kept raw (not percent-decoded)") {
	HttpParser p;

	p.Feed("GET /search?q=hello%20world&x=a+b HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("\r\n");

	CHECK(p.GetExternalState() == Complete);
	CHECK(p.GetPath() == "/search");
	CHECK(p.GetQuery() == "q=hello%20world&x=a+b");
}

TEST_CASE("GetRequest passes the query string along") {
	HttpParser p;

	p.Feed("GET /script.py?name=value HTTP/1.1\r\n");
	p.Feed("Host: example.com\r\n");
	p.Feed("\r\n");

	HttpRequest req = p.GetRequest();
	CHECK(req.path_ == "/script.py");
	CHECK(req.query_ == "name=value");
}

TEST_CASE("Header section above max size") {
	HttpParser p;
	std::string big(9000, 'a');

	p.Feed("GET / HTTP/1.1\r\n");
	p.Feed(("X-Big: " + big).c_str());
	CHECK(p.GetExternalState() == HeaderTooLarge);
}

TEST_CASE("Normal request still parses") {
	HttpParser p;
	p.Feed("GET / HTTP/1.1\r\nHost: x\r\n\r\n");
	CHECK(p.GetExternalState() == Complete);
}
