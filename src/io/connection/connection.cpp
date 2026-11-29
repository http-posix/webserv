#include "io/connection/state.hpp"
#include "io/connection/connection.hpp"
#include "io/instruction.hpp"
#include "utils/logger/logger.hpp"
#include "http/response/response.hpp"
#include "http/router/router.hpp"
#include "http/http_status_code.hpp"
#include "http/http_status_code.hpp"
#include "config/parser/parser.hpp"
#include "utils/posix.hpp"

#include <string>
#include <sys/socket.h>
#include <unistd.h>
#include <array>
#include <cassert>
#include <variant>

/* ========================================================================== */
/*                             Anonymous Namespace                            */
/* ========================================================================== */

namespace {
	// TODO: how this could be replaced this with reasponse http?
	std::string	BuildCgiError(const HttpStatusCode code){
		std::string	body = std::to_string(code) + "\n";

		return "HTTP/1.1 " + std::to_string(code) + " \r\n"
			"Content-Type: text/plain\r\n"
			"Content-Length: " + std::to_string(body.size()) + "\r\n"
			"Connection: close\r\n"
			"\r\n" + body;
	}

	// Later need to check which code returned in the header
	std::string	BuildCgiResponse(const std::string& cgi_output){
		std::string	mock_header = "HTTP/1.1 200 OK\r\n";
		return mock_header + cgi_output;
	}

	bool	HasHeaderEnd(const std::string& output){
		return output.find("\r\n\r\n") != std::string::npos
			|| output.find("\n\n") != std::string::npos;
	}
}

// to catch possible bug is we'll forget to move fd from map
// auto [it, inserted] = clients_.emplace(fd, Connection(std::move(connection)));
// if (!inserted){
// 	// TODO: LOG_ERROR — duplicate fd in clients_
// }

/* ========================================================================== */
/*                          Constructors & Destructors                        */
/* ========================================================================== */

Connection::Connection(size_t conn_id, Socket socket, const ConnInfo& conn_info,
						const std::string& srv_id, const ServerConfig& server_config) : 
		conn_id_(conn_id),
		socket_(std::move(socket)),
		conn_info_(conn_info),
		srv_id_(srv_id),
		server_config_(&server_config),
		accepted_at_(Clock::now()),
		last_activity_(accepted_at_),
		state_(StateReading{}),
		http_parser_(server_config.client_max_body_size, LogCtx())
{ }

/* ========================================================================== */
/*                               Public Methods                               */
/* ========================================================================== */

// Variable result is defined by default ctor with 0 size
// That give us "no option return" so fd would be active and wait for next check
InstructionList	Connection::OnReadable(){
	InstructionList		instructions{};
	char				buf[kBufSize];

	ssize_t recv_bytes = ::recv(socket_.fd(), buf, kBufSize - 1, 0);

	if (recv_bytes < 0){
		LOG_WARN("recv failed, closing", LogCtx());
		instructions.Add(Action::CloseConnection, socket_.fd());
		return instructions;
	}
	// if Connection disrupted with ctrl+C we go here too
	if (recv_bytes == 0){
		LOG_DEBUG("connection closed by peer", LogCtx());
		instructions.Add(Action::CloseConnection, socket_.fd());
		return instructions;
	}
	if (InStateCgi()){
		return DiscardWhileCgi(recv_bytes);
	}

	last_activity_ = Clock::now();
	LOG_DEBUG("recv " + std::to_string(recv_bytes) + " bytes", LogCtx());
	// Passing recv_bytes (instead of relying on '\0') allows chunk data to
	// contain binary bytes.
	return ProcessReceivedBytes(buf, static_cast<size_t>(recv_bytes));
}

