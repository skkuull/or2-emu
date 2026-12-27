#pragma once

namespace network
{
	class address
	{
	public:
		address() = default;
		address(const std::string& host, uint16_t port);
		explicit address(const sockaddr_in& addr);

		[[nodiscard]] uint32_t get_ipv4() const; // network byte order
		void set_ipv4(uint32_t ip);
		[[nodiscard]] uint16_t get_port() const;
		void set_port(uint16_t port);

		[[nodiscard]] const sockaddr_in& get_in_addr() const;
		sockaddr_in& get_in_addr();

		[[nodiscard]] std::string to_string(bool with_port = true) const;

		bool operator==(const address& obj) const;

	private:
		sockaddr_in address_{.sin_family = AF_INET, .sin_port = 0, .sin_addr = {}, .sin_zero = {}};
	};
}
