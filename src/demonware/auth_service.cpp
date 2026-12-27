#include <std_include.hpp>

#include "auth_service.hpp"

#include <console.hpp>
#include <utils/cryptography.hpp>
#include <utils/string.hpp>

namespace demonware
{
	namespace
	{
		constexpr uint32_t auth_no_error = 700;
		constexpr uint32_t auth_bad_request = 701;
		constexpr uint32_t auth_bad_account = 704;
		constexpr uint32_t auth_username_exists = 707;
		constexpr uint32_t auth_username_illegal = 708;

		constexpr uint32_t ticket_lifetime = 60 * 60 * 24;

		// The license key of a title without license codes.
		constexpr session_key magic_license_key = {
			0xDE, 0xAD, 0xBE, 0xEF, 0xDE, 0xAD, 0xBE, 0xEF,
			0xDE, 0xAD, 0xBE, 0xEF, 0xDE, 0xAD, 0xBE, 0xEF,
		};

		const session_key& get_server_key()
		{
			static const auto key = []
			{
				session_key k{};
				utils::cryptography::random::get_data(k.data(), k.size());
				return k;
			}();

			return key;
		}

		// [type] then a type-checked bit buffer led by the error code.
		bit_buffer make_reply(const uint32_t error)
		{
			auto reply = bit_buffer::for_writing(true);
			reply.write_uint32(error);
			return reply;
		}

		void send_reply(stream_connection& connection, const uint8_t type, const bit_buffer& reply)
		{
			connection.send(type, reply.get_data(), false);
		}

		void send_error(stream_connection& connection, const uint8_t type, const uint32_t error)
		{
			send_reply(connection, type, make_reply(error));
		}

		bool read_raw(bit_buffer& buffer, std::string& out, const size_t size)
		{
			out.resize(size);
			return buffer.read_bits(out.data(), size * 8);
		}
	}

	std::string seal_lobby_ticket(const auth_ticket& ticket, const uint32_t iv_seed)
	{
		const auto iv = get_initial_vector(iv_seed);
		return utils::cryptography::des3::encrypt(ticket.serialize(), iv, get_server_key());
	}

	std::optional<auth_ticket> open_lobby_ticket(const std::string_view sealed, const uint32_t iv_seed)
	{
		if (sealed.size() != ticket_size)
		{
			return {};
		}

		const auto iv = get_initial_vector(iv_seed);
		const auto plain = utils::cryptography::des3::decrypt(sealed, iv, get_server_key());

		uint32_t magic{};
		std::memcpy(&magic, plain.data(), sizeof(magic));
		if (magic != magic_number)
		{
			return {};
		}

		auth_ticket ticket{};
		size_t offset = 4;
		const auto take = [&](auto& value)
		{
			std::memcpy(&value, plain.data() + offset, sizeof(value));
			offset += sizeof(value);
		};

		take(ticket.ticket_type);
		take(ticket.title_id);
		take(ticket.time_issued);
		take(ticket.time_expires);
		take(ticket.license_id);
		take(ticket.user_id);
		ticket.username = std::string(plain.c_str() + offset);
		offset += max_username_length;
		std::memcpy(ticket.key.data(), plain.data() + offset, key_size);

		return ticket;
	}

	auth_service::auth_service(account_store& accounts)
		: accounts_(accounts)
	{
	}

	void auth_service::handle(stream_connection& connection, const message& msg)
	{
		bit_buffer request(msg.payload);
		const auto remote = connection.get_remote().to_string();

		switch (msg.type)
		{
		case create_account_request:
			create_account(connection, request);
			return;
		case account_for_mmp_request:
			account_for_mmp(connection, request, account_for_mmp_reply);
			return;
		default:
			console::warn("[auth] %s: unhandled request %u (%zu bytes): %s", remote.c_str(), msg.type,
			              msg.payload.size(), utils::string::dump_hex(msg.payload, 64).c_str());
			send_error(connection, static_cast<uint8_t>(msg.type + 1), auth_bad_request);
		}
	}

