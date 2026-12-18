#include "http/router/router.hpp"
#include "http/http_status_code.hpp"
#include "utils/logger/logger.hpp"

#include <optional>
#include <filesystem>
#include <cassert>

namespace {
	std::string	GetExtention(const std::string& segment){
		size_t	dot = segment.rfind('.');

		if (dot == std::string::npos)
			return "";
		return segment.substr(dot);
	}
}

bool HttpRouter::HasDotDotSegment(const std::string& path)
{
	size_t start = 0;

	while (start <= path.size())
	{
		size_t end = path.find('/', start);
		if (end == std::string::npos)
			end = path.size();
		if (end - start == 2 && path.compare(start, 2, "..") == 0)
			return (true);
		start = end + 1;
	}
	return (false);
}

void HttpRouter::AppendIndex(const ConfigStruct* cfg)
{
	if (IsDir(rerouted_filepath_) == true)
	{
		if (!(rerouted_filepath_[rerouted_filepath_.size() - 1] == '/'))
			rerouted_filepath_ += "/";
		if (cfg != NULL)
		{
			if (!cfg->index.empty())
				rerouted_filepath_ += cfg->index;
			else
				LOG_DEBUG("Requested file is directory, but no index element is found in config.", log_ctx_);
		}
	}
}

void HttpRouter::PrefixServerRoot()
{
	if (srv_cfg_->root.empty())
	{
		LOG_DEBUG("Server config does not have Index element.", log_ctx_);
		return ;
	}
	rerouted_filepath_ = srv_cfg_->root + req_.path_;
};

void HttpRouter::ReplaceLocRoot()
{
	size_t pos = req_.path_.find(loc_->uri_path);
	rerouted_filepath_ = req_.path_;
	
	if (pos == std::string::npos)
	{
		LOG_DEBUG("No location found in request!", log_ctx_);
		return ;
	}
	rerouted_filepath_.replace(pos, loc_->uri_path.size(), loc_->root);
};

const LocationConfig* HttpRouter::FindLocation(const std::string& req_path,
		const std::vector<LocationConfig>& locations)
{
	const LocationConfig* result = nullptr;
	size_t longest_match = 0;

	for (size_t i = 0; i < locations.size(); i++)
	{
		std::string loc_path = locations[i].uri_path;
		size_t loc_len = loc_path.size();

		// Check if we find the location EXACTLY
		// at the start of the requested path.
		if (req_path.compare(0, loc_len, loc_path) == 0)
		{
			// If exact match we are dealing with
			// a directory request, still it is a valid request.
			bool exact_match = (req_path == loc_path);

			// A request `/data/images/picture1.jpq` with location `/data`
			// will correctly return `/data` as location since
			// it found a `/` after `/data` in the request path.
			bool req_has_slash = (req_path.size() > loc_len && req_path[loc_len] == '/');

			// If the request was `/data/images` and location is `/data/` it is
			// not an exact match but still a match, nor will we find a `/` at
			// req_path[loc_len] since it will one char too far.
			bool loc_ends_in_slash = (loc_len > 0 && loc_path[loc_len - 1] == '/');
			
			if (exact_match || loc_ends_in_slash || req_has_slash)
			{
				if (loc_len > longest_match || result == NULL)
				{
					longest_match = loc_len;
					result = &locations[i];
				}
			}
		}
	}
	return (result);
};

void HttpRouter::HandleLocationRedirection()
{
	// If statement true, no redirection has been initialized.
	if (loc_->redirection.first == 0)
		return;
	switch (loc_->redirection.first)
	{
		case (MovedPermanently) : break ;
		case (Found) : break ;
		case (TemporaryRedirect) : break ;
		case (PermanentRedirect) : break ;
		default :
		{
			LOG_WARN("Redirection setting for location: " + loc_->uri_path + 
					" has unrecognized return value: " + 
					std::to_string(loc_->redirection.first) + ". Ignoring redirection.", log_ctx_);
			return ;
		}
	}
	redirection_ = loc_->redirection.second;
	throw (HttpStatusException(loc_->redirection.first));
};

// Iterate through an array of allowed methods.
// If no match is found between the requested 
// method and the methods allowed in the location
// an error is thrown (MethodNotAllowed)
void HttpRouter::HandleLocationMethod()
{
	std::string req_method_str;

	if (loc_->allowed_methods.empty())
		throw (HttpStatusException(MethodNotAllowed));
	switch (req_.method_)
	{
		case (Get) : req_method_str = "GET"; break;
		case (Post) : req_method_str = "POST"; break;
		case (Delete) : req_method_str = "DELETE"; break;
		default : req_method_str = "none";
	}

	for (size_t i = 0; i < loc_->allowed_methods.size(); i++)
	{
		if (req_method_str == loc_->allowed_methods[i])
			return ;
	}
	throw (HttpStatusException(MethodNotAllowed));
};

void HttpRouter::HandleLocationRoot()
{
	if (loc_->root.empty())
		PrefixServerRoot();
	else 
		ReplaceLocRoot();
};

bool HttpRouter::IsDir(std::string path)
{
	std::filesystem::path p = path;
	
	if (!std::filesystem::exists(p))
	{
		LOG_WARN("File not Found in IsDir " + path);
		throw (HttpStatusException(FileNotFound));
	}
	if (std::filesystem::is_directory(p))
		return (true);
	return (false);
}

