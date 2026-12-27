#include <std_include.hpp>

#include "bdMatchMaking.hpp"

#include <console.hpp>
#include <utils/cryptography.hpp>
#include <utils/string.hpp>

namespace demonware
{
	namespace
	{
		enum task_id : uint8_t
		{
			create = 1,
			update = 2,
			remove = 3,
			get_by_id = 4,
			find = 5,
		};

		constexpr size_t session_id_size = 8;
		constexpr size_t session_key_size = 16;
		// The most sessions one search returns, whatever the client asks for.
		constexpr size_t max_results = 50;
		// A search parameter the player left at "any".
		constexpr int32_t any_value = 0x7FFFFFFF;
		// Names are read back into 16-character fields.
		constexpr size_t max_name_length = 16;

		std::string random_bytes(const size_t size)
		{
			std::string data(size, '\0');
			utils::cryptography::random::get_data(data.data(), data.size());
			return data;
		}

		// Requests start with a byte (0 in every request seen) before their parameters.
		bool skip_leading_byte(task& t)
		{
			uint8_t unused{};
			return t.params.read_uint8(unused);
		}

		bool read_session_id(task& t, std::string& id)
		{
			return skip_leading_byte(t) && t.params.read_blob(id) && id.size() == session_id_size;
		}

		std::string describe_id(const std::string& id)
		{
			return utils::string::dump_hex(id, session_id_size);
		}
	}

	bool session_description::deserialize(bit_buffer& buffer)
	{
		if (!buffer.read_blob(addresses) || !buffer.read_blob(id) || !buffer.read_blob(key))
		{
			return false;
		}

		for (auto& value : header)
		{
			if (!buffer.read_int32(value))
			{
				return false;
			}
		}

		if (!buffer.read_string(host_name, max_name_length) || !buffer.read_string(name, max_name_length))
		{
			return false;
		}

		for (auto& value : values)
		{
			if (!buffer.read_int32(value))
			{
				return false;
			}
		}

		return true;
	}

	void session_description::serialize(bit_buffer& buffer) const
	{
		buffer.write_blob(addresses);
		buffer.write_blob(id);
		buffer.write_blob(key);

		for (const auto value : header)
		{
			buffer.write_int32(value);
		}

		buffer.write_string(host_name);
		buffer.write_string(name);

		for (const auto value : values)
		{
			buffer.write_int32(value);
		}
	}

	bool bdMatchMaking::handle(stream_connection& connection, lobby_session& session, task& t)
	{
		switch (t.id)
		{
		case create:
			create_session(connection, session, t);
			return true;
		case update:
			update_session(connection, session, t);
			return true;
		case get_by_id:
			get_session(connection, t);
			return true;
		case remove:
			delete_session(connection, session, t);
			return true;
		case find:
			find_sessions(connection, session, t);
			return true;
		default:
			return false;
		}
	}

	void bdMatchMaking::on_disconnect(const lobby_session& session)
	{
		const auto removed = std::erase_if(sessions_, [&](const auto& entry)
		{
			return entry.second.owner == session.connection_id;
		});

		if (removed)
		{
			console::info("[bdMatchMaking] '%s' left: %zu session(s) closed", session.username.c_str(), removed);
		}
	}

	std::string bdMatchMaking::make_session_id() const
	{
		while (true)
		{
			auto id = random_bytes(session_id_size);
			if (!sessions_.contains(id) && id != std::string(session_id_size, '\0'))
			{
				return id;
			}
		}
	}

	void bdMatchMaking::create_session(stream_connection& connection, const lobby_session& session, task& t)
	{
		hosted_session hosted{};
		if (!skip_leading_byte(t) || !hosted.description.deserialize(t.params))
		{
			console::warn("[bdMatchMaking] '%s': malformed create request", session.username.c_str());
			send_task_reply(connection, t, 1);
			return;
		}

		hosted.owner = session.connection_id;
		hosted.owner_name = session.username;
		hosted.description.id = make_session_id();
		hosted.description.key = random_bytes(session_key_size);

		const auto id = hosted.description.id;
		const auto key = hosted.description.key;
		sessions_[id] = std::move(hosted);

		console::info("[bdMatchMaking] '%s' hosts session %s (%zu open)", session.username.c_str(),
		              describe_id(id).c_str(), sessions_.size());

		send_task_reply(connection, t, no_error, [&](bit_buffer& reply)
		{
			reply.write_uint32(1);
			reply.write_blob(id);
			reply.write_blob(key);
		}, result_single);
	}

