#include <std_include.hpp>

#include "cryptography.hpp"

namespace utils::cryptography
{
	namespace
	{
		struct registration
		{
			registration()
			{
				register_hash(&tiger_desc);
				register_cipher(&des3_desc);
				register_prng(&fortuna_desc);
				ltc_mp = ltm_desc;
			}
		};

		void ensure_registered()
		{
			static registration _;
		}

		std::string run_des3(const std::string_view data, const std::span<const uint8_t> iv,
		                     const std::span<const uint8_t> key, const bool encrypt)
		{
			ensure_registered();

			if (key.size() != 24 || iv.size() < 8 || (data.size() % 8) != 0)
			{
				throw std::runtime_error("des3: bad key, iv or size");
			}

			symmetric_CBC cbc{};
			if (cbc_start(find_cipher("3des"), iv.data(), key.data(), 24, 0, &cbc) != CRYPT_OK)
			{
				throw std::runtime_error("des3: cbc_start failed");
			}

			std::string result(data.size(), '\0');
			const auto* in = reinterpret_cast<const unsigned char*>(data.data());
			auto* out = reinterpret_cast<unsigned char*>(result.data());

			const auto status = encrypt
				                    ? cbc_encrypt(in, out, static_cast<unsigned long>(data.size()), &cbc)
				                    : cbc_decrypt(in, out, static_cast<unsigned long>(data.size()), &cbc);
			cbc_done(&cbc);

			if (status != CRYPT_OK)
			{
				throw std::runtime_error("des3: cbc failed");
			}

			return result;
		}
	}

	std::array<uint8_t, 24> tiger::compute(const std::string_view data)
	{
		ensure_registered();

		std::array<uint8_t, 24> result{};

		hash_state state{};
		tiger_init(&state);
		tiger_process(&state, reinterpret_cast<const unsigned char*>(data.data()), static_cast<unsigned long>(data.size()));
		tiger_done(&state, result.data());

		return result;
	}

	std::string des3::encrypt(const std::string_view data, const std::span<const uint8_t> iv,
	                          const std::span<const uint8_t> key)
	{
		return run_des3(data, iv, key, true);
	}

	std::string des3::decrypt(const std::string_view data, const std::span<const uint8_t> iv,
	                          const std::span<const uint8_t> key)
	{
		return run_des3(data, iv, key, false);
	}

	uint32_t random::get_integer()
	{
		uint32_t result{};
		get_data(&result, sizeof(result));
		return result;
	}

	void random::get_data(void* data, const size_t size)
	{
		ensure_registered();

		static std::mutex mutex;
		static prng_state state{};
		static bool seeded = false;

		std::lock_guard _(mutex);

		if (!seeded)
		{
			fortuna_start(&state);

			uint8_t entropy[64]{};
			if (rng_get_bytes(entropy, sizeof(entropy), nullptr) != sizeof(entropy))
			{
				const auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
				std::memcpy(entropy, &now, sizeof(now));
			}

			fortuna_add_entropy(entropy, sizeof(entropy), &state);
			fortuna_ready(&state);
			seeded = true;
		}

		fortuna_read(static_cast<unsigned char*>(data), static_cast<unsigned long>(size), &state);
	}
}
