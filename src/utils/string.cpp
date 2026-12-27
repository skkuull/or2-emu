#include <std_include.hpp>

#include "string.hpp"

namespace utils::string
{
	std::string to_lower(std::string text)
	{
		std::ranges::transform(text, text.begin(), [](const unsigned char c)
		{
			return static_cast<char>(std::tolower(c));
		});

		return text;
	}

	std::string dump_hex(const std::string_view data, const size_t max_bytes)
	{
		static constexpr char digits[] = "0123456789abcdef";

		std::string result;
		const auto count = std::min(data.size(), max_bytes);
		result.reserve(count * 3 + 8);

		for (size_t i = 0; i < count; ++i)
		{
			const auto byte = static_cast<uint8_t>(data[i]);
			if (i)
			{
				result.push_back(' ');
			}

			result.push_back(digits[byte >> 4]);
			result.push_back(digits[byte & 0xF]);
		}

		if (data.size() > count)
		{
			result += " ...";
		}

		return result;
	}
}