	void auth_service::create_account(stream_connection& connection, bit_buffer& request)
	{
		uint32_t iv_seed{}, title_id{};
		std::string plain, cipher;

		if (!request.read_uint32(iv_seed) || !request.read_uint32(title_id) || !read_raw(request, plain, 8) ||
			!read_raw(request, cipher, 96))
		{
			console::warn("[auth] %s: malformed create account request", connection.get_remote().to_string().c_str());
			send_error(connection, create_account_reply, auth_bad_request);
			return;
		}

		uint64_t license_id{};
		std::memcpy(&license_id, plain.data(), sizeof(license_id));

		// Titles without license codes encrypt with the magic license key.
		const auto iv = get_initial_vector(iv_seed);
		const auto decrypted = utils::cryptography::des3::decrypt(cipher, iv, magic_license_key);

		uint32_t magic{};
		std::memcpy(&magic, decrypted.data(), sizeof(magic));
		if (magic != magic_number)
		{
			console::warn("[auth] %s: create account with an unknown license key (license id 0x%llX)",
			              connection.get_remote().to_string().c_str(), static_cast<unsigned long long>(license_id));
			send_error(connection, create_account_reply, auth_bad_request);
			return;
		}

		account acc{};
		acc.username = std::string(decrypted.c_str() + 4, strnlen(decrypted.c_str() + 4, max_username_length));
		std::memcpy(acc.user_key.data(), decrypted.data() + 4 + max_username_length, key_size);
		acc.user_id = get_user_id(acc.username);
		acc.license_id = license_id;

		if (acc.username.empty())
		{
			send_error(connection, create_account_reply, auth_username_illegal);
			return;
		}

		if (!accounts_.create(acc))
		{
			console::info("[auth] %s: name '%s' is taken", connection.get_remote().to_string().c_str(),
			              acc.username.c_str());
			send_error(connection, create_account_reply, auth_username_exists);
			return;
		}

		console::info("[auth] %s: created account '%s' (title 0x%X)", connection.get_remote().to_string().c_str(),
		              acc.username.c_str(), title_id);
		send_error(connection, create_account_reply, auth_no_error);
	}

	void auth_service::account_for_mmp(stream_connection& connection, bit_buffer& request, const uint8_t reply_type)
	{
		uint32_t iv_seed{}, title_id{};
		std::string plain;

		if (!request.read_uint32(iv_seed) || !request.read_uint32(title_id) || !read_raw(request, plain, 8))
		{
			console::warn("[auth] %s: malformed login request", connection.get_remote().to_string().c_str());
			send_error(connection, reply_type, auth_bad_request);
			return;
		}

		uint64_t user_id{};
		std::memcpy(&user_id, plain.data(), sizeof(user_id));

		const auto acc = accounts_.find(user_id);
		if (!acc)
		{
			console::info("[auth] %s: login for unknown user 0x%016llX", connection.get_remote().to_string().c_str(),
			              static_cast<unsigned long long>(user_id));
			send_error(connection, reply_type, auth_bad_account);
			return;
		}

		auth_ticket ticket{};
		ticket.ticket_type = auth_ticket::user_to_service;
		ticket.title_id = title_id;
		ticket.time_issued = static_cast<uint32_t>(std::time(nullptr));
		ticket.time_expires = ticket.time_issued + ticket_lifetime;
		ticket.license_id = acc->license_id;
		ticket.user_id = acc->user_id;
		ticket.username = acc->username;
		utils::cryptography::random::get_data(ticket.key.data(), ticket.key.size());

		const auto reply_seed = utils::cryptography::random::get_integer();
		const auto iv = get_initial_vector(reply_seed);
		const auto client_part = utils::cryptography::des3::encrypt(ticket.serialize(), iv, acc->user_key);
		const auto lobby_part = seal_lobby_ticket(ticket, reply_seed);

		auto reply = make_reply(auth_no_error);
		reply.write_uint32(reply_seed);
		reply.write_bits(client_part.data(), client_part.size() * 8);
		reply.write_bits(lobby_part.data(), lobby_part.size() * 8);

		console::info("[auth] %s: '%s' logged in (title 0x%X)", connection.get_remote().to_string().c_str(),
		              acc->username.c_str(), title_id);
		send_reply(connection, reply_type, reply);
	}
}
