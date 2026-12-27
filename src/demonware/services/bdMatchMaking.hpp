#pragma once

#include <demonware/lobby_service.hpp>

namespace demonware
{
	// A hosted game as the client describes it: the host's addresses, the session ID and key the
	// server assigned, then the game's own fields (the host's name, the settings and player counts).
	struct session_description
	{
		std::string addresses{};
		std::string id{};
		std::string key{};
		std::array<int32_t, 5> header{};
		std::string host_name{};
		std::string name{};
		std::array<int32_t, 13> values{};

		bool deserialize(bit_buffer& buffer);
		void serialize(bit_buffer& buffer) const;
	};

	// The game's matchmaking (service 5 in this Demonware generation; 21 in later SDKs).
	class bdMatchMaking final : public service
	{
	public:
		[[nodiscard]] uint8_t get_id() const override
		{
			return 5;
		}

		[[nodiscard]] const char* get_name() const override
		{
			return "bdMatchMaking";
		}

		bool handle(stream_connection& connection, lobby_session& session, task& t) override;
		void on_disconnect(const lobby_session& session) override;

	private:
		struct hosted_session
		{
			uint64_t owner{};
			std::string owner_name{};
			session_description description{};
		};

		// Keyed by the 8-byte session ID.
		std::unordered_map<std::string, hosted_session> sessions_{};

		[[nodiscard]] std::string make_session_id() const;

		void create_session(stream_connection& connection, const lobby_session& session, task& t);
		void update_session(stream_connection& connection, const lobby_session& session, task& t);
		void get_session(stream_connection& connection, task& t);
		void delete_session(stream_connection& connection, const lobby_session& session, task& t);
		void find_sessions(stream_connection& connection, const lobby_session& session, task& t);
	};
}
