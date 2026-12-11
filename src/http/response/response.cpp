#include <fstream>
#include <atomic>
#include <sstream>
#include <unordered_map>
#include <sys/stat.h>
#include <filesystem>
#include <cstdlib>

#include "http/router/router.hpp"
#include "http/response/response.hpp"
#include "utils/logger/logger.hpp"
#include "config/structures.hpp"
#include "http/http_status_code.hpp"
#include "http/request.hpp"
#include "http/parser/utils.hpp"

std::string	HttpResponse::ReadFile(std::string filename)
{
	std::ifstream		inputFile(filename.c_str());
	std::stringstream	buffer;
	std::string			result;

	if (!inputFile.is_open())
	{
		if (!std::filesystem::exists(filename))
		{
			LOG_WARN("Couldn't find file: " + filename, log_ctx_);
			throw (HttpResponseException(FileNotFound));
		}
		throw (HttpResponseException(Forbidden));
	}
	buffer << inputFile.rdbuf();
	inputFile.close();
	result = buffer.str();
	if (result.empty())
	{
		return ("");
	}
	return (result);
}

void	HttpResponse::UploadFile(std::string filename, std::string body)
{
	std::ofstream createdFile(filename.c_str(), std::ios::trunc);

	if (!createdFile.is_open())
	{
		LOG_DEBUG("Error in UploadFile for " + filename, log_ctx_);
		throw (HttpResponseException(InternalServerError));
	}
	createdFile.write(body.data(), body.size());
	createdFile.close();
	if (!createdFile)
	{
		LOG_DEBUG("Error while uploading file for" + filename, log_ctx_);
		throw (HttpResponseException(InternalServerError));
	}
}

std::string HttpResponse::DetermineContentType(const std::string& path)
{
	//find the last `.` starting from the right (reverse search).
	//copy that part into comparison
	const size_t dot = path.rfind('.');
	const size_t slash = path.rfind('/');
	// Second check is ../some_dir/./anotherfolder
	if (dot == std::string::npos || (slash != std::string::npos && slash > dot))
		return ("text/plain");
	const std::string extension = path.substr(dot);

	static const std::unordered_map<std::string, std::string> content_types{
		{".mp4", "video/mp4"},
		{".mp3", "audio/mpeg"},
		{".html", "text/html"},
		{".png", "image/png"},
		{".jpg", "image/jpeg"},
		{".gif", "image/gif"},
		{".css", "text/css"}
	};

	const std::unordered_map<std::string, std::string>::const_iterator got = content_types.find(extension);

	if (got == content_types.end())
	{
		std::string filename;
		const size_t temp_pos = path.rfind('/');
		if (temp_pos == std::string::npos)
			filename = path;
		else
			filename = path.substr(temp_pos + 1);
		headers_["Content-Disposition"] = "attachment; filename=\"" + filename + "\"";
		return ("text/plain");
	}

	return (got->second);
}

void HttpResponse::HandleAutoIndex(std::string file_path, const std::string& request_path)
{
	std::string display_path = request_path.empty() ? file_path : request_path;
	std::string base = request_path;
	if (base.empty())
		base = "/";
	if (base.back() != '/')
		base += "/";

	body_ += "<!DOCTYPE HTML><html><body>";
	body_ += "<h3> Directory Listing for: " + display_path + "</h3><ul>";
	if (base != "/")
		body_ += "<li><a href=\"../\">../</a></li>";
	try
	{
		if (!file_path.empty() && file_path.back() != '/')
			file_path += "/";
		for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(file_path))
		{
			std::string name = entry.path().filename().string();
			if (entry.is_directory())
				name += "/";
			body_ += "<li><a href=\"" + base + name + "\">" + name + "</a></li>";
		}
	}
	catch (std::filesystem::filesystem_error& e)
	{
		LOG_WARN(e.what(), log_ctx_);
		throw (HttpResponseException(InternalServerError));
	}
	body_ += "</ul></body></html>\n";
}

std::string	HttpResponse::Serialize(bool keep_alive) const
{
	std::string	result = "HTTP/1.1 " + std::to_string(status_code_)
		+ " " + status_text_ + "\r\n";

	for (const auto& [name, value] : headers_)
		result += name + ": " + value + "\r\n";
	for (const std::string& cookie : cookies_)
		result += "Set-Cookie: " + cookie + "\r\n";
	result += "Content-Length: " + std::to_string(body_.size()) + "\r\n";
	if (keep_alive)
		result += "Connection: keep-alive\r\n";
	else
		result += "Connection: close\r\n";
	result += "\r\n" + body_;
	return (result);
}

