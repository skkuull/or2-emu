#pragma once

#include <demonware/lobby_service.hpp>

namespace demonware
{
	class bdMessaging final : public service
	{
	public:
		[[nodiscard]] uint8_t get_id() const override
		{
			return 6;
		}

		[[nodiscard]] const char* get_name() const override
		{
			return "bdMessaging";
		}

		bool handle(stream_connection& connection, lobby_session& session, task& t) override;
	};
}