InstructionList Connection::ProcessReceivedBytes(const char* buf, size_t length){
	InstructionList		instructions{};
	HttpParserState		status = http_parser_.Feed(buf, length);

	switch (status){
		case HttpParserState::NeedMoreData:
			LOG_DEBUG("request incomplete, waiting for more data", LogCtx());
			break; // No instructions => fd goes through run loop again + keep StateReading
		case HttpParserState::Complete:
			instructions = HandleCompleteRequest();
			break;
		case HttpParserState::InvalidRequest:
			LOG_DEBUG("invalid request", LogCtx());
			instructions = HandleErrorResponse(BadRequest);
			break;
		case HttpParserState::ContentLengthTooLarge:
			instructions = HandleErrorResponse(PayloadTooLarge);
			break;
	}
	return instructions;
}

InstructionList	Connection::HandleCompleteRequest(){
	HttpRequest			request = http_parser_.GetRequest();
	HttpRouter			router(request, server_config_, LogCtx());
	const auto			cgi_req = router.TryGetCgiRequest();

	if (cgi_req != std::nullopt)
		return HandleCgiRoute(request, *cgi_req);
	return HandleStaticRoute(router.GetRoutedRequest());
}

InstructionList	Connection::HandleCgiRoute(HttpRequest& request, const CgiRequest& cgi_request){
	InstructionList		instructions{};
	Cgi					cgi(conn_info_, request, cgi_request, LogCtx());
	HttpStatusCode		status_code = cgi.SpawnChild();

	if (status_code != HttpStatusCode::OK){
		instructions.Add(Action::WaitWritable, socket_.fd());
		state_ = StateWriting{BuildCgiError(status_code), 0};
		LOG_WARN("cgi spawn failed", LogCtx());
		return instructions;
	}
	return EnterCgiState(cgi, request);
}

InstructionList	Connection::EnterCgiState(Cgi& cgi, HttpRequest& request){
	InstructionList		instructions{};

	if (cgi.pipe_write_fd() != posix::kInvalidFd)
		instructions.Add(Action::WatchCgiWrite, cgi.pipe_write_fd());
	instructions.Add(Action::WatchCgiRead, cgi.pipe_read_fd());
	[[maybe_unused]] size_t body_size = request.body_.size();
	state_ = StateCGI{posix::UniqueFd{cgi.pipe_read_fd()}, 
						cgi.child_pid(),
						{},
						{Clock::now() + kCgiTimeout},
						posix::UniqueFd{cgi.pipe_write_fd()},
						std::move(request.body_),
						0
					};
	LOG_DEBUG("request parsed, body " + std::to_string(body_size) + " bytes", LogCtx());
	return instructions;
}

InstructionList	Connection::HandleStaticRoute(const RoutedRequest& routed_request){
	InstructionList	instructions{};
	HttpResponse	response(server_config_, LogCtx());

	response.BuildResponse(routed_request);
	instructions.Add(Action::WaitWritable, socket_.fd());
	state_ = StateWriting{response.Serialize(), 0};
	LOG_DEBUG("request parsed", LogCtx());
	return instructions;
}

InstructionList Connection::HandleErrorResponse(int status_code)
{
	InstructionList		instructions{};
	HttpResponse		response(server_config_, LogCtx());

	response.BuildErrorResponse(status_code);
	instructions.Add(Action::WaitWritable, socket_.fd());
	state_ = StateWriting{response.Serialize(), 0};
	LOG_DEBUG("error " + std::to_string(status_code), LogCtx());
	return instructions;
}

// ssize_t send(size_t size;
                    //   int sockfd, const void buf[size], size_t size,
					//  int flags);

InstructionList	Connection::OnWritable(){
	InstructionList	instructions{};
	StateWriting&	w = std::get<StateWriting>(state_);
	const char*		data = w.buffer.data() + w.offset;
	size_t			len = w.buffer.size() - w.offset;
	ssize_t			send_bytes = ::send(socket_.fd(), data, len, 0);

	if (send_bytes < 0)
	{
		// Track an error
		// can't use errno, so just close conenction
		LOG_WARN("send failed, closing", LogCtx());
		instructions.Add(Action::CloseConnection, socket_.fd());
		return instructions;
	}

	last_activity_ = Clock::now();
	w.offset += send_bytes;
	LOG_DEBUG("send " + std::to_string(send_bytes) + " bytes, progress "
				+ std::to_string(w.offset) + "/" + std::to_string(w.buffer.size()), LogCtx());

	if (w.offset == w.buffer.size()){
		LOG_DEBUG("response fully sent, closing", LogCtx());
		instructions.Add(Action::CloseConnection, socket_.fd());
		// when keep alive logic will be implemented
		// state_ = StateReading{};
		// instructions.Add(Action::WaitReadable, socket_.fd());
	}
	return instructions;
}