void HttpResponse::SetStatus(int status_code)
{
	status_code_ = status_code;
	switch (status_code)
	{
		case (OK) :	status_text_ = "OK"; break ;
		case (Created) : status_text_ = "Created"; break ;
		case (NoContent): status_text_ = "No Content" ; break;
		case (MovedPermanently) : status_text_ = "Moved Permanently"; break ;
		case (Found) : status_text_ = "Found"; break ;
		case (PermanentRedirect): status_text_ = "Permanent Redirect"; break ;
		case (TemporaryRedirect): status_text_ = "Temporary Redirect"; break ;
		case (BadRequest) : status_text_ = "Bad Request"; break ;
		case (Forbidden) : status_text_ = "Forbidden"; break;
		case (FileNotFound) : status_text_ = "Not Found"; break ;
		case (MethodNotAllowed) : status_text_ = "Method Not Allowed"; break ;
		case (PayloadTooLarge) : status_text_ = "Payload Too Large"; break ;
		case (UnsupportedMediaType) : status_text_ = "Unsupported Media Type"; break ;
		case (InternalServerError) : status_text_ = "Internal Server Error"; break ;
		case (BadGateway) : status_text_ = "Bad Gateway"; break ;
		case (GatewayTimeout) : status_text_ = "Gateway Timeout"; break ;
		case (NoContentLength) : status_text_ = "No Content Length"; break ;
		case (VersionNotSupported) : status_text_ = "HTTP Version Not Supported"; break ;
		case (RequestHeaderFieldsTooLarge) : status_text_ = "Request Header Fields Too Large"; break ;

		default :
			{
				LOG_WARN("Error code: \'" + std::to_string(status_code) + "\' has not been implemented (yet)!", log_ctx_);
				status_text_ = "Unknown Error"; break;
			}
	}
}

void HttpResponse::HardcodeErrorPage()
{
	std::string description;
	std::string title = std::to_string(status_code_) + " " + status_text_;

	switch (status_code_)
	{
		case (BadRequest) :
			description = "Your request was invalid. There are numerous explanations.";
			break ;
		case (Forbidden) :
			description = "We understand what you want, but we refuse to process it.";
			break ;
		case (InternalServerError) :
			description = "We messed up. Please contact the admin if this keeps happening.";
			break ;
		case (FileNotFound) :
			description = "The file you tried to access could not be found or openend.";
			break ;
		case (MethodNotAllowed) :
			description = "You tried to either GET/POST/DELETE in a location that does not allow it.";
			break ;
		case (PayloadTooLarge) :
			description = "The request body is larger than the server allows.";
			break ;
		case (UnsupportedMediaType) :
			description = "The requested file has an extension that we do not support. (fe. .java)";
			break ;
		case (NoContentLength) :
			description = "Your request has no content-length, so we don't know when to stop reading!";
			break ;
		case (VersionNotSupported) :
			description = "The HTTP Version you have in your request is not supported.";
			break ;
		case (RequestHeaderFieldsTooLarge) :
			description = "The request headers are larger than the server allows.";
			break ;
		default :
			description = "Something went wrong. But we don't know what.";
			break ;
	}
	body_.clear();
	body_ += "<!DOCTYPE html>\n<html>\n";
	body_ +=  "<title>" + title + "</title>\n";
	body_ += "<body>\n";
	body_ += "<h1>" + title + "</h1>\n";
	body_ += "<p>" + description + "</p>\n";
	body_ += "</body>\n";
	body_ += "</html>\n";
}

void HttpResponse::HandleRedirection(std::string redirection)
{
	headers_["Location"] = redirection;
}

void HttpResponse::HandleErrorPage(int status_code)
{
	SetStatus(status_code);
	headers_["Content-Type"] = "text/html";
	// In case some error occured while building the body, we need to clear it.
	body_.clear();
	
	if (srv_cfg_ == nullptr)
		return ;
	if (srv_cfg_->error_pages.empty())
	{
		HardcodeErrorPage();
		return ;
	}
	// .find() function returns an iterator specific to our unordered_map.
	//  It is easier to use auto instead of
	//  std::unordered_map<int, std::string>::iterator
	auto it = srv_cfg_->error_pages.find(status_code);
	// If we have a custom error page, try to open it.
	if (it != srv_cfg_->error_pages.end())
	{
		try
		{
			body_ = ReadFile(it->second);
		}
		catch (HttpResponseException& e)
		{
			LOG_WARN("Custom Error Page cannot be opened; Falling back on built-in page.", log_ctx_);
			HardcodeErrorPage();
		}
	}
	else
		HardcodeErrorPage();
}

