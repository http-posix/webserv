#pragma once

#include "utils/posix.hpp"

#include <chrono>
#include <list>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>

struct	SessionInfo{
	std::string		id;
	bool			is_new;
	size_t			request_count;
	std::string		created;
};

class SessionManager{
	public:
		SessionManager() = default;
		~SessionManager() = default;
	
		//copy
		SessionManager(const SessionManager& other) = delete;
		SessionManager& operator=(const SessionManager& other) = delete;

		// move
		SessionManager(SessionManager&& other) = delete;
		SessionManager& operator=(SessionManager&& other) = delete;

		SessionInfo	HandleSession(const std::string& cookie_header, Clock::time_point now);

	private:
		static constexpr std::chrono::minutes		kTtl{5}; // time to live
		static constexpr size_t						kMaxSessions = 1000;
		static constexpr std::string_view			kHex = "0123456789abcdef";
		static constexpr size_t						kIdLength = 32;

		struct Session{
			std::string							created;
			Clock::time_point					last_access;
			size_t								request_count;
			std::list<std::string>::iterator	pos; // where it is in lru_
		};

		std::list<std::string>						lru_; // Least Recently Used
		std::unordered_map<std::string, Session>	sessions_;
		std::random_device							random_;

		void		RemoveOldSessions(Clock::time_point now);
		void		EraseOldest();
		std::string	GenerateId();
		std::string	ExtractId(const std::string& cookie_header); // "" if not found
		bool		IsValidId(const std::string& id);
};
