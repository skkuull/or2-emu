#include <std_include.hpp>

#include "bdFriends.hpp"

#include <console.hpp>

namespace demonware
{
	namespace
	{
		constexpr uint8_t get_friends = 5;
	}

	bool bdFriends::handle(stream_connection& connection, lobby_session& session, task& t)
	{
		switch (t.id)
		{
		case get_friends:
			// the friends list (empty: no friends service yet)
			console::debug("[bdFriends] '%s': get_friends", session.username.c_str());
			send_empty_list_reply(connection, t);
			return true;
		default:
			return false;
		}
	}
}
