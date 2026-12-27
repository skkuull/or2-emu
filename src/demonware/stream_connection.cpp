#include <std_include.hpp>

#include "stream_connection.hpp"

#include <console.hpp>
#include <utils/cryptography.hpp>

namespace demonware
{
	namespace
	{
		constexpr uint32_t signature_check = 0xDEADBEEF;
		constexpr size_t max_frame_size = 0xFAD2;
	}

	stream_connection::stream_connection(std::unique_ptr<network::tcp_connection> connection)
		: connection_(std::move(connection))
	{
	}

	network::tcp_connection& stream_connection::get_socket() const
	{
		return *connection_;
	}

	const network::address& stream_connection::get_remote() const
	{
		return connection_->get_remote();
	}

	void stream_connection::set_session_key(const session_key& key)
	{
		key_ = key;
	}

	bool stream_connection::has_session_key() const
	{
		return key_.has_value();
	}

	bool stream_connection::receive(std::optional<message>& result)
	{
		auto& inbox = connection_->inbox();
		result.reset();

		if (inbox.size() >= 3)
		{
			uint16_t size{};
			std::memcpy(&size, inbox.data(), sizeof(size));

			if (size < 2 || size > max_frame_size)
			{
				console::warn("%s: bad frame size %u", get_remote().to_string().c_str(), size);
				return false;
			}

			if (inbox.size() < sizeof(size) + size)
			{
				return true;
			}

			const auto frame = std::string_view(inbox).substr(sizeof(size), size);
			const auto flag = static_cast<uint8_t>(frame[0]);

			message msg{};

			if (flag == 1)
			{
				if (!key_ || size < 5 + 8 || ((size - 5) % 8) != 0)
				{
					console::warn("%s: encrypted frame without a session key or of a bad size",
					              get_remote().to_string().c_str());
					return false;
				}

				uint32_t seed{};
				std::memcpy(&seed, frame.data() + 1, sizeof(seed));

				const auto iv = get_initial_vector(seed);
				const auto plain = utils::cryptography::des3::decrypt(frame.substr(5), iv, *key_);

				uint32_t signature{};
				std::memcpy(&signature, plain.data(), sizeof(signature));
				if (signature != signature_check)
				{
					console::warn("%s: frame decrypts to a bad signature 0x%08X", get_remote().to_string().c_str(),
					              signature);
					return false;
				}

				msg.type = static_cast<uint8_t>(plain[4]);
				msg.payload = plain.substr(5);
				msg.encrypted = true;
			}
			else if (flag == 0)
			{
				msg.type = static_cast<uint8_t>(frame[1]);
				msg.payload = std::string(frame.substr(2));
			}
			else
			{
				console::warn("%s: unknown frame flag %u", get_remote().to_string().c_str(), flag);
				return false;
			}

			result = std::move(msg);
			inbox.erase(0, sizeof(size) + size);
		}

		return true;
	}

	void stream_connection::send(const uint8_t type, const std::string_view payload, const bool encrypt)
	{
		std::string frame;

		if (encrypt && key_)
		{
			std::string plain;
			plain.append(reinterpret_cast<const char*>(&signature_check), sizeof(signature_check));
			plain.push_back(static_cast<char>(type));
			plain.append(payload);
			plain.resize((plain.size() + 7) & ~size_t(7), '\0');

			const auto seed = send_counter_++;
			const auto iv = get_initial_vector(seed);
			const auto cipher = utils::cryptography::des3::encrypt(plain, iv, *key_);

			const auto size = static_cast<uint16_t>(cipher.size() + 5);
			frame.append(reinterpret_cast<const char*>(&size), sizeof(size));
			frame.push_back(1);
			frame.append(reinterpret_cast<const char*>(&seed), sizeof(seed));
			frame += cipher;
		}
		else
		{
			const auto size = static_cast<uint16_t>(payload.size() + 2);
			frame.append(reinterpret_cast<const char*>(&size), sizeof(size));
			frame.push_back(0);
			frame.push_back(static_cast<char>(type));
			frame.append(payload);
		}

		connection_->send(frame);
	}

	void stream_connection::send_raw(const std::string_view data) const
	{
		connection_->send(data);
	}
}
