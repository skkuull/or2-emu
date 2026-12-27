#pragma once

#include <network/socket.hpp>

namespace demonware
{
	// outrun2.stun.<region>.demonware.net (UDP): the client's public address (IP discovery) and
	// its NAT type (NAT type discovery). The tests that need a second server IP go unanswered on
	// a single-address host: clients then rate their NAT moderate or strict, never open.
	class stun_service
	{
	public:
		// `secondary` answers the different-port test; `public_ip` (network order, 0 when unknown)
		// is the address clients are told to use for the different-IP tests.
		stun_service(const network::udp_socket& primary, const network::udp_socket& secondary, uint32_t public_ip,
		             uint16_t port);

		void handle(const network::address& source, const std::string& data) const;

	private:
		const network::udp_socket& primary_;
		const network::udp_socket& secondary_;
		uint32_t public_ip_{};
		uint16_t port_{};

		void handle_ip_discovery(const network::address& source, uint16_t version) const;
		void handle_nat_discovery(const network::address& source, uint16_t version, uint8_t request) const;
	};
}
