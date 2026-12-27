#include <std_include.hpp>

#include "bdStats.hpp"

#include <console.hpp>

namespace demonware
{
	namespace
	{
		enum task_id : uint8_t
		{
			write = 1,
			remove = 2,
			read_by_entity_id = 3,
			read_multiple_ids = 4,
			read_leaderboard_page = 5,
			read_around = 6,
		};

		constexpr uint32_t file_magic = 0x5332524F; // "OR2S"
		constexpr uint32_t file_version = 1;
		// The game's result holder has room for 16 rows.
		constexpr size_t max_rows = 16;

		bool skip_leading_byte(task& t)
		{
			uint8_t unused{};
			return t.params.read_uint8(unused);
		}

		// The game writes its row values as uint32 and reads them back as int32.
		bool read_value(bit_buffer& buffer, uint32_t& value)
		{
			if (buffer.peek_type() == bit_type::int32)
			{
				int32_t signed_value{};
				const auto ok = buffer.read_int32(signed_value);
				value = static_cast<uint32_t>(signed_value);
				return ok;
			}

			return buffer.read_uint32(value);
		}

		template <typename T>
		void write_raw(std::ofstream& stream, const T& value)
		{
			stream.write(reinterpret_cast<const char*>(&value), sizeof(value));
		}

		template <typename T>
		bool read_raw(std::ifstream& stream, T& value)
		{
			return static_cast<bool>(stream.read(reinterpret_cast<char*>(&value), sizeof(value)));
		}
	}

	bdStats::bdStats(std::filesystem::path file)
		: file_(std::move(file))
	{
		load();
	}

	bool bdStats::handle(stream_connection& connection, lobby_session& session, task& t)
	{
		switch (t.id)
		{
		case write:
			write_stats(connection, session, t);
			return true;
		case remove:
			delete_stats(connection, session, t);
			return true;
		case read_by_entity_id:
			read_by_entity(connection, t);
			return true;
		case read_multiple_ids:
			read_multiple(connection, t);
			return true;
		case read_leaderboard_page:
			read_leaderboard(connection, t);
			return true;
		case read_around:
			read_around_rating(connection, t);
			return true;
		default:
			return false;
		}
	}

	bdStats::board& bdStats::get_board(const int32_t board_id)
	{
		return boards_[board_id];
	}

	void bdStats::sort(board& rows)
	{
		std::ranges::stable_sort(rows, [](const stats_row& a, const stats_row& b)
		{
			return a.rating > b.rating;
		});
	}

	size_t bdStats::find_entity(const board& rows, const uint64_t entity_id)
	{
		for (size_t i = 0; i < rows.size(); ++i)
		{
			if (rows[i].entity_id == entity_id)
			{
				return i;
			}
		}

		return rows.size();
	}

	// [0] [int32 board] [uint64 team] [uint64 rating] [6 x uint32] [int64 extra, online boards]
	void bdStats::write_stats(stream_connection& connection, const lobby_session& session, task& t)
	{
		int32_t board_id{};
		uint64_t team{};
		stats_row row{};

		auto ok = skip_leading_byte(t) && t.params.read_int32(board_id) && t.params.read_uint64(team) &&
			t.params.read_uint64(row.rating);
		for (auto& value : row.values)
		{
			ok = ok && read_value(t.params, value);
		}

		if (ok && t.params.peek_type() == bit_type::int64)
		{
			int64_t extra{};
			ok = t.params.read_int64(extra);
			row.extra = extra;
		}

		if (!ok)
		{
			console::warn("[bdStats] '%s': malformed write", session.username.c_str());
			send_task_reply(connection, t, 1);
			return;
		}

		row.entity_id = session.user_id;
		row.name = session.username;

		auto& rows = get_board(board_id);
		if (const auto at = find_entity(rows, row.entity_id); at < rows.size())
		{
			rows[at] = std::move(row);
		}
		else
		{
			rows.push_back(std::move(row));
		}

		sort(rows);
		save();

		const auto rank = find_entity(rows, session.user_id) + 1;
		console::info("[bdStats] '%s' wrote board %d: rating %llu, rank %zu of %zu", session.username.c_str(),
		              board_id, static_cast<unsigned long long>(rows[rank - 1].rating), rank, rows.size());

		send_task_reply(connection, t, no_error, {}, t.id);
	}

