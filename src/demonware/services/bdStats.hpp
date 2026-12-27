#pragma once

#include <demonware/lobby_service.hpp>

namespace demonware
{
	// One player's row of a leaderboard, as the game writes it: a rating it is ranked by, six
	// values of its own and, on the online boards, one more 64-bit value.
	struct stats_row
	{
		uint64_t entity_id{};
		std::string name{};
		uint64_t rating{};
		std::array<uint32_t, 6> values{};
		std::optional<int64_t> extra{};
	};

	// The leaderboards (service 4), kept in one binary file. Rows rank by rating, highest first.
	class bdStats final : public service
	{
	public:
		explicit bdStats(std::filesystem::path file);

		[[nodiscard]] uint8_t get_id() const override
		{
			return 4;
		}

		[[nodiscard]] const char* get_name() const override
		{
			return "bdStats";
		}

		bool handle(stream_connection& connection, lobby_session& session, task& t) override;

	private:
		using board = std::vector<stats_row>;

		std::filesystem::path file_;
		std::unordered_map<int32_t, board> boards_{};

		void load();
		void save() const;

		// The board, sorted; rank n is index n - 1.
		board& get_board(int32_t board_id);
		static void sort(board& rows);
		static size_t find_entity(const board& rows, uint64_t entity_id);

		void write_stats(stream_connection& connection, const lobby_session& session, task& t);
		void delete_stats(stream_connection& connection, const lobby_session& session, task& t);
		void read_by_entity(stream_connection& connection, task& t);
		void read_multiple(stream_connection& connection, task& t);
		void read_leaderboard(stream_connection& connection, task& t);
		void read_around_rating(stream_connection& connection, task& t);

		// The reply of a read: the rows `first`..`first + count` of the board.
		void send_rows(stream_connection& connection, const task& t, const board& rows,
		               const std::vector<size_t>& indices) const;
	};
}
