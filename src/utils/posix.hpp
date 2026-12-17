#pragma once

#include <sys/types.h>
#include <string>
#include <chrono>

using Clock = std::chrono::steady_clock;

namespace posix {
	inline constexpr int	kInvalidFd = -1;
	inline constexpr pid_t	kInvalidPid = -1;
	inline constexpr pid_t	kForkChild = 0;
	inline constexpr int	kSyscallError = -1;
	inline constexpr int	kSuccess = 0;
	inline constexpr int	kAssumedMaxFds = 1024; // usual ulimit -n on Linux, not a POSIX value

	bool	SetNonBlockingMode(int fd, const std::string& fd_type, const std::string& ctx="");
	void	CloseFd(int& fd) noexcept;

	// Owns one fd and closes it in the destructor.
	// Move-only: a copy would close the same fd twice.
	class UniqueFd {
		public:
			UniqueFd() = delete;
			explicit UniqueFd(int fd);
			~UniqueFd();

			// Copy
			UniqueFd(const UniqueFd& other) = delete;
			UniqueFd&	operator=(const UniqueFd& other) = delete;

			// Move
			UniqueFd(UniqueFd&& other) noexcept;
			UniqueFd&	operator=(UniqueFd&& other) noexcept;

			bool	IsOpen() const;
			void	Close();
			int		fd() const;

		private:
			int	fd_ = kInvalidFd;
	};
}
