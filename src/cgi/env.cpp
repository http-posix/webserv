#include "cgi/env.hpp"
#include "utils/logger/logger.hpp"
#include <string>

/* ========================================================================== */
/*                             Anonymous Namespace                            */
/* ========================================================================== */

namespace {
	// only Get and Post could reach this. Delete - ?
	std::string	FindRequestedMethod(HttpMethod method){
		if (method == HttpMethod::Get)
			return "GET";
		return "POST";
	}

	// RFC 3875 4.1.18: SHOULD NOT pass credentials to the script
	// "proxy" -> HTTP_PROXY is read as proxy config by many libs (httpoxy)
	bool	IsSafeHeader(const std::string& name){
		if (name == "authorization"
			|| name == "proxy-authorization"
			|| name == "proxy")
			return false;
		return true;
	}

	std::string HeaderToEnvName(const std::string& header)
	{
		std::string name = "HTTP_";
		name.reserve(name.size() + header.size());
		for (char c : header)
		{
			if (c == '-')
				name += '_';
			else if (c >= 'a' && c <= 'z')
				name += static_cast<char>(c - 'a' + 'A');
			else
				name += c;
		}
		return name;
	}
}

/* ========================================================================== */
/*                          Constructors & Destructors                        */
/* ========================================================================== */
CgiEnv::CgiEnv(const ConnInfo& info,
		const HttpRequest& req,
		const CgiRequest& cgi_info,
		const SessionInfo& session_info)
{
	AddToEnv("GATEWAY_INTERFACE", kGatewayInterface);

	AddToEnv("QUERY_STRING", req.query_);
	AddToEnv("REMOTE_ADDR", info.addr);
	AddToEnv("REQUEST_METHOD", FindRequestedMethod(req.method_));
	AddToEnv("SCRIPT_NAME", cgi_info.script_name);
	AddToEnv("SERVER_NAME", info.srv_name);
	AddToEnv("SERVER_PORT", info.srv_port);
	AddToEnv("SERVER_PROTOCOL", req.version_);
	AddToEnv("SERVER_SOFTWARE", kServerSoftware);

	AddToEnv("REMOTE_HOST", info.addr);

	if (!req.body_.empty())
		AddToEnv("CONTENT_LENGTH", std::to_string(req.body_.size()));

	AddHttpHeaders(req.headers_);

	AddToEnv("SESSION_ID", session_info.id);
	AddToEnv("SESSION_REQUEST_COUNT", std::to_string(session_info.request_count));
	AddToEnv("SESSION_CREATED", session_info.created);

	// waiting while it will be added into src/http/request.hpp
	// if (!cgi_info.path_info.empty())
	// 	AddToEnv("PATH_INFO", cgi_info.path_info);
	BuildEnvp();
}

/* ========================================================================== */
/*                               Public Methods                               */
/* ========================================================================== */

void	CgiEnv::AddToEnv(const std::string& key, const std::string& value){
	env.push_back(key + '=' + value);
}

void	CgiEnv::AddHttpHeaders(const std::map<std::string, std::string>& headers){
	for (const auto& [name, value] : headers){
		if (name == "content-type")
			AddToEnv("CONTENT_TYPE", value);
		else if( name == "content-length" || name == "transfer-encoding")
			continue;
		else if (IsSafeHeader(name))
			AddToEnv(HeaderToEnvName(name), value);
	}
}

void	CgiEnv::BuildEnvp(){
	envp.reserve(env.size() + 1);
	for (std::string& s : env)
		envp.push_back(s.data());
	envp.push_back(nullptr);
}

char** CgiEnv::Envp(){
	return envp.data();
}
