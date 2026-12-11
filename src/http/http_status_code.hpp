#pragma once

enum HttpStatusCode
{
	OK = 200,
	Created = 201,
	NoContent = 204,
	MovedPermanently = 301,
	Found = 302,
	TemporaryRedirect = 307,
	PermanentRedirect = 308,
	BadRequest = 400,
	Forbidden = 403,
	FileNotFound = 404,
	MethodNotAllowed = 405,
	NoContentLength = 411,
	PayloadTooLarge = 413,
	UnsupportedMediaType = 415,
	RequestHeaderFieldsTooLarge = 431,
	InternalServerError = 500,
	BadGateway = 502,
	GatewayTimeout = 504,
	VersionNotSupported = 505
};