void HttpResponse::HandleGet(const RoutedRequest& req)
{
	if (req.autoindex == true) {
		HandleAutoIndex(req.uri, req.request_path);
		headers_["Content-Type"] = "text/html";
	}
	else {
		body_ = ReadFile(req.uri);
		headers_["Content-Type"] = DetermineContentType(req.uri);
	}
	LOG_DEBUG("GET Request for file: " + req.uri, log_ctx_);
}

std::string CreateNewFilename(std::string dir)
{
	size_t identifier = 1;
	std::string result = dir + "upload-";

	result.append(std::to_string(identifier));
	while (std::filesystem::exists(result) && identifier < 999)
	{
		identifier++;
		result = dir + "upload-" + std::to_string(identifier);
	}
	if (std::filesystem::exists(result))
	{
		LOG_DEBUG("Identifier likely reached its maximum. i: " + std::to_string(identifier));
		return ("");
	}
	while (std::filesystem::exists(result) && identifier < 999)
	{
		identifier++;
		result = dir + "upload-" + std::to_string(identifier);
	}
	if (std::filesystem::exists(result))
	{
		LOG_DEBUG("Identifier likely reached its maximum. i: " + std::to_string(identifier));
		return ("");
	}
	// while file exists; increment identifier.
	LOG_DEBUG("New Filename created as " + result);
	return (result);
}

std::string ExtractFromContentDisposition(std::string str)
{
	std::string result;
	size_t pos = str.find("filename=");
	if (pos == std::string::npos)
		return "";
	pos += std::string("filename=").size();

	int quote = 0;
	size_t end = pos;
	while (end < str.size())
	{
		char c = str[end];
		if (quote != 0)
		{
			if (c == quote)
				break ;
		}
		else if (c == '"' || c == '\'')
			quote = c;
		else if (c == ';')
			break;
		end++;
	}
	// Plus and Minus to skip the quotation marks
	if (quote != 0)
		result = str.substr(pos + 1, end - pos - 1);
	else 
		result = str.substr(pos, end - pos);
	LOG_DEBUG("Extracted filename from Content Disposition as: " + result);
	return (result);
}

std::string HttpResponse::FindFilename(const RoutedRequest& req)
{
	std::map<std::string, std::string>::const_iterator it;
	std::string content_disposition = "";
	std::string filename;
	for (it = req.headers.begin(); it != req.headers.end(); it++)
	{
		if (it->first == "content-disposition")
			content_disposition = it->second;
	}
	filename = ExtractFromContentDisposition(content_disposition);
	if (filename.empty())
		return (CreateNewFilename(req.upload_location));
	if (filename == ".." || HttpRouter::HasDotDotSegment(filename))
	{
		LOG_WARN("Invalid filename in requested method" + filename, log_ctx_);
		throw (HttpResponseException(Forbidden));
	}
	return ((std::filesystem::path(req.upload_location) / filename).string());
}

/*
1. Check if `upload_enable` flag is actually on.
2. Check if we have an upload location where we can actually upload.

3. Check if the upload location actually exists. 
4. Check if the upload location is an actual directory.

NB: 3 & 4 can be done in the config parser as well!

5. Get the header for `content-type`.
6. Get the header for `conten-disposition`.

7. Sanitize the `content-disposition` header into the filename.
8. Create filepath by upload_location + filename.
        Check if filepath is not empty. Otherwise Internal Server Error.

9. Upload the File to the server. Aka Upload the Payload to Filepath.

10. Set location header for response as Filepath. (request_path + filepath?)

11. Set Status as Created.
*/

void CreateUploadLocation(const std::string& loc)
{
	try 
	{
		std::filesystem::create_directories(loc);
	}
	catch (const std::filesystem::filesystem_error& e)
	{
		LOG_DEBUG(e.what());
	}
}

void HttpResponse::HandlePost(const RoutedRequest& req)
{
	if (req.upload_enable == false)
	{
		LOG_DEBUG("Trying to post in location without upload_enable on", log_ctx_);
		throw (HttpResponseException(Forbidden));
	}
	if (req.upload_location.empty())
	{
		LOG_DEBUG("No Upload location for location with upload_enable on", log_ctx_);
		throw(HttpResponseException(InternalServerError));
	}
	CreateUploadLocation(req.upload_location);
	std::string filename = FindFilename(req);
	if (filename.empty())
	{
		LOG_WARN("Could not create filename for POST method", log_ctx_);
		throw(HttpResponseException(InternalServerError));
	}

	UploadFile(filename, req.body);
	headers_["location"] = filename;
	throw(HttpResponseException(Created));
	// Find the file name in headers.
	// open upload_location + filename
	// put body inside file
	// close file
	// setstatus 201 created. 
	// Create additional information if needed.
}