	// [byte] [int32 board] [uint64 team]
	void bdStats::delete_stats(stream_connection& connection, const lobby_session& session, task& t)
	{
		int32_t board_id{};
		uint64_t team{};
		if (!skip_leading_byte(t) || !t.params.read_int32(board_id) || !t.params.read_uint64(team))
		{
			send_task_reply(connection, t, 1);
			return;
		}

		auto& rows = get_board(board_id);
		if (const auto at = find_entity(rows, session.user_id); at < rows.size())
		{
			rows.erase(rows.begin() + static_cast<ptrdiff_t>(at));
			save();
			console::info("[bdStats] '%s' deleted their row of board %d", session.username.c_str(), board_id);
		}

		send_task_reply(connection, t, no_error, {}, t.id);
	}

	// [0] [int32 board] [uint64 entity]
	void bdStats::read_by_entity(stream_connection& connection, task& t)
	{
		int32_t board_id{};
		uint64_t entity_id{};
		if (!skip_leading_byte(t) || !t.params.read_int32(board_id) || !t.params.read_uint64(entity_id))
		{
			send_task_reply(connection, t, 1);
			return;
		}

		const auto& rows = get_board(board_id);
		std::vector<size_t> found{};
		if (const auto at = find_entity(rows, entity_id); at < rows.size())
		{
			found.push_back(at);
		}

		send_rows(connection, t, rows, found);
	}

	// [0] [int32 board] [uint32 count] [count x uint64 entity]
	void bdStats::read_multiple(stream_connection& connection, task& t)
	{
		int32_t board_id{};
		uint32_t count{};
		if (!skip_leading_byte(t) || !t.params.read_int32(board_id) || !t.params.read_uint32(count))
		{
			send_task_reply(connection, t, 1);
			return;
		}

		const auto& rows = get_board(board_id);
		std::vector<size_t> found{};
		for (uint32_t i = 0; i < count; ++i)
		{
			uint64_t entity_id{};
			if (!t.params.read_uint64(entity_id))
			{
				send_task_reply(connection, t, 1);
				return;
			}

			if (const auto at = find_entity(rows, entity_id); at < rows.size() && found.size() < max_rows)
			{
				found.push_back(at);
			}
		}

		send_rows(connection, t, rows, found);
	}

	// [0] [int32 board] [uint64 entity] [uint64 first rank] [int64 max results]: a page from the
	// first rank, or, with an entity, the page that has it in the middle.
	void bdStats::read_leaderboard(stream_connection& connection, task& t)
	{
		int32_t board_id{};
		uint64_t entity_id{}, first_rank{};
		int64_t max_results{};
		if (!skip_leading_byte(t) || !t.params.read_int32(board_id) || !t.params.read_uint64(entity_id) ||
			!t.params.read_uint64(first_rank) || !t.params.read_int64(max_results))
		{
			send_task_reply(connection, t, 1);
			return;
		}

		const auto& rows = get_board(board_id);
		const auto count = static_cast<size_t>(std::clamp<int64_t>(max_results, 0, max_rows));

		size_t first = first_rank > 0 ? static_cast<size_t>(first_rank - 1) : 0;
		if (entity_id)
		{
			const auto at = find_entity(rows, entity_id);
			first = at < rows.size() ? at - std::min(at, count / 2) : rows.size();
		}

		std::vector<size_t> page{};
		for (auto i = first; i < rows.size() && page.size() < count; ++i)
		{
			page.push_back(i);
		}

		send_rows(connection, t, rows, page);
	}

	// [0] [uint64 0] [int32 board] [int32 count] [uint32 user] [uint64 rating] [uint32 flag]: the
	// rows around where the rating would rank.
	void bdStats::read_around_rating(stream_connection& connection, task& t)
	{
		uint64_t unused{}, rating{};
		int32_t board_id{}, count{};
		uint32_t user{};
		if (!skip_leading_byte(t) || !t.params.read_uint64(unused) || !t.params.read_int32(board_id) ||
			!t.params.read_int32(count) || !read_value(t.params, user) || !t.params.read_uint64(rating))
		{
			console::warn("[bdStats] unexpected read-around request:\n%s", t.params.describe().c_str());
			send_empty_list_reply(connection, t);
			return;
		}

		const auto& rows = get_board(board_id);
		const auto wanted = static_cast<size_t>(std::clamp<int32_t>(count, 1, max_rows));

		size_t position = 0;
		while (position < rows.size() && rows[position].rating > rating)
		{
			++position;
		}

		const auto first = position - std::min(position, wanted / 2);
		std::vector<size_t> page{};
		for (auto i = first; i < rows.size() && page.size() < wanted; ++i)
		{
			page.push_back(i);
		}

		send_rows(connection, t, rows, page);
	}

