#include <std_include.hpp>

#include "lobby_service.hpp"
#include "auth_service.hpp"

#include <console.hpp>
#include <utils/string.hpp>

namespace demonware
{
	void lobby_service::register_service(std::unique_ptr<service> handler)
	{
		const auto id = handler->get_id();
		services_[id] = std::move(handler);
	}

	void send_task_reply(stream_connection& connection, const task& t, const uint32_t error,
	                     const std::function<void(bit_buffer&)>& results, const uint8_t result_kind)
	{
		auto reply = bit_buffer::for_writing(true);
		reply.write_uint8(t.slot);
		reply.write_uint8(t.sequence);
		reply.write_uint32(error);

		if (error == no_error)
		{
			reply.write_uint8(result_kind);
			if (results)
			{
				results(reply);
			}
		}

		connection.send(task_reply, reply.get_data(), true);
	}

	void lobby_service::on_disconnect(const lobby_session& session)
	{
		for (const auto& [id, handler] : services_)
		{
			handler->on_disconnect(session);
		}
	}

	void send_empty_list_reply(stream_connection& connection, const task& t)
	{
		send_task_reply(connection, t, no_error, [](bit_buffer& reply)
		{
			reply.write_uint32(0);
		}, result_list);
	}

	bool lobby_service::handle(stream_connection& connection, std::optional<lobby_session>& session, const message& msg)
	{
		if (!session)
		{
			return handle_hello(connection, session, msg);
		}

		const auto remote = connection.get_remote().to_string();

		console::debug("[lobby] %s: service %u message (%zu bytes): %s", remote.c_str(), msg.type, msg.payload.size(),
		               utils::string::dump_hex(msg.payload, 96).c_str());

		task t{};
		t.service = msg.type;
		t.params = bit_buffer(msg.payload);

		if (!t.params.read_uint8(t.slot) || !t.params.read_uint8(t.sequence) || !t.params.read_uint8(t.id))
		{
			console::warn("[lobby] %s: message type %u is not a task: %s", remote.c_str(), msg.type,
			              utils::string::dump_hex(msg.payload, 64).c_str());
			return true;
		}

		const auto entry = services_.find(t.service);
		const auto* name = entry != services_.end() ? entry->second->get_name() : "unknown service";

		if (entry != services_.end())
		{
			auto params = t.params;
			task handled = t;
			handled.params = std::move(params);
			if (entry->second->handle(connection, *session, handled))
			{
				return true;
			}
		}

		// Unknown tasks succeed with an empty result list (kind 7, count 0): a client reading one
		// result would otherwise fail on the missing data. The next one then shows in the log.
		console::warn("[lobby] %s: %s (%u) task %u unhandled, answered with no results. Parameters:\n%s",
		              remote.c_str(), name, t.service, t.id, t.params.describe().c_str());
		send_empty_list_reply(connection, t);
		return true;
	}

	bool lobby_service::handle_hello(stream_connection& connection, std::optional<lobby_session>& session,
	                                 const message& msg)
	{
		const auto remote = connection.get_remote().to_string();

		if (msg.type != auth_service_id)
		{
			console::warn("[lobby] %s: expected the auth hello, got type %u: %s", remote.c_str(), msg.type,
			              utils::string::dump_hex(msg.payload, 64).c_str());
			return false;
		}

		bit_buffer hello(msg.payload);
		uint32_t title_id{}, iv_seed{};
		std::string sealed(ticket_size, '\0');

		if (!hello.read_uint32(title_id) || !hello.read_uint32(iv_seed) ||
			!hello.read_bits(sealed.data(), ticket_size * 8))
		{
			console::warn("[lobby] %s: malformed auth hello: %s", remote.c_str(),
			              utils::string::dump_hex(msg.payload, 64).c_str());
			return false;
		}

		const auto ticket = open_lobby_ticket(sealed, iv_seed);
		if (!ticket)
		{
			console::warn("[lobby] %s: ticket not issued by this server", remote.c_str());
			return false;
		}

		connection.set_session_key(ticket->key);

		lobby_session s{};
		s.user_id = ticket->user_id;
		s.username = ticket->username;
		s.title_id = title_id;
		s.connection_id = next_connection_id_++;
		session = s;

		console::info("[lobby] %s: '%s' connected (title 0x%X, connection %llu)", remote.c_str(), s.username.c_str(),
		              title_id, static_cast<unsigned long long>(s.connection_id));
		return true;
	}
}
