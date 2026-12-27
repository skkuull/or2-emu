#include <std_include.hpp>

#include "server.hpp"
#include "console.hpp"

#include <demonware/services/bdMatchMaking.hpp>
#include <demonware/services/bdProfiles.hpp>
#include <demonware/services/bdFriends.hpp>
#include <demonware/services/bdMessaging.hpp>
#include <demonware/services/bdStats.hpp>
#include <demonware/services/bdStorage.hpp>

server::server(server_options options)
	: options_(std::move(options)),
	  accounts_(options_.data / "accounts.bin"),
	  auth_(accounts_)
{
	lobby_.register_service(std::make_unique<demonware::bdMatchMaking>());
	lobby_.register_service(std::make_unique<demonware::bdProfiles>());
	lobby_.register_service(std::make_unique<demonware::bdFriends>());
	lobby_.register_service(std::make_unique<demonware::bdMessaging>());
	lobby_.register_service(std::make_unique<demonware::bdStats>(options_.data / "stats.bin"));
	lobby_.register_service(std::make_unique<demonware::bdStorage>(options_.data / "storage"));

	const network::address bind_address(options_.bind, options_.port);

	if (!listener_.listen(bind_address))
	{
		throw std::runtime_error("Unable to listen on TCP " + bind_address.to_string());
	}

	if (!udp_.bind(bind_address))
	{
		throw std::runtime_error("Unable to bind UDP " + bind_address.to_string());
	}

	network::address secondary_address(options_.bind, options_.secondary_port);
	if (!udp_secondary_.bind(secondary_address))
	{
		throw std::runtime_error("Unable to bind UDP " + secondary_address.to_string());
	}

	const auto public_ip = options_.public_ip.empty() ? 0u : network::address(options_.public_ip, 0).get_ipv4();
	stun_ = std::make_unique<demonware::stun_service>(udp_, udp_secondary_, public_ip, options_.port);

	console::info("Listening on TCP and UDP %s (STUN secondary port %u)", bind_address.to_string().c_str(),
	              options_.secondary_port);
}

void server::run()
{
	while (!stopped_)
	{
		fd_set read_set, write_set;
		FD_ZERO(&read_set);
		FD_ZERO(&write_set);

		auto highest = std::max(listener_.get_handle(), udp_.get_handle());
		FD_SET(listener_.get_handle(), &read_set);
		FD_SET(udp_.get_handle(), &read_set);

		for (const auto& c : clients_)
		{
			const auto handle = c.connection->get_socket().get_handle();
			FD_SET(handle, &read_set);
			if (c.connection->get_socket().wants_write())
			{
				FD_SET(handle, &write_set);
			}

			highest = std::max(highest, handle);
		}

		timeval timeout{0, 100'000};
		const auto ready = select(static_cast<int>(highest + 1), &read_set, &write_set, nullptr, &timeout);
		if (ready < 0)
		{
			continue;
		}

		if (FD_ISSET(listener_.get_handle(), &read_set))
		{
			accept_clients();
		}

		if (FD_ISSET(udp_.get_handle(), &read_set))
		{
			receive_udp();
		}

		for (auto& c : clients_)
		{
			auto& socket = c.connection->get_socket();
			if (FD_ISSET(socket.get_handle(), &write_set))
			{
				socket.flush();
			}

			if (FD_ISSET(socket.get_handle(), &read_set))
			{
				socket.receive();
				service_client(c);
			}
		}

		std::erase_if(clients_, [this](const client& c)
		{
			if (!c.connection->get_socket().is_closed())
			{
				return false;
			}

			if (c.session)
			{
				lobby_.on_disconnect(*c.session);
			}

			console::info("%s disconnected", c.connection->get_remote().to_string().c_str());
			return true;
		});
	}
}

void server::stop()
{
	stopped_ = true;
}

void server::accept_clients()
{
	while (auto connection = listener_.accept())
	{
		console::info("%s connected", connection->get_remote().to_string().c_str());

		client c{};
		c.connection = std::make_unique<demonware::stream_connection>(std::move(connection));
		clients_.emplace_back(std::move(c));
	}
}

void server::service_client(client& c)
{
	std::optional<demonware::message> msg{};
	while (!c.connection->get_socket().is_closed())
	{
		if (!c.connection->receive(msg))
		{
			c.connection->get_socket().close();
			break;
		}

		if (!msg)
		{
			break;
		}

		dispatch(c, *msg);
	}
}

void server::dispatch(client& c, const demonware::message& msg)
{
	if (c.kind == client_kind::unknown)
	{
		// Auth requests are the even message types; the lobby opens with the auth service hello.
		c.kind = msg.type == demonware::auth_service_id ? client_kind::lobby : client_kind::auth;
	}

	if (c.kind == client_kind::auth)
	{
		auth_.handle(*c.connection, msg);
		return;
	}

	if (!lobby_.handle(*c.connection, c.session, msg))
	{
		c.connection->get_socket().close();
	}
}

void server::receive_udp()
{
	network::address source{};
	std::string data{};

	while (udp_.receive(source, data))
	{
		stun_->handle(source, data);
	}
}
