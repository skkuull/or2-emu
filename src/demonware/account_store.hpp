#pragma once

#include "keys.hpp"

namespace demonware
{
	struct account
	{
		uint64_t user_id{};
		std::string username{};
		session_key user_key{};
		uint64_t license_id{};
	};

	// Accounts by user ID, kept in a small binary file next to the server.
	class account_store
	{
	public:
		explicit account_store(std::filesystem::path file);

		std::optional<account> find(uint64_t user_id) const;
		// False when the name is taken.
		bool create(const account& acc);

	private:
		std::filesystem::path file_;
		std::unordered_map<uint64_t, account> accounts_{};
		mutable std::mutex mutex_{};

		void load();
		void save() const;
	};
}
