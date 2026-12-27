#pragma once

#include "keys.hpp"

#include <network/socket.hpp>

namespace demonware
{
	// One message of a Demonware stream connection: its type byte and payload.
	struct message
	{
		uint8_t type{};
		std::string payload{};
		bool encrypted{};
	};

	// The framing of the game's bdStreamConnection over TCP:
	//   plain:     [u16 size = payload + 2] [u8 0] [u8 type] [payload]
	//   encrypted: [u16 size = cipher + 5] [u8 1] [u32 IV seed] then 3DES-CBC of
	//              [u32 0xDEADBEEF] [u8 type] [payload] zero-padded to a multiple of 8
	class stream_connection
	{
	public:
		explicit stream_connection(std::unique_ptr<network::tcp_connection> connection);

		[[nodiscard]] network::tcp_connection& get_socket() const;
		[[nodiscard]] const network::address& get_remote() const;

		void set_session_key(const session_key& key);
		[[nodiscard]] bool has_session_key() const;

		// The next complete frame received, if any; false when the stream is broken. One frame at
		// a time: a frame can change how the next one decodes (the lobby hello sets the key).
		bool receive(std::optional<message>& msg);

		void send(uint8_t type, std::string_view payload, bool encrypt);
		// Bytes outside any frame (the client's raw hello of later SDKs).
		void send_raw(std::string_view data) const;

	private:
		std::unique_ptr<network::tcp_connection> connection_;
		std::optional<session_key> key_{};
		uint32_t send_counter_{0};
	};
}
