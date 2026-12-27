#include <std_include.hpp>

#include "bdProfiles.hpp"

#include <console.hpp>

namespace demonware
{
	namespace
	{
		constexpr uint8_t set_public_info = 1;
	}

	bool bdProfiles::handle(stream_connection& connection, lobby_session& session, task& t)
	{
		switch (t.id)
		{
		case set_public_info:
			// The profile the game uploads when it signs in; nothing reads it back yet.
			console::info("[bdProfiles] '%s' set their public profile:\n%s", session.username.c_str(),
			              t.params.describe().c_str());
			send_task_reply(connection, t, no_error);
			return true;
		default:
			return false;
		}
	}
}
