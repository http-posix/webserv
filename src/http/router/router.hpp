#pragma once

#include "config/structures.hpp"
#include "http/request.hpp"
#include "utils/logger/logger.hpp"

#include <optional>
#include <string>

// Router follows the request to proper response handling. 
// It looks at the following:
// 	- Location handling/routing
// 	- Determine header content type
// 	- Root handling
// 	- Index handling
//
// It does not build a body!

class HttpRouter
{
	private :
		LogContext	log_ctx_;	// context of the Connection, for logs

		// References for easy access in Helper functions
		const HttpRequest& req_;
		const ServerConfig* srv_cfg_;
		const LocationConfig* loc_;


		// Private Variables that the Router will change.
		// Key Variables the Router creates.
		std::string rerouted_filepath_;
		bool autoindex_ = false;
		bool cgi_ = false;
		int http_status_code_;
		std::string redirection_;

		bool upload_enable_ = false;
		std::string upload_location_;

		CgiRequest cgi_req_;
		RoutedRequest rout_req_;
		
		// The two main handling of the router.
		void HandleLocation();
		void HandleNoLocation();

		// Routed Request is for non-cgi request
		void BuildRoutedRequest();

		// Location specific helper functions
		const LocationConfig* FindLocation(const std::string& req_path,
				const std::vector<LocationConfig>& locations);
		void HandleLocationRedirection();
		void HandleLocationMethod();
		void HandleLocationRoot();
		void HandleLocationIndex();
		void HandleLocationCgi();
		void HandleLocationUploadEnable();
		void HandleLocationCgiPath();

		void SplitPathInfo(size_t tail_start);

		// ReRouting FilePath with respect to configuration.
		void ReplaceLocRoot();
		void PrefixServerRoot();
		void AppendIndex(const ConfigStruct* cfg);

		bool IsDir(std::string path);
		bool IsCgi(std::string path);
	public :
		HttpRouter(const HttpRequest& req, const ServerConfig* cfg, const LogContext& log_ctx);

		std::optional<CgiRequest> TryGetCgiRequest() const;
		const RoutedRequest& GetRoutedRequest() const;

		// DotDotSegment also used in Response generation, hence needs to be public
		bool static HasDotDotSegment(const std::string& path); 
		class HttpStatusException : public std::exception {
			private :
				int error_code_;
			public :
				HttpStatusException(int code) throw() : error_code_(code) {};
				int GetErrorCode() { return (error_code_); };
		};

};
