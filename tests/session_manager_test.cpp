#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "http/session/manager.hpp"

#include <chrono>
#include <string>

TEST_SUITE("SessionManager") {

	TEST_CASE("No cookie -> new session") {
		SessionManager	manager;
		SessionInfo		info = manager.HandleSession("", Clock::now());

		CHECK(info.is_new);
		CHECK(info.id.size() == 32);
		CHECK(info.request_count == 1);
	}

	TEST_CASE("Same id again -> same session, counter grows") {
		SessionManager	manager;
		Clock::time_point	now = Clock::now();
		SessionInfo		first = manager.HandleSession("", now);
		SessionInfo		second = manager.HandleSession("session_id=" + first.id, now);

		CHECK_FALSE(second.is_new);
		CHECK(second.id == first.id);
		CHECK(second.request_count == 2);
	}

	TEST_CASE("Two clients -> two different ids") {
		SessionManager	manager;
		SessionInfo		a = manager.HandleSession("", Clock::now());
		SessionInfo		b = manager.HandleSession("", Clock::now());

		CHECK(a.id != b.id);
	}

	TEST_CASE("Invalid id -> ignored, new session") {
		SessionManager	manager;
		SessionInfo		info = manager.HandleSession("session_id=81191c8220ae897b0d658dFA85869165", Clock::now());

		CHECK(info.is_new);
		CHECK(info.id != "81191c8220ae897b0d658dFA85869165");
	}

	TEST_CASE("Expired session -> new session") {
		SessionManager		manager;
		Clock::time_point	now = Clock::now();
		SessionInfo			first = manager.HandleSession("", now);
		SessionInfo			later = manager.HandleSession("session_id=" + first.id,
												now + std::chrono::minutes(6)); // TTL is 5 min

		CHECK(later.is_new);
		CHECK(later.id != first.id);
	}
}
