#pragma once

#include <demonware/lobby_service.hpp>

namespace demonware
{
	// Player files (service 10), one file on disk per owner and name. The game only uploads
	// (its "ghost", made from the save data); getting a file back answers the same file.
	class bdStorage final : public service
	{
	public:
		explicit bdStorage(std::filesystem::path folder);

		[[nodiscard]] uint8_t get_id() const override
		{
			return 10;
		}

		[[nodiscard]] const char* get_name() const override
		{
			return "bdStorage";
		}

		bool handle(stream_connection& connection, lobby_session& session, task& t) override;

	private:
		std::filesystem::path folder_;

		[[nodiscard]] std::filesystem::path get_path(uint64_t owner, const std::string& name) const;

		void upload_file(stream_connection& connection, const lobby_session& session, task& t) const;
	};
}
