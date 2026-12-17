#include "cgi/cgi.hpp"
#include "http/http_status_code.hpp"
#include "utils/logger/logger.hpp"
#include "io/event_loop/signal_handler.hpp"
#include "utils/posix.hpp"

#include <unistd.h>
#include <cstdlib>
#include <fcntl.h>
#include <sys/stat.h>

/* ========================================================================== */
/*                             Anonymous Namespace                            */
/* ========================================================================== */

namespace {
	std::pair<std::string, std::string>	SplitPath(const std::string& path){
		size_t	slash = path.rfind('/');

		if (slash == std::string::npos)
			return {".", path};
		if (slash == 0)
			return {"/", path.substr(1)};
		return {path.substr(0, slash), path.substr(slash + 1)};
		}

	bool	RedirectStdinToDevNull(){
		int	dev_null = ::open("/dev/null", O_RDONLY);
		if (dev_null == -1 || ::dup2(dev_null, STDIN_FILENO) == -1)
			return false;
		::close(dev_null);
		return true;
	}
}

/* ========================================================================== */
/*                          Constructors & Destructors                        */
/* ========================================================================== */

Cgi::Cgi(const ConnInfo& info,
		const HttpRequest& req,
		const CgiRequest& cgi_info,
		const LogContext& log_ctx,
		const SessionInfo& session_info):
	log_ctx_(log_ctx),
	cgi_env_(info, req, cgi_info, session_info),
	interpreter_(cgi_info.interpreter),
	has_body_(!req.body_.empty())
{
	BuildArgv(cgi_info.script_filename);
}

/* ========================================================================== */
/*                               Public Methods                               */
/* ========================================================================== */

HttpStatusCode	Cgi::SpawnChild(){
	if (!CheckInterpreter()){
		return HttpStatusCode::InternalServerError;
	}

	if (!OpenPipe(stdout_pipe_, kReadEnd, "stdout_pipe"))
		return HttpStatusCode::InternalServerError;
	if (has_body_ && !OpenPipe(stdin_pipe_, kWriteEnd, "stdin_pipe")){
		ClosePipeFds(stdout_pipe_);
		return HttpStatusCode::InternalServerError;
	}

	pid_ = ::fork();
	if (pid_ == posix::kInvalidPid){
		LOG_ERROR("fork() failed", log_ctx_);
		ClosePipeFds(stdout_pipe_);
		ClosePipeFds(stdin_pipe_);
		return HttpStatusCode::InternalServerError;
	}
	if (pid_ == posix::kForkChild){
		if (::dup2(stdout_pipe_[kWriteEnd], STDOUT_FILENO) == posix::kSyscallError){
			LOG_ERROR("dup2() failed", log_ctx_);
			std::_Exit(1);
		}
		if (has_body_){
			if (::dup2(stdin_pipe_[kReadEnd], STDIN_FILENO) == posix::kSyscallError){
				LOG_ERROR("dup2() failed", log_ctx_);
				std::_Exit(1);
			}
		}
		CloseInheritedFds();
		if (chdir(script_dir_.c_str()) == posix::kSyscallError)
			std::_Exit(1);
		Signal::SetupDefaultSignals();
		if (!has_body_ && !RedirectStdinToDevNull())
			std::_Exit(1);

		execve(interpreter_.c_str(), argv_, cgi_env_.Envp());
		std::_Exit(127);
	}
	posix::CloseFd(stdout_pipe_[kWriteEnd]);
	if (has_body_)
		posix::CloseFd(stdin_pipe_[kReadEnd]);
	return HttpStatusCode::OK;
}

/* ========================================================================== */
/*                             Accessors & Mutators                           */
/* ========================================================================== */

int	Cgi::pipe_read_fd() const noexcept{
	return stdout_pipe_[kReadEnd];
}

pid_t	Cgi::child_pid() const noexcept{
	return pid_;
}

int	Cgi::pipe_write_fd() const noexcept{
	return stdin_pipe_[kWriteEnd];
}

/* ========================================================================== */
/*                              Private Methods                               */
/* ========================================================================== */

void	Cgi::BuildArgv(const std::string& script_filename){
	auto[dir, file] = SplitPath(script_filename);
	script_dir_ = dir;
	script_file_ = file;
	argv_[0] = interpreter_.data();
	argv_[1] = script_file_.data();
}

void	Cgi::ClosePipeFds(std::array<int, 2>& fds){
	posix::CloseFd(fds[kWriteEnd]);
	posix::CloseFd(fds[kReadEnd]);
}

void	Cgi::CloseInheritedFds(){
	for (int fd = 3; fd < posix::kAssumedMaxFds; fd++)
		::close(fd);
}

bool	Cgi::OpenPipe(std::array<int, 2>& fds, int server_end, const char* name){
	if (::pipe(fds.data()) == posix::kSyscallError){
		LOG_ERROR(std::string("Failed pipe() for ") + name, log_ctx_);
		return false;
	}
	if (!posix::SetNonBlockingMode(fds[server_end], "pipe fd", log_ctx_.srv_id)){
		ClosePipeFds(fds);
		return false;
	}
	return true;
}

bool	Cgi::CheckInterpreter(){
	struct stat	st;

	if (::stat(interpreter_.c_str(), &st) == posix::kSyscallError
		|| !S_ISREG(st.st_mode)
		|| ::access(interpreter_.c_str(), X_OK) == posix::kSyscallError){
		LOG_ERROR("cgi interpreter not executable: " + interpreter_, log_ctx_);
		return false;
	}
	return true;
}