void HttpResponse::HandleDelete(const RoutedRequest& req)
{
	// Not a big fan of std::error_code since it feels like overkill.
	// However here it is a simple way to check why a file cannot be deleted.
	std::error_code ec;

	if (HttpRouter::HasDotDotSegment(req.uri))
	{
		LOG_DEBUG("Dot segment found in DELETE request URI: " + req.uri, log_ctx_);
		throw (HttpResponseException(Forbidden));
	}
	if (!std::filesystem::exists(req.uri))
	{
		LOG_DEBUG("Trying to delete a file that does not exist: " + req.uri, log_ctx_);
		throw (HttpResponseException(FileNotFound));
	}
	if (std::filesystem::is_directory(req.uri))
	{
		LOG_DEBUG("Trying to delete a directory: " + req.uri, log_ctx_);
		throw (HttpResponseException(Forbidden));
	}
	if (!std::filesystem::remove(req.uri, ec))
	{
		LOG_WARN("Could not delete file: " + req.uri + " (" + ec.message() + ")", log_ctx_);
		throw (HttpResponseException(InternalServerError));
	}
	LOG_DEBUG("DELETE Request for file: " + req.uri, log_ctx_);
	throw (HttpResponseException(NoContent));
}

void HttpResponse::BuildResponse(const RoutedRequest& req)
{
	try {
		if (req.http_status_code != -1)
			throw (HttpResponseException(req.http_status_code));
		switch (req.method)
		{
			case (Get) :
			{
				HandleGet(req);
				break ;
			}
			case (Post) :
			{
				HandlePost(req);
				break ;
			}
			case (Delete) :
			{
				HandleDelete(req);
				break ;
			}
			default :
				throw (HttpResponseException(BadRequest));
		}
		SetStatus(OK);
	}
	catch (HttpResponseException& e)
	{
		int status_code = e.GetErrorCode();
		status_code_ = status_code;
		if (status_code < 400 && status_code > 299)
			HandleRedirection(req.redirection);
		if (status_code > 399)
			HandleErrorPage(e.GetErrorCode());
		else
			SetStatus(status_code);
	}
	LOG_DEBUG("BuildResponse resulted in Code: " + std::to_string(status_code_), log_ctx_);
}

void HttpResponse::BuildErrorResponse(int status_code)
{
	HandleErrorPage(status_code);
}

// handle CGI output
namespace {
	// Header block ends with an empty line: "\r\n\r\n" or "\n\n"
	bool	HasHeaderEnd(const std::string& output){
		return output.find("\r\n\r\n") != std::string::npos
			|| output.find("\n\n") != std::string::npos;
	}

	// Returns the line that starts at pos (without "\n" or "\r\n")
	// and moves pos to the start of the next line.
	std::string	NextLine(const std::string& text, size_t& pos){
		size_t		line_end = text.find('\n', pos);
		std::string	line;

		// if no more lines
		if (line_end == std::string::npos){
			pos = text.size();
			return "";
		}
		line = text.substr(pos, line_end - pos);
		pos = line_end + 1;
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		return line;
	}
}

// "Name: value" -> headers_, "Status: 404 Not Found" -> status code.
// Returns false if Status is not a valid code.
bool	HttpResponse::AddCgiHeader(const std::string& line){
	size_t	colon = line.find(':');

	if (colon == std::string::npos)
		return true;	// not a header, skip it

	std::string	name = http::TrimOWS(line.substr(0, colon));
	std::string	value = http::TrimOWS(line.substr(colon + 1));

	std::string	lower_name = http::ToLower(name);
	if (lower_name == "set-cookie"){
		cookies_.push_back(value);
		return true;
	}
	if (lower_name == "content-length" || lower_name == "connection")
		return true;// Serialize() adds its own
	if (lower_name != "status"){
		headers_[name] = value;
		return true;
	}

	// atoi stops at the space: "404 Not Found" -> 404
	int	code = std::atoi(value.c_str());
	if (code < 100 || code > 599)
		return false;
	SetStatus(code);
	return true;
}

// CGI output = headers + empty line + body (RFC 3875, section 6).
// Returns false if output is broken -> Connection sends 502.
bool	HttpResponse::BuildCgiResponse(const std::string& cgi_output){
	size_t		pos = 0; // start of the current line
	std::string	line;

	if (!HasHeaderEnd(cgi_output))
		return false;

	SetStatus(OK); // default if script has no Status (RFC 3875, 6.2.1)
	line = NextLine(cgi_output, pos);
	// empty line -> end of headers
	while (!line.empty()){
		if (!AddCgiHeader(line)){
			headers_.clear();
			return false;
		}
		line = NextLine(cgi_output, pos);
	}
	body_ = cgi_output.substr(pos);
	return true;
}

void	HttpResponse::AddCookie(const std::string& value){
	cookies_.push_back(value);
}