	void bdMatchMaking::update_session(stream_connection& connection, const lobby_session& session, task& t)
	{
		session_description description{};
		if (!skip_leading_byte(t) || !description.deserialize(t.params))
		{
			console::warn("[bdMatchMaking] '%s': malformed update request", session.username.c_str());
			send_task_reply(connection, t, 1);
			return;
		}

		const auto entry = sessions_.find(description.id);
		if (entry == sessions_.end() || entry->second.owner != session.connection_id)
		{
			console::warn("[bdMatchMaking] '%s': update of unknown session %s", session.username.c_str(),
			              describe_id(description.id).c_str());
			send_empty_list_reply(connection, t);
			return;
		}

		// The key stays the one the server gave out.
		description.key = entry->second.description.key;
		entry->second.description = std::move(description);

		console::debug("[bdMatchMaking] '%s' updated session %s", session.username.c_str(),
		               describe_id(entry->first).c_str());
		send_empty_list_reply(connection, t);
	}

	void bdMatchMaking::get_session(stream_connection& connection, task& t)
	{
		std::string id{};
		if (!read_session_id(t, id))
		{
			send_task_reply(connection, t, 1);
			return;
		}

		const auto entry = sessions_.find(id);
		send_task_reply(connection, t, no_error, [&](bit_buffer& reply)
		{
			if (entry == sessions_.end())
			{
				reply.write_uint32(0);
				return;
			}

			reply.write_uint32(1);
			entry->second.description.serialize(reply);
		}, result_single);
	}

	void bdMatchMaking::delete_session(stream_connection& connection, const lobby_session& session, task& t)
	{
		std::string id{};
		if (!read_session_id(t, id))
		{
			send_task_reply(connection, t, 1);
			return;
		}

		const auto entry = sessions_.find(id);
		if (entry != sessions_.end() && entry->second.owner == session.connection_id)
		{
			sessions_.erase(entry);
			console::info("[bdMatchMaking] '%s' closed session %s (%zu open)", session.username.c_str(),
			              describe_id(id).c_str(), sessions_.size());
		}

		send_empty_list_reply(connection, t);
	}

	// [byte] [int32 query ID] [int32 most results] [13 x int32 search parameters]
	void bdMatchMaking::find_sessions(stream_connection& connection, const lobby_session& session, task& t)
	{
		int32_t query_id{}, wanted{};
		std::array<int32_t, 13> parameters{};
		if (!skip_leading_byte(t) || !t.params.read_int32(query_id) || !t.params.read_int32(wanted) ||
			!std::ranges::all_of(parameters, [&](int32_t& value) { return t.params.read_int32(value); }))
		{
			console::warn("[bdMatchMaking] '%s': malformed search", session.username.c_str());
			send_task_reply(connection, t, 1);
			return;
		}

		// The search parameters are not applied yet: what each one matches against is up to the
		// game's query, which only the original servers had. Every open session of another player
		// is returned, and the game sorts out what it shows.
		std::string chosen{};
		for (size_t i = 0; i < parameters.size(); ++i)
		{
			if (parameters[i] != any_value)
			{
				char text[32]{};
				std::snprintf(text, sizeof(text), " [%zu]=%d", i, parameters[i]);
				chosen += text;
			}
		}

		const auto limit = std::min(max_results, static_cast<size_t>(std::max(wanted, 0)));

		std::vector<const session_description*> found{};
		for (const auto& [id, hosted] : sessions_)
		{
			if (found.size() >= limit)
			{
				break;
			}

			if (hosted.owner != session.connection_id)
			{
				found.push_back(&hosted.description);
			}
		}

		console::info("[bdMatchMaking] '%s' searched (query %d, up to %d%s%s): %zu session(s) found",
		              session.username.c_str(), query_id, wanted, chosen.empty() ? "" : ", set:", chosen.c_str(),
		              found.size());

		send_task_reply(connection, t, no_error, [&](bit_buffer& reply)
		{
			reply.write_uint32(static_cast<uint32_t>(found.size()));
			for (const auto* description : found)
			{
				description->serialize(reply);
			}
		}, result_single);
	}
}
