#include <std_include.hpp>

#include "socket.hpp"

namespace network
{
	initializer::initializer()
	{
#ifdef _WIN32
		WSADATA data{};
		WSAStartup(MAKEWORD(2, 2), &data);
#endif
	}

	initializer::~initializer()
	{
#ifdef _WIN32
		WSACleanup();
#endif
	}

	void close_socket(const socket_handle handle)
	{
		if (handle == invalid_socket)
		{
			return;
		}

#ifdef _WIN32
		closesocket(handle);
#else
		::close(handle);
#endif
	}

	bool set_non_blocking(const socket_handle handle)
	{
#ifdef _WIN32
		u_long mode = 1;
		return ioctlsocket(handle, FIONBIO, &mode) == 0;
#else
		const auto flags = fcntl(handle, F_GETFL, 0);
		return flags >= 0 && fcntl(handle, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
	}

	bool would_block()
	{
#ifdef _WIN32
		return WSAGetLastError() == WSAEWOULDBLOCK;
#else
		return errno == EWOULDBLOCK || errno == EAGAIN;
#endif
	}

	tcp_connection::tcp_connection(const socket_handle handle, const address& remote)
		: handle_(handle), remote_(remote)
	{
		set_non_blocking(handle_);

		int no_delay = 1;
		setsockopt(handle_, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&no_delay), sizeof(no_delay));
	}

	tcp_connection::~tcp_connection()
	{
		close_socket(handle_);
	}

	socket_handle tcp_connection::get_handle() const
	{
		return handle_;
	}

	const address& tcp_connection::get_remote() const
	{
		return remote_;
	}

	bool tcp_connection::is_closed() const
	{
		return closed_;
	}

	void tcp_connection::close()
	{
		closed_ = true;
	}

	bool tcp_connection::receive()
	{
		char buffer[0x4000];
		for (;;)
		{
			const auto size = recv(handle_, buffer, static_cast<int>(sizeof(buffer)), 0);
			if (size > 0)
			{
				inbox_.append(buffer, static_cast<size_t>(size));
				continue;
			}

			if (size < 0 && would_block())
			{
				return true;
			}

			closed_ = true;
			return false;
		}
	}

	std::string& tcp_connection::inbox()
	{
		return inbox_;
	}

	void tcp_connection::send(const std::string_view data)
	{
		outbox_.append(data);
		flush();
	}

	bool tcp_connection::flush()
	{
		while (!outbox_.empty() && !closed_)
		{
			const auto size = ::send(handle_, outbox_.data(), static_cast<int>(outbox_.size()), 0);
			if (size > 0)
			{
				outbox_.erase(0, static_cast<size_t>(size));
				continue;
			}

			if (size < 0 && would_block())
			{
				return true;
			}

			closed_ = true;
			return false;
		}

		return true;
	}

	bool tcp_connection::wants_write() const
	{
		return !outbox_.empty();
	}

	tcp_listener::~tcp_listener()
	{
		close_socket(handle_);
	}

	bool tcp_listener::listen(const address& bind_address)
	{
		handle_ = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (handle_ == invalid_socket)
		{
			return false;
		}

		int reuse = 1;
		setsockopt(handle_, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

		const auto& addr = bind_address.get_in_addr();
		if (::bind(handle_, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0 || ::listen(handle_, 64) != 0)
		{
			close_socket(handle_);
			handle_ = invalid_socket;
			return false;
		}

		return set_non_blocking(handle_);
	}

	socket_handle tcp_listener::get_handle() const
	{
		return handle_;
	}

	std::unique_ptr<tcp_connection> tcp_listener::accept() const
	{
		sockaddr_in remote{};
		socklen_t length = sizeof(remote);
		const auto handle = ::accept(handle_, reinterpret_cast<sockaddr*>(&remote), &length);
		if (handle == invalid_socket)
		{
			return {};
		}

		return std::make_unique<tcp_connection>(handle, address(remote));
	}

	udp_socket::~udp_socket()
	{
		close_socket(handle_);
	}

	bool udp_socket::bind(const address& bind_address)
	{
		handle_ = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
		if (handle_ == invalid_socket)
		{
			return false;
		}

		const auto& addr = bind_address.get_in_addr();
		if (::bind(handle_, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0)
		{
			close_socket(handle_);
			handle_ = invalid_socket;
			return false;
		}

		return set_non_blocking(handle_);
	}

	socket_handle udp_socket::get_handle() const
	{
		return handle_;
	}

	void udp_socket::send(const address& target, const std::string_view data) const
	{
		const auto& addr = target.get_in_addr();
		sendto(handle_, data.data(), static_cast<int>(data.size()), 0, reinterpret_cast<const sockaddr*>(&addr),
		       sizeof(addr));
	}

	bool udp_socket::receive(address& source, std::string& data) const
	{
		char buffer[0x2000];
		sockaddr_in remote{};
		socklen_t length = sizeof(remote);

		const auto size = recvfrom(handle_, buffer, static_cast<int>(sizeof(buffer)), 0,
		                           reinterpret_cast<sockaddr*>(&remote), &length);
		if (size <= 0)
		{
			return false;
		}

		source = address(remote);
		data.assign(buffer, static_cast<size_t>(size));
		return true;
	}
}
