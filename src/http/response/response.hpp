#pragma once
#include <string>
#include <map>
#include <vector>

#include "config/structures.hpp"
#include "http/request.hpp"
#include "config/parser/parser.hpp"
#include "utils/logger/logger.hpp"

// Simple response abstraction. Grows to support error pages,
// redirections, autoindex, CGI etc.
class HttpResponse
{
	private :
		const ServerConfig* srv_cfg_;
		LogContext			log_ctx_;	// context of the Connection, for logs

		int			status_code_ = -1;
		std::string status_text_;
		std::map<std::string, std::string>	headers_;
		std::string	body_;

		std::vector<std::string>	cookies_;

		std::string ReadFile(std::string filename);
		void UploadFile(std::string filename, std::string body);
		std::string FindFilename(const RoutedRequest& req);
		std::string DetermineContentType(const std::string& path);
		void SetStatus(int status_code);

		void HardcodeErrorPage();
		void HandleErrorPage(int status_code);

		void HandleAutoIndex(std::string file_path, const std::string& request_path);
		void HandleRedirection(std::string redirection);

		void HandleGet(const RoutedRequest& req);
		void HandlePost(const RoutedRequest& req);
		void HandleDelete(const RoutedRequest& req);
		bool AddCgiHeader(const std::string& line);

	public :
		class HttpResponseException : public std::exception {
			private :
				int error_code_;
			public :
				HttpResponseException(int code) throw() : error_code_(code) {};
				int GetErrorCode() { return (error_code_); };
		};
		
		void BuildResponse(const RoutedRequest& req);
		void BuildErrorResponse(int status_code);
		HttpResponse(const ServerConfig* cfg, const LogContext& log_ctx) : srv_cfg_(cfg), log_ctx_(log_ctx){};
		// Serializes the response into a raw HTTP/1.1 wire format string
		std::string	Serialize(bool keep_alive) const;
		bool BuildCgiResponse(const std::string& cgi_output);
		void AddCookie(const std::string& value);
};