InstructionList	Connection::OnCgiReadable(){
	StateCGI&						state_cgi = std::get<StateCGI>(state_);
	std::array <char, kBufSize>		buf;

	ssize_t bytes = ::read(state_cgi.pipe_read.fd(), buf.data(), buf.size());

	if (bytes < 0){
		LOG_ERROR("cgi read failed", LogCtx());
		return AbortCgi(state_cgi, HttpStatusCode::BadGateway);
	}
	if (bytes > 0){
		if (state_cgi.output.size() + bytes > kMaxCgiOutput){
			LOG_WARN("cgi output too large", LogCtx());
			return AbortCgi(state_cgi, HttpStatusCode::BadGateway);
		}
		state_cgi.output.append(buf.data(), bytes); // bytes automatically will be casted to the size_t
		return {}; // like in OnReadable() no instructions, because we are waiting for more data
	}
	return ProcessCgiOutput(state_cgi);
}

InstructionList	Connection::HandleTimeouts(Clock::time_point now){
	if (std::holds_alternative<StateReading>(state_))
		return HandleReadTimeout((now));
	if (std::holds_alternative<StateWriting>(state_))
		return HandleWriteTimeout(now);
	return HandleCgiDeadline(now);
}

InstructionList	Connection::OnCgiWritable(){
	StateCGI&		state_cgi = std::get<StateCGI>(state_);
	
	if (!state_cgi.pipe_write.IsOpen()){
		return {};
	}

	const char*		data = state_cgi.body.data() + state_cgi.body_offset;
	size_t			len = state_cgi.body.size() - state_cgi.body_offset;

	ssize_t			write_bytes = ::write(state_cgi.pipe_write.fd(), data, len);

	if (write_bytes < 0){
		LOG_WARN("cgi write failed", LogCtx());
		return CloseCgiWriteFd(state_cgi);
	}

	state_cgi.body_offset += write_bytes;
	if (state_cgi.body_offset == state_cgi.body.size()){
		return CloseCgiWriteFd(state_cgi);
	}
	return {};
}

/* ========================================================================== */
/*                             Accessors & Mutators                           */
/* ========================================================================== */

const std::string	Connection::srv_id() const noexcept {
	return srv_id_;
}

bool	Connection::InStateCgi() const noexcept {
	return std::holds_alternative<StateCGI>(state_);
}

int	Connection::cgi_read_fd() const noexcept {
	const StateCGI* state_cgi = std::get_if<StateCGI>(&state_);
	if (!state_cgi)
		return posix::kInvalidFd;
	return state_cgi->pipe_read.fd();
}

int	Connection::cgi_write_fd() const noexcept {
	const StateCGI* state_cgi = std::get_if<StateCGI>(&state_);
	if (!state_cgi)
		return posix::kInvalidFd;
	return state_cgi->pipe_write.fd();
}


pid_t	Connection::cgi_pid() const noexcept {
	const StateCGI* state_cgi = std::get_if<StateCGI>(&state_);
	if (!state_cgi)
		return posix::kInvalidPid;
	return state_cgi->child_pid;
}

