#include <std_include.hpp>

#include "account_store.hpp"

#include <console.hpp>

namespace demonware
{
	namespace
	{
		constexpr uint32_t file_magic = 0x41324F52; // "RO2A"

		template <typename T>
		void write(std::ofstream& stream, const T& value)
		{
			stream.write(reinterpret_cast<const char*>(&value), sizeof(value));
		}

		template <typename T>
		bool read(std::ifstream& stream, T& value)
		{
			return static_cast<bool>(stream.read(reinterpret_cast<char*>(&value), sizeof(value)));
		}
	}

	account_store::account_store(std::filesystem::path file)
		: file_(std::move(file))
	{
		load();
	}

	std::optional<account> account_store::find(const uint64_t user_id) const
	{
		std::lock_guard _(mutex_);
		const auto entry = accounts_.find(user_id);
		if (entry == accounts_.end())
		{
			return {};
		}

		return entry->second;
	}

	bool account_store::create(const account& acc)
	{
		std::lock_guard _(mutex_);
		if (accounts_.contains(acc.user_id))
		{
			return false;
		}

		accounts_[acc.user_id] = acc;
		save();
		return true;
	}

	void account_store::load()
	{
		std::ifstream stream(file_, std::ios::binary);
		if (!stream)
		{
			return;
		}

		uint32_t magic{}, count{};
		if (!read(stream, magic) || magic != file_magic || !read(stream, count))
		{
			console::warn("Ignoring unreadable account file %s", file_.string().c_str());
			return;
		}

		for (uint32_t i = 0; i < count; ++i)
		{
			account acc{};
			uint8_t name_length{};
			if (!read(stream, acc.user_id) || !read(stream, acc.license_id) || !read(stream, acc.user_key) ||
				!read(stream, name_length))
			{
				break;
			}

			acc.username.resize(name_length);
			if (!stream.read(acc.username.data(), name_length))
			{
				break;
			}

			accounts_[acc.user_id] = std::move(acc);
		}

		console::info("Loaded %zu accounts", accounts_.size());
	}

	void account_store::save() const
	{
		std::error_code ec;
		std::filesystem::create_directories(file_.parent_path(), ec);

		const auto temporary = file_.string() + ".tmp";
		{
			std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
			write(stream, file_magic);
			write(stream, static_cast<uint32_t>(accounts_.size()));

			for (const auto& acc : accounts_ | std::views::values)
			{
				write(stream, acc.user_id);
				write(stream, acc.license_id);
				write(stream, acc.user_key);
				const auto length = static_cast<uint8_t>(std::min<size_t>(acc.username.size(), 255));
				write(stream, length);
				stream.write(acc.username.data(), length);
			}
		}

		std::filesystem::rename(temporary, file_, ec);
		if (ec)
		{
			console::error("Unable to save accounts: %s", ec.message().c_str());
		}
	}
}
