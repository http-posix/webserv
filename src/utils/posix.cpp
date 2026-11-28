#include "utils/posix.hpp"
#include "utils/logger/logger.hpp"

#include <fcntl.h>
#include <cerrno>
#include <cstring>
#include <unistd.h>

// using namespace is trade-off:
// `-` compiler woudn't catch mistake in naming and implicitly will create a new function. 
// `+` shorter call for class UniqueFd

namespace posix{

/* ========================================================================== */
/*                                  Functions                                 */
/* ========================================================================== */

// read-modify-write pattern is a best practice in POSIX
// but flag F_GETFL isn't allowed in this project
// in this particular project this is ok,
// because we set flags on just created fd which hasn't any other flags
bool	SetNonBlockingMode(int fd, const std::string& fd_type, const std::string& ctx){
/* 
	int flags = ::fcntl(fd, F_GETFL, 0);
	if (flags == kSyscallError)
	{
		LOG_ERROR("fcntl(F_GETFL) failed on" + fd_type + " " + std::to_string(fd) + ": " + std::string(strerror(errno)));
		return false;
	}
*/
	if (::fcntl(fd, F_SETFL, O_NONBLOCK) == kSyscallError){
		LOG_ERROR("fcntl(F_SETFL) failed on " + fd_type + " "
			+ std::to_string(fd) + ": "
			+ std::string(strerror(errno))
			+ ctx);
		return false;
	}
	return true;
}

void	CloseFd(int& fd) noexcept{
	if (fd != kInvalidFd){
		::close(fd);
		fd = kInvalidFd;
	}
}

/* ========================================================================== */
/*                                  UniqueFd                                  */
/* ========================================================================== */

UniqueFd::UniqueFd(int fd): fd_(fd) {}

UniqueFd::~UniqueFd() { CloseFd(fd_);}

UniqueFd::UniqueFd(UniqueFd&& other) noexcept{
	fd_ = other.fd_;
	other.fd_ = kInvalidFd;
}

UniqueFd& UniqueFd::operator=(UniqueFd&& other) noexcept{
	if (this != &other){
		CloseFd(fd_);
		fd_ = other.fd_;
		other.fd_ = kInvalidFd;
	}
	return *this;
}

bool	UniqueFd::IsOpen() const{
	return fd_ != kInvalidFd;
}

void	UniqueFd::Close(){
	CloseFd(fd_);
}

int	UniqueFd::fd() const{
	return fd_;
}

}
