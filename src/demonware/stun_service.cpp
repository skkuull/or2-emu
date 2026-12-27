#include <std_include.hpp>

#include "stun_service.hpp"

#include <console.hpp>
#include <utils/string.hpp>

namespace demonware
{
	namespace
	{
		constexpr uint8_t nat_traversal_keep_alive = 14;
		constexpr uint8_t nat_binding_request = 20;
		constexpr uint8_t nat_binding_response = 21;
		constexpr uint8_t ip_discovery_request = 30;
		constexpr uint8_t ip_discovery_reply = 31;

		enum nat_request : uint8_t
		{
			same_address = 0,
			different_port = 1,
			different_ip = 2,
			different_port_ip = 3,
		};

		class packet_writer
		{
		public:
			template <typename T>
			void write(const T& value)
			{
				data_.append(reinterpret_cast<const char*>(&value), sizeof(value));
			}

			void pad(const size_t count)
			{
				data_.append(count, '\0');
			}

			// bdAddr: the IPv4 address as in memory (network order), then the port in host order.
			void write_address(const uint32_t ip, const uint16_t port)
			{
				write(ip);
				write(port);
			}

			[[nodiscard]] const std::string& data() const
			{
				return data_;
			}

		private:
			std::string data_{};
		};

		// [type] then, in protocol version 1, a pad byte before the u16 version; version 2 has none.
		bool read_header(const std::string& data, uint8_t& type, uint16_t& version, size_t& offset)
		{
			if (data.size() < 3)
			{
				return false;
			}

			type = static_cast<uint8_t>(data[0]);
			std::memcpy(&version, data.data() + 1, sizeof(version));
			offset = 3;

			if (version == 2)
			{
				return true;
			}

			if (data.size() < 4)
			{
				return false;
			}

			std::memcpy(&version, data.data() + 2, sizeof(version));
			offset = 4;
			return version == 1;
		}
	}

	stun_service::stun_service(const network::udp_socket& primary, const network::udp_socket& secondary,
	                           const uint32_t public_ip, const uint16_t port)
		: primary_(primary), secondary_(secondary), public_ip_(public_ip), port_(port)
	{
	}

	void stun_service::handle(const network::address& source, const std::string& data) const
	{
		uint8_t type{};
		uint16_t version{};
		size_t offset{};

		if (!read_header(data, type, version, offset))
		{
			console::warn("[stun] %s: unknown packet (%zu bytes): %s", source.to_string().c_str(), data.size(),
			              utils::string::dump_hex(data, 64).c_str());
			return;
		}

		switch (type)
		{
		case ip_discovery_request:
			handle_ip_discovery(source, version);
			return;
		case nat_traversal_keep_alive:
			// Keeps the client's UDP mapping open; nothing to answer.
			console::debug("[stun] %s: keep-alive", source.to_string().c_str());
			return;
		case nat_binding_request:
			if (data.size() > offset)
			{
				handle_nat_discovery(source, version, static_cast<uint8_t>(data[offset]));
				return;
			}
			break;
		default:
			break;
		}

		console::warn("[stun] %s: unhandled type %u version %u (%zu bytes): %s", source.to_string().c_str(), type,
		              version, data.size(), utils::string::dump_hex(data, 64).c_str());
	}

	void stun_service::handle_ip_discovery(const network::address& source, const uint16_t version) const
	{
		packet_writer reply{};
		reply.write(ip_discovery_reply);
		if (version == 1)
		{
			reply.pad(1);
		}

		reply.write(version);
		reply.write_address(source.get_ipv4(), source.get_port());
		if (version == 1)
		{
			reply.pad(2);
		}

		primary_.send(source, reply.data());
		console::debug("[stun] %s: IP discovery", source.to_string().c_str());
	}

	void stun_service::handle_nat_discovery(const network::address& source, const uint16_t version,
	                                        const uint8_t request) const
	{
		packet_writer reply{};
		reply.write(nat_binding_response);
		if (version == 1)
		{
			reply.pad(1);
		}

		reply.write(version);
		reply.write_address(source.get_ipv4(), source.get_port());
		if (version == 1)
		{
			reply.pad(2);
		}

		// The "secondary address" a client sends its different-IP tests to.
		reply.write_address(public_ip_, port_);
		if (version == 1)
		{
			reply.pad(2);
		}

		switch (request)
		{
		case same_address:
			primary_.send(source, reply.data());
			break;
		case different_port:
		case different_port_ip:
			// No second IP: the different-IP-and-port test is answered from the other port, which a
			// client whose NAT accepts any port of a known host still receives.
			secondary_.send(source, reply.data());
			break;
		default:
			// No second IP to answer from.
			break;
		}

		console::debug("[stun] %s: NAT type test %u", source.to_string().c_str(), request);
	}
}
