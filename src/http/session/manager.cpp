#include "http/session/manager.hpp"
#include "http/parser/utils.hpp"

#include <ctime>
#include <cassert>

/* ========================================================================== */
/*                             Anonymous Namespace                            */
/* ========================================================================== */

namespace {
	std::string	CurrentTimeHHMMSS(){
		std::time_t	current_time = std::time(nullptr);
		std::tm*	local_time = std::localtime(&current_time);

		if (!local_time)
			return "??:??:??";

		char	str[9];
		std::strftime(str, sizeof(str), "%H:%M:%S", local_time);
		return str;
	}
}

/* ========================================================================== */
/*                               Public Methods                               */
/* ========================================================================== */

SessionInfo	SessionManager::HandleSession(const std::string& cookie_header, Clock::time_point now){
	RemoveOldSessions(now);

	std::string	id = ExtractId(cookie_header);

	if (IsValidId(id)){
		auto it = sessions_.find(id);
		if (it != sessions_.end()){
			Session& session = it->second;
			session.last_access = now;
			session.request_count += 1;
			lru_.splice(lru_.begin(), lru_, session.pos); // (where, from where, which node)
			return {id, false, session.request_count, session.created};
		}
	}

	assert(sessions_.size() <= kMaxSessions); 
	if (sessions_.size() == kMaxSessions )
		EraseOldest();

	id = GenerateId();
	lru_.push_front(id);
	std::string created = CurrentTimeHHMMSS();
	sessions_[id] = Session{created, now, 1, lru_.begin()};
	return {id, true, 1, created};
}

/* ========================================================================== */
/*                              Private Methods                               */
/* ========================================================================== */

std::string SessionManager::ExtractId(const std::string& cookie_header){
	size_t	pos = 0;

	while (pos < cookie_header.length()){
		size_t	end = cookie_header.find(';', pos);

		if (end == std::string::npos)
			end = cookie_header.length();

		std::string header = cookie_header.substr(pos, end - pos);
		pos = end + 1;


		size_t sign = header.find('=');
		if (sign == std::string::npos)
			continue;
		std::string	name = http::TrimOWS(header.substr(0, sign));
		std::string	value = http::TrimOWS(header.substr(sign + 1));
		if (name == "session_id")
			return value;
	}
	return "";
}

// Generates a new session id: kIdLength (32) characters from kHex ("0-9a-f").
//
// To protect session_id from brute force hack I use this strategy:
// 1 - make number of id combinations big enough - 2^128  ('128-bit randomness')
// 2 - use combination of randomness and hex encoding:
//       - take random number from random_device  (2^32 possible combinations)
//       - use % 16 and convert result into hexadecimal equivalent (2^4 possible combinations)
//       - repeat this 32 times => 2^(4*32) => 2^128 combinations
// I chose hex because it has 16 characters, and 2^32 is divisible by 16: 
// every remainder 0..15 is equally likely, so there is no modulo bias.

std::string	SessionManager::GenerateId(){
	std::string	id;

	id.reserve(kIdLength);

	for (size_t i = 0; i < kIdLength; i++){
		unsigned int number = random_();
		id += kHex[number % kHex.size()];
	}
	return id;
}

bool	SessionManager::IsValidId(const std::string& id){
	if (id.length() != kIdLength)
		return false;
	for (char c : id){
		if (kHex.find(c) == std::string_view::npos)
			return false;
	}
	return true;
}

void	SessionManager::RemoveOldSessions(Clock::time_point now){
	while (!lru_.empty()){
		const Session&	oldest = sessions_.at(lru_.back()); // lru_.back() return session id

		if (now - oldest.last_access < kTtl)
			break;
		EraseOldest();
	}
}

void	SessionManager::EraseOldest(){
	sessions_.erase(lru_.back()); // .back() give id which is key for hashmap
	lru_.pop_back();
}
