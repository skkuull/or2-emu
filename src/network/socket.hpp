#pragma once

#include "address.hpp"

namespace network
{
#ifdef _WIN32
	using socket_handle = SOCKET;
	constexpr socket_handle invalid_socket = INVALID_SOCKET;
#else
	using socket_handle = int;
	constexpr socket_handle invalid_socket = -1;
#endif

	// Winsock start-up (a no-op elsewhere); hold one for the life of the program.
	class initializer
	{
	public:
		initializer();
		~initializer();
	};

	void close_socket(socket_handle handle);
	bool set_non_blocking(socket_handle handle);
	bool would_block();

	// One TCP client: bytes in and out, buffered, never blocking.
	class tcp_connection
	{
	public:
		tcp_connection(socket_handle handle, const address& remote);
		~tcp_connection();

		tcp_connection(const tcp_connection&) = delete;
		tcp_connection& operator=(const tcp_connection&) = delete;

		[[nodiscard]] socket_handle get_handle() const;
		[[nodiscard]] const address& get_remote() const;
		[[nodiscard]] bool is_closed() const;
		void close();

		// Bytes received since the last call are appended to the inbox.
		bool receive();
		std::string& inbox();

		void send(std::string_view data);
		bool flush();
		[[nodiscard]] bool wants_write() const;

	private:
		socket_handle handle_{invalid_socket};
		address remote_{};
		std::string inbox_{};
		std::string outbox_{};
		bool closed_{false};
	};

	class tcp_listener
	{
	public:
		tcp_listener() = default;
		~tcp_listener();

		tcp_listener(const tcp_listener&) = delete;
		tcp_listener& operator=(const tcp_listener&) = delete;

		bool listen(const address& bind_address);
		[[nodiscard]] socket_handle get_handle() const;

		// A pending connection, or nothing.
		std::unique_ptr<tcp_connection> accept() const;

	private:
		socket_handle handle_{invalid_socket};
	};

	class udp_socket
	{
	public:
		udp_socket() = default;
		~udp_socket();

		udp_socket(const udp_socket&) = delete;
		udp_socket& operator=(const udp_socket&) = delete;

		bool bind(const address& bind_address);
		[[nodiscard]] socket_handle get_handle() const;

		void send(const address& target, std::string_view data) const;
		bool receive(address& source, std::string& data) const;

	private:
		socket_handle handle_{invalid_socket};
	};
}
