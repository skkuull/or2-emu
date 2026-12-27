#include <std_include.hpp>

#include "keys.hpp"

#include <utils/cryptography.hpp>
#include <utils/string.hpp>

namespace demonware
{
	namespace
	{
		template <typename T>
		void append(std::string& buffer, const T& value)
		{
			buffer.append(reinterpret_cast<const char*>(&value), sizeof(value));
		}
	}

	uint64_t get_user_id(const std::string_view username)
	{
		const auto lower = utils::string::to_lower(std::string(username.substr(0, max_username_length)));
		const auto hash = utils::cryptography::tiger::compute(lower);

		uint64_t user_id{};
		std::memcpy(&user_id, hash.data(), sizeof(user_id));
		return user_id;
	}

	session_key get_user_key(const std::string_view password)
	{
		return utils::cryptography::tiger::compute(password);
	}

	std::array<uint8_t, 24> get_initial_vector(const uint32_t seed)
	{
		return utils::cryptography::tiger::compute({reinterpret_cast<const char*>(&seed), sizeof(seed)});
	}

	std::string auth_ticket::serialize() const
	{
		std::string buffer;
		buffer.reserve(ticket_size);

		append(buffer, magic_number);
		append(buffer, ticket_type);
		append(buffer, title_id);
		append(buffer, time_issued);
		append(buffer, time_expires);
		append(buffer, license_id);
		append(buffer, user_id);

		std::string name = username.substr(0, max_username_length);
		name.resize(max_username_length, '\0');
		buffer += name;

		buffer.append(reinterpret_cast<const char*>(key.data()), key.size());

		// No ticket hash: any other bytes than the hash marker make clients skip the check.
		buffer.append(3, '\0');

		const auto hash = utils::cryptography::tiger::compute(buffer);
		buffer.append(reinterpret_cast<const char*>(hash.data()), 4);

		assert(buffer.size() == ticket_size);
		return buffer;
	}
}