	// [uint32 rows] [uint32 board size] then per row: [uint64 entity] [uint64 rating] [uint64 rank]
	// [string name] [6 x int32] [int64 extra, online boards]
	void bdStats::send_rows(stream_connection& connection, const task& t, const board& rows,
	                        const std::vector<size_t>& indices) const
	{
		send_task_reply(connection, t, no_error, [&](bit_buffer& reply)
		{
			reply.write_uint32(static_cast<uint32_t>(indices.size()));
			reply.write_uint32(static_cast<uint32_t>(rows.size()));

			for (const auto index : indices)
			{
				const auto& row = rows[index];
				reply.write_uint64(row.entity_id);
				reply.write_uint64(row.rating);
				reply.write_uint64(index + 1);
				reply.write_string(row.name);

				for (const auto value : row.values)
				{
					reply.write_int32(static_cast<int32_t>(value));
				}

				if (row.extra)
				{
					reply.write_int64(*row.extra);
				}
			}
		}, t.id);
	}

	void bdStats::load()
	{
		std::ifstream stream(file_, std::ios::binary);
		if (!stream)
		{
			return;
		}

		uint32_t magic{}, version{}, board_count{};
		if (!read_raw(stream, magic) || magic != file_magic || !read_raw(stream, version) || version != file_version ||
			!read_raw(stream, board_count))
		{
			console::warn("Ignoring unreadable stats file %s", file_.string().c_str());
			return;
		}

		size_t total = 0;
		for (uint32_t b = 0; b < board_count; ++b)
		{
			int32_t board_id{};
			uint32_t row_count{};
			if (!read_raw(stream, board_id) || !read_raw(stream, row_count))
			{
				break;
			}

			auto& rows = boards_[board_id];
			for (uint32_t r = 0; r < row_count; ++r)
			{
				stats_row row{};
				uint8_t name_length{}, has_extra{};
				int64_t extra{};
				if (!read_raw(stream, row.entity_id) || !read_raw(stream, row.rating) || !read_raw(stream, row.values) ||
					!read_raw(stream, has_extra) || !read_raw(stream, extra) || !read_raw(stream, name_length))
				{
					break;
				}

				row.name.resize(name_length);
				if (!stream.read(row.name.data(), name_length))
				{
					break;
				}

				if (has_extra)
				{
					row.extra = extra;
				}

				rows.push_back(std::move(row));
				++total;
			}

			sort(rows);
		}

		console::info("Loaded %zu leaderboard rows on %zu boards", total, boards_.size());
	}

	void bdStats::save() const
	{
		std::error_code ec{};
		std::filesystem::create_directories(file_.parent_path(), ec);

		const auto temporary = file_.string() + ".tmp";
		{
			std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
			write_raw(stream, file_magic);
			write_raw(stream, file_version);
			write_raw(stream, static_cast<uint32_t>(boards_.size()));

			for (const auto& [board_id, rows] : boards_)
			{
				write_raw(stream, board_id);
				write_raw(stream, static_cast<uint32_t>(rows.size()));

				for (const auto& row : rows)
				{
					write_raw(stream, row.entity_id);
					write_raw(stream, row.rating);
					write_raw(stream, row.values);
					write_raw(stream, static_cast<uint8_t>(row.extra.has_value()));
					write_raw(stream, row.extra.value_or(0));

					const auto length = static_cast<uint8_t>(std::min<size_t>(row.name.size(), 255));
					write_raw(stream, length);
					stream.write(row.name.data(), length);
				}
			}
		}

		std::filesystem::rename(temporary, file_, ec);
		if (ec)
		{
			console::error("Unable to save %s: %s", file_.string().c_str(), ec.message().c_str());
		}
	}
}
