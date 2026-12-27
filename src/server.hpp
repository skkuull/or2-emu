#pragma once

#include <network/socket.hpp>

#include <demonware/account_store.hpp>
#include <demonware/auth_service.hpp>
#include <demonware/lobby_service.hpp>
#include <demonware/stun_service.hpp>

struct server_options
{
	std::string bind{"0.0.0.0"};
	uint16_t port{3074};
	// The STUN different-port test answers from here (not 3075: a game on the same PC binds it).
	uint16_t secondary_port{3076};
	// The address clients reach this server at (told to them for the different-IP tests); empty: unknown.
	std::string public_ip{};
	std::filesystem::path data{"data"};
};

// The Demonware services of the game on one host: auth and lobby share the TCP port (told apart
// by the first message), STUN and NAT traversal use the UDP port of the same number.
class server
{
public:
	explicit server(server_options options);

	void run();
	void stop();

private:
	enum class client_kind
	{
		unknown,
		auth,
		lobby,
	};

	struct client
	{
		std::unique_ptr<demonware::stream_connection> connection{};
		client_kind kind{client_kind::unknown};
		std::optional<demonware::lobby_session> session{};
	};

	server_options options_;
	network::tcp_listener listener_{};
	network::udp_socket udp_{};
	network::udp_socket udp_secondary_{};
	std::vector<client> clients_{};
	std::atomic_bool stopped_{false};

	demonware::account_store accounts_;
	demonware::auth_service auth_;
	demonware::lobby_service lobby_{};
	std::unique_ptr<demonware::stun_service> stun_{};

	void accept_clients();
	void service_client(client& c);
	void dispatch(client& c, const demonware::message& msg);
	void receive_udp();
};
