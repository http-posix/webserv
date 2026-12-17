#pragma once

#include "app/server/server.hpp"
#include "io/event_loop/poll_manager.hpp"
#include "io/connection/connection.hpp"
#include "io/event_loop/child_reaper.hpp"
#include "utils/posix.hpp"
#include "http/session/manager.hpp"

#include <cstddef>
#include <unordered_map>

/**
 * Single-threaded poll() loop. Owns all listeners and connections.
 *
 * - Accepts clients and routes poll events to the owning Connection
 *   (a CGI pipe fd is mapped to its client fd in cgi_owners_).
 * - Applies the InstructionList that Connection returns: poll set changes
 *   go to PollManager, kill/reap of CGI children goes to ChildReaper.
 *   Connection never calls them directly.
 * - Once per iteration: reaps finished children, checks CGI timeouts.
 * - On shutdown: kills and waits for all CGI children that are left.
 */
class EventLoop{
	public:
		EventLoop() = delete;
		explicit EventLoop(std::vector<Server>&& listeners);
		~EventLoop();

		void run();

	private:
		std::vector<Server>					listeners_;
		// not kVariableName `cause value defined in runtime. not a compile time
		const size_t						size_listeners_;
		static constexpr int				kPollTimeoutMs = 1000; // additional timeout needed for (60-75 sec in NGINX – we need ms(!))
		PollManager							pm_;
		ChildReaper							reaper_;
		SessionManager						session_manager_;
		std::unordered_map<int, Connection>	connections_;
		std::unordered_map<int, int>		cgi_owners_;

		bool								accept_paused_ = false;
		size_t								next_conn_id_ = 1;


		// methods
		void			ProcessEvents();
		void			HandlePollError();
		void			HandleWatched(int ready_count);
		void			HandleListener(pollfd poll_entry, size_t i);
		void			LogListenerErrorAndShutdown(pollfd poll_entry, const std::string& srv_id);
		void			AcceptConnection(int fd, const Server& l);
		void			HandleAcceptError(int err, const Server& l);
		void			PauseAccepting();
		void			ResumeAccepting();
		void			HandleConnectionEvent(pollfd poll_entry);
		InstructionList	HandleSocketEvent(pollfd entry, Connection& conn);
		InstructionList	HandleCgiPipeEvent(pollfd entry, Connection& conn);
		void			RequestShutdown();
		int				FindOwner(int fd);
		void			ApplyInstructions(const InstructionList& instructions, int owner_fd);
		void			CloseConnection(int fd);
		void			CheckTimeouts();
		void			RetryAcceptIfIdle();
	};
