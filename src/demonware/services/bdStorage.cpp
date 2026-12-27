#include <std_include.hpp>

#include "bdStorage.hpp"

#include <console.hpp>
#include <utils/cryptography.hpp>

namespace demonware
{
	namespace
	{
		enum task_id : uint8_t
		{
			upload = 1,
			remove = 4,
		};

		constexpr size_t max_file_name_length = 0x80;
		// The game's save blob is well below this.
		constexpr size_t max_file_size = 0x10000;

		// A file's ID: the first 8 bytes of Tiger(owner, name), the same on every server run.
		uint64_t get_file_id(const uint64_t owner, const std::string& name)
		{
			std::string key(reinterpret_cast<const char*>(&owner), sizeof(owner));
			key += name;

			const auto hash = utils::cryptography::tiger::compute(key);
			uint64_t id{};
			std::memcpy(&id, hash.data(), sizeof(id));
			return id;
		}

		// File names come from clients: letters, digits, '_', '-' and '.' only.
		bool is_safe_name(const std::string& name)
		{
			return !name.empty() && name != "." && name != ".." && std::ranges::all_of(name, [](const char c)
			{
				return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '.';
			});
		}
	}

	bdStorage::bdStorage(std::filesystem::path folder)
		: folder_(std::move(folder))
	{
	}

	bool bdStorage::handle(stream_connection& connection, lobby_session& session, task& t)
	{
		switch (t.id)
		{
		case upload:
			upload_file(connection, session, t);
			return true;
		case remove:
			remove_file(connection, session, t);
			return true;
		default:
			return false;
		}
	}

	std::filesystem::path bdStorage::get_folder(const uint64_t owner) const
	{
		char owner_text[17]{};
		std::snprintf(owner_text, sizeof(owner_text), "%016llX", static_cast<unsigned long long>(owner));
		return folder_ / owner_text;
	}

	std::filesystem::path bdStorage::get_path(const uint64_t owner, const std::string& name) const
	{
		return get_folder(owner) / name;
	}

	// [byte] [bool publisher-owned] [string name] [bool private] [blob data]
	void bdStorage::upload_file(stream_connection& connection, const lobby_session& session, task& t) const
	{
		uint8_t unused{};
		bool publisher{}, is_private{};
		std::string name{}, data{};

		if (!t.params.read_uint8(unused) || !t.params.read_bool(publisher) ||
			!t.params.read_string(name, max_file_name_length) || !t.params.read_bool(is_private) ||
			!t.params.read_blob(data))
		{
			console::warn("[bdStorage] '%s': malformed upload", session.username.c_str());
			send_task_reply(connection, t, 1);
			return;
		}

		if (!is_safe_name(name) || data.size() > max_file_size)
		{
			console::warn("[bdStorage] '%s': refused file '%s' (%zu bytes)", session.username.c_str(), name.c_str(),
			              data.size());
			send_task_reply(connection, t, 1);
			return;
		}

		const auto path = get_path(session.user_id, name);
		std::error_code ec{};
		std::filesystem::create_directories(path.parent_path(), ec);

		std::ofstream stream(path, std::ios::binary | std::ios::trunc);
		stream.write(data.data(), static_cast<std::streamsize>(data.size()));
		if (!stream)
		{
			console::error("[bdStorage] unable to write %s", path.string().c_str());
			send_task_reply(connection, t, 1);
			return;
		}

		const auto file_id = get_file_id(session.user_id, name);
		console::info("[bdStorage] '%s' uploaded '%s' (%zu bytes)", session.username.c_str(), name.c_str(),
		              data.size());

		send_task_reply(connection, t, no_error, [&](bit_buffer& reply)
		{
			reply.write_uint64(file_id);
		}, t.id);
	}

	// [byte] [uint64 file ID]. Only the player's own files; a file that is already gone is not an error.
	void bdStorage::remove_file(stream_connection& connection, const lobby_session& session, task& t) const
	{
		uint8_t unused{};
		uint64_t file_id{};
		if (!t.params.read_uint8(unused) || !t.params.read_uint64(file_id))
		{
			console::warn("[bdStorage] '%s': malformed remove", session.username.c_str());
			send_task_reply(connection, t, 1);
			return;
		}

		std::error_code ec{};
		for (const auto& entry : std::filesystem::directory_iterator(get_folder(session.user_id), ec))
		{
			const auto name = entry.path().filename().string();
			if (!entry.is_regular_file(ec) || get_file_id(session.user_id, name) != file_id)
			{
				continue;
			}

			std::filesystem::remove(entry.path(), ec);
			console::info("[bdStorage] '%s' removed '%s'", session.username.c_str(), name.c_str());
			break;
		}

		send_empty_list_reply(connection, t);
	}
}