bool HttpRouter::IsCgi(std::string path)
{
	if (loc_->cgi_extension.empty())
		return (false);
	// Think of ../../file.py
	// we only want the last part :)
	size_t slash = path.find_last_of('/');
	size_t dot = path.rfind('.');
	if (dot == std::string::npos || (slash != std::string::npos && slash > dot))
		return (false);
	std::string extension = path.substr(dot);
	auto it = loc_->cgi_extension.find(extension);
	if (it == loc_->cgi_extension.end())
		return (false);

	cgi_req_.interpreter = it->second;
	return (true);
}

void HttpRouter::HandleLocationIndex()
{
	if (IsDir(rerouted_filepath_) != true)
		return ;
	if (loc_->index.empty())
	{
		if (loc_->autoindex == true)
			autoindex_ = true;
		else
		{
			LOG_DEBUG("Attempting to open directory without autoindex enabled", log_ctx_);
			throw (HttpStatusException(Forbidden));
		}
	}
	else
		AppendIndex(loc_);
};

void HttpRouter::HandleLocationCgi()
{
	if (!IsCgi(rerouted_filepath_))
		return ;
	std::filesystem::path path = rerouted_filepath_;
	LOG_DEBUG("Trying to check: " + rerouted_filepath_, log_ctx_);
	if (!std::filesystem::exists(path))
	{
		LOG_DEBUG("CGI file does not exist", log_ctx_);
		throw(HttpStatusException(FileNotFound));
	}
	if (std::filesystem::is_directory(path))
	{
		LOG_DEBUG("CGI File is really a directory", log_ctx_);
		throw(HttpStatusException(Forbidden));
	}
	cgi_ = true;
	cgi_req_.script_filename = rerouted_filepath_;
	cgi_req_.script_name = req_.path_.substr(0, req_.path_.size() - cgi_req_.path_info.size());
}

void HttpRouter::HandleLocationUploadEnable()
{
	upload_enable_ = loc_->upload_enable;
	upload_location_ = loc_->upload_location;
}

void HttpRouter::HandleLocation()
{
	HandleLocationRedirection();
	HandleLocationMethod();
	HandleLocationRoot();
	HandleLocationCgiPath();
	if (req_.method_ == Get)
		HandleLocationIndex();
	if (req_.method_ == Post)
		HandleLocationUploadEnable();
	HandleLocationCgi();
};

void HttpRouter::HandleNoLocation()
{
	PrefixServerRoot();
	// All methods except for GET need to be specified (and allowed) for specific location settings.
	if (req_.method_ != Get)
	{
		LOG_DEBUG("Trying to POST/DELETE in folder without location settings", log_ctx_);
		throw(HttpStatusException(Forbidden));
	}
	AppendIndex(srv_cfg_);
}

// Does the cgi request not need to know whether it is get or post?
std::optional<CgiRequest> HttpRouter::TryGetCgiRequest() const
{
	if (cgi_ == false)
		return std::nullopt;
	return (cgi_req_);
};

// Ugly ugly ugly ugly. Why not set everything to the rerouted_req structure immediately
// Why keep everything as private variables first, and then set them to the structure?
void HttpRouter::BuildRoutedRequest()
{
	rout_req_.method = req_.method_;
	rout_req_.uri = rerouted_filepath_;
	rout_req_.request_path = req_.path_;
	rout_req_.version = req_.version_;
	rout_req_.headers = req_.headers_;
	rout_req_.body = req_.body_;
	rout_req_.upload_enable = upload_enable_;
	rout_req_.upload_location = upload_location_;

	rout_req_.http_status_code = http_status_code_;
	rout_req_.autoindex = autoindex_;
	rout_req_.redirection = redirection_;
}

const RoutedRequest& HttpRouter::GetRoutedRequest() const
{
	assert(!cgi_); // call only when TryGetCgiRequest() returned nullopt
	return (rout_req_);
}

HttpRouter::HttpRouter(const HttpRequest& req, const ServerConfig* cfg, const LogContext& log_ctx) :
	log_ctx_(log_ctx), req_(req), srv_cfg_(cfg), loc_(FindLocation(req.path_, cfg->locations)), http_status_code_(-1)
{
	// Check whether the requested file path falls
	// under one of the locations set in the configuration.
	// Otherwise append index and set default root.
	try
	{
		if (HasDotDotSegment(req_.path_))
		{
			LOG_DEBUG("Rejected path traversal attempt: " + req_.path_, log_ctx_);
			throw (HttpStatusException(Forbidden));
		}
		if (loc_ != nullptr)
			HandleLocation();
		else
			HandleNoLocation();
	}
	// If a special status code has already found (Forbidden, File Not Found)
	// we can immediately return to create the response handling.
	catch (HttpStatusException& e)
	{
		http_status_code_ = e.GetErrorCode();
	}
	if (cgi_ == false)
		BuildRoutedRequest();
};

void	HttpRouter::HandleLocationCgiPath(){
	if (loc_->cgi_extension.empty())
		return;

	const std::string&	uri = req_.path_;
	size_t				segment_start = 1; // to skip `/`

	while (segment_start < uri.size()){
		size_t	segment_end = uri.find('/', segment_start);
		if (segment_end == std::string::npos)
			return;

		std::string	segment = uri.substr(segment_start, segment_end - segment_start);
		if (loc_->cgi_extension.count(GetExtention(segment))){
			SplitPathInfo(segment_end);
			return;
		}
		segment_start = segment_end + 1;
	}
}

void	HttpRouter::SplitPathInfo(size_t tail_start){
	cgi_req_.path_info = req_.path_.substr(tail_start);

	size_t	script_end = rerouted_filepath_.size() - cgi_req_.path_info.size();
	rerouted_filepath_.erase(script_end); // from position script_end
}
