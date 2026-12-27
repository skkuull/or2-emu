#pragma once

namespace utils::string
{
	std::string to_lower(std::string text);

	// "00 11 22 ..." of the data, at most `max_bytes` of it.
	std::string dump_hex(std::string_view data, size_t max_bytes = 256);
}
