#pragma once

namespace demonware
{
	constexpr uint32_t magic_number = 0xEFBDADDE;
	constexpr size_t key_size = 24;
	constexpr size_t ticket_size = 128;
	constexpr size_t max_username_length = 64;

	using session_key = std::array<uint8_t, key_size>;

	// The first 8 bytes of Tiger(lower-case username).
	uint64_t get_user_id(std::string_view username);
	// Tiger(password): the key a client encrypts its tickets with.
	session_key get_user_key(std::string_view password);
	// The CBC initial vector of a message or ticket: Tiger of the little-endian seed.
	std::array<uint8_t, 24> get_initial_vector(uint32_t seed);

	// The first part of an auth ticket, which the client decrypts with its user key.
	struct auth_ticket
	{
		enum type : uint8_t
		{
			user_to_service = 0,
			host_to_service = 1,
			user_to_host = 2,
		};

		uint8_t ticket_type{user_to_service};
		uint32_t title_id{};
		uint32_t time_issued{};
		uint32_t time_expires{};
		uint64_t license_id{};
		uint64_t user_id{};
		std::string username{};
		session_key key{};

		[[nodiscard]] std::string serialize() const;
	};
}