// Log context of this connection: srv_id + "conn=N fd=N STATE pid=N".
// Built on each call, so it always shows the current state.
LogContext	Connection::LogCtx() const {
	std::string	state = "READ";
	std::string	pid = "-";	// only CGI has a child process

	if (std::holds_alternative<StateWriting>(state_))
		state = "WRITE";
	else if (const StateCGI* state_cgi = std::get_if<StateCGI>(&state_)){
		state = "CGI";
		pid = std::to_string(state_cgi->child_pid);
	}

	// Each value has the same width, so the next field lines up
	std::string	fields = "conn=" + Logger::FillWithSpaces(std::to_string(conn_id_), 3)
						+ " fd=" + Logger::FillWithSpaces(std::to_string(socket_.fd()), 3)
						+ " " + Logger::FillWithSpaces(state, 5)
						+ " pid=" + pid;
	return LogContext(srv_id_, fields);
}

// const ServerConfig&	Connection::server_config() const noexcept{1
// 	return *server_config_;
// }

/* ========================================================================== */
/*                              Private Methods                               */
/* ========================================================================== */

InstructionList	Connection::ProcessCgiOutput(StateCGI& state_cgi){
	InstructionList		instructions = StopCgiIo(state_cgi);
	const pid_t			pid = state_cgi.child_pid;

	instructions.AddPid(Action::ReapChild, pid);

	if (!HasHeaderEnd(state_cgi.output)){
		LOG_WARN("cgi output has no headers", LogCtx());
		state_ = StateWriting{BuildCgiError(HttpStatusCode::BadGateway), 0};
	}
	else{
		state_ = StateWriting{BuildCgiResponse(state_cgi.output), 0};
		LOG_DEBUG("cgi output ready, pid " + std::to_string(pid), LogCtx());
	}

	last_activity_ = Clock::now();
	return instructions;
}

InstructionList	Connection::StopCgiIo(StateCGI& state_cgi){
	InstructionList	instructions = CloseCgiWriteFd(state_cgi);

	instructions.Add(Action::StopWatching, state_cgi.pipe_read.fd());
	instructions.Add(Action::WaitWritable, socket_.fd());

	return instructions;
}

InstructionList	Connection::DiscardWhileCgi([[maybe_unused]]ssize_t recv_bytes){
	LOG_DEBUG("data during cgi discarded, " + std::to_string(recv_bytes) + " bytes", LogCtx());
	return {};
}

InstructionList	Connection::AbortCgi(StateCGI& state_cgi, HttpStatusCode code){
	InstructionList	instructions = StopCgiIo(state_cgi);
	
	instructions.AddPid(Action::KillChild, state_cgi.child_pid);

	state_ = StateWriting{BuildCgiError(code), 0};
	last_activity_ = Clock::now();
	return instructions;
}

InstructionList	Connection::CloseCgiWriteFd(StateCGI& state_cgi){
	InstructionList instructions{};

	if (!state_cgi.pipe_write.IsOpen())
		return {};

	instructions.Add(Action::StopWatching, state_cgi.pipe_write.fd());
	state_cgi.pipe_write.Close();
	return instructions;
}

InstructionList	Connection::HandleCgiDeadline(Clock::time_point now){
	StateCGI&	state_cgi = std::get<StateCGI>(state_);
	if (now < state_cgi.deadline_point)
		return {};
	LOG_WARN("cgi timeout", LogCtx());
	return AbortCgi(state_cgi, HttpStatusCode::GatewayTimeout);
}

InstructionList	Connection::HandleReadTimeout(Clock::time_point now){
	InstructionList	instructions{};
	bool			idle = now - last_activity_ > kIdleTimeout;
	bool			slow_headers = false;
	
	if (!http_parser_.HeadersComplete() && now - accepted_at_ > kHeaderTimeout)
		slow_headers = true;

	if (idle || slow_headers){
		std::string	reason = "idle read";
		if (slow_headers)
			reason = "headers";
		LOG_WARN("timeout: " + reason, LogCtx());
		instructions.Add(Action::CloseConnection, socket_.fd());
	}
	return instructions;
}

InstructionList	Connection::HandleWriteTimeout(Clock::time_point now){
	InstructionList	instructions{};

	if (now - last_activity_ > kIdleTimeout){
		LOG_WARN("timeout: idle send", LogCtx());
		instructions.Add(Action::CloseConnection, socket_.fd());
	}
	return instructions;
}
