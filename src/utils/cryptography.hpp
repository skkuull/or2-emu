#pragma once

namespace utils::cryptography
{
	namespace tiger
	{
		// Tiger/192 (the Demonware hash: user keys, user IDs, initial vectors).
		std::array<uint8_t, 24> compute(std::string_view data);
	}

	namespace des3
	{
		// Triple DES in CBC mode with a 24-byte key and an 8-byte IV (the first 8 bytes of `iv`).
		// The size must be a multiple of 8.
		std::string encrypt(std::string_view data, std::span<const uint8_t> iv, std::span<const uint8_t> key);
		std::string decrypt(std::string_view data, std::span<const uint8_t> iv, std::span<const uint8_t> key);
	}

	namespace random
	{
		uint32_t get_integer();
		void get_data(void* data, size_t size);
	}
}
