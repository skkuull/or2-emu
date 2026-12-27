#include <std_include.hpp>

#include "bdMessaging.hpp"

#include <console.hpp>

namespace demonware
{
	namespace
	{
		constexpr uint8_t get_mail = 1;
	}

	bool bdMessaging::handle(stream_connection& connection, lobby_session& session, task& t)
	{
		switch (t.id)
		{
		case get_mail:
			// the mail headers (empty: no mail yet)
			console::debug("[bdMessaging] '%s': get_mail", session.username.c_str());
			send_empty_list_reply(connection, t);
			return true;
		default:
			return false;
		}
	}
}
