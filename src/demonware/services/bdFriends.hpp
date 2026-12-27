#pragma once

#include <demonware/lobby_service.hpp>

namespace demonware
{
	class bdFriends final : public service
	{
	public:
		[[nodiscard]] uint8_t get_id() const override
		{
			return 9;
		}

		[[nodiscard]] const char* get_name() const override
		{
			return "bdFriends";
		}

		bool handle(stream_connection& connection, lobby_session& session, task& t) override;
	};
}
