#include <std_include.hpp>

#include "address.hpp"

namespace network
{
	address::address(const std::string& host, const uint16_t port)
	{
		address_.sin_family = AF_INET;
		address_.sin_port = htons(port);

		if (inet_pton(AF_INET, host.c_str(), &address_.sin_addr) == 1)
		{
			return;
		}

		addrinfo hints{};
		hints.ai_family = AF_INET;
		addrinfo* result = nullptr;
		if (getaddrinfo(host.c_str(), nullptr, &hints, &result) != 0 || !result)
		{
			throw std::runtime_error("Unable to resolve " + host);
		}

		address_.sin_addr = reinterpret_cast<sockaddr_in*>(result->ai_addr)->sin_addr;
		freeaddrinfo(result);
	}

	address::address(const sockaddr_in& addr)
		: address_(addr)
	{
	}

	uint32_t address::get_ipv4() const
	{
		return address_.sin_addr.s_addr;
	}

	void address::set_ipv4(const uint32_t ip)
	{
		address_.sin_addr.s_addr = ip;
	}

	uint16_t address::get_port() const
	{
		return ntohs(address_.sin_port);
	}

	void address::set_port(const uint16_t port)
	{
		address_.sin_port = htons(port);
	}

	const sockaddr_in& address::get_in_addr() const
	{
		return address_;
	}

	sockaddr_in& address::get_in_addr()
	{
		return address_;
	}

	std::string address::to_string(const bool with_port) const
	{
		char buffer[INET_ADDRSTRLEN]{};
		inet_ntop(AF_INET, &address_.sin_addr, buffer, sizeof(buffer));

		std::string result = buffer;
		if (with_port)
		{
			result += ":" + std::to_string(get_port());
		}

		return result;
	}

	bool address::operator==(const address& obj) const
	{
		return address_.sin_addr.s_addr == obj.address_.sin_addr.s_addr && address_.sin_port == obj.address_.sin_port;
	}
}
