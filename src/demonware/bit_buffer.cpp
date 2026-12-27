#include <std_include.hpp>

#include "bit_buffer.hpp"

namespace demonware
{
	namespace
	{
		uint32_t range_bits(const uint32_t begin, const uint32_t end)
		{
			const auto range = end - begin;
			uint32_t bits = 0;
			for (auto value = range; value; value >>= 1)
			{
				++bits;
			}

			return bits;
		}
	}

	const char* to_string(const bit_type type)
	{
		switch (type)
		{
		case bit_type::no_type: return "no_type";
		case bit_type::boolean: return "bool";
		case bit_type::int8: return "int8";
		case bit_type::uint8: return "uint8";
		case bit_type::wchar16: return "wchar16";
		case bit_type::int16: return "int16";
		case bit_type::uint16: return "uint16";
		case bit_type::int32: return "int32";
		case bit_type::uint32: return "uint32";
		case bit_type::int64: return "int64";
		case bit_type::uint64: return "uint64";
		case bit_type::ranged_int32: return "ranged_int32";
		case bit_type::ranged_uint32: return "ranged_uint32";
		case bit_type::float32: return "float32";
		case bit_type::float64: return "float64";
		case bit_type::ranged_float32: return "ranged_float32";
		case bit_type::string: return "string";
		case bit_type::ustring: return "ustring";
		case bit_type::mbstring: return "mbstring";
		case bit_type::blob: return "blob";
		case bit_type::nan: return "nan";
		case bit_type::full_type: return "full_type";
		default: return "unknown";
		}
	}

	bit_buffer::bit_buffer(std::string data)
		: data_(std::move(data)), write_position_(data_.size() * 8)
	{
		uint8_t checked = 0;
		if (read_bits(&checked, 1))
		{
			type_checked_ = checked != 0;
		}
	}

	bit_buffer bit_buffer::for_writing(const bool type_checked)
	{
		bit_buffer buffer{};
		const uint8_t bit = type_checked ? 1 : 0;
		buffer.write_bits(&bit, 1);
		buffer.type_checked_ = type_checked;
		return buffer;
	}

	bool bit_buffer::is_type_checked() const
	{
		return type_checked_;
	}

	void bit_buffer::set_type_checked(const bool type_checked)
	{
		type_checked_ = type_checked;
	}

	const std::string& bit_buffer::get_data() const
	{
		return data_;
	}

	size_t bit_buffer::get_bits_written() const
	{
		return write_position_;
	}

	size_t bit_buffer::get_bits_left() const
	{
		return write_position_ > read_position_ ? write_position_ - read_position_ : 0;
	}

	bool bit_buffer::has_failed() const
	{
		return failed_;
	}

	void bit_buffer::write_bits(const void* bits, const size_t count)
	{
		const auto* src = static_cast<const uint8_t*>(bits);
		const auto needed = (write_position_ + count + 7) / 8;
		if (data_.size() < needed)
		{
			data_.resize(needed, '\0');
		}

		for (size_t i = 0; i < count; ++i)
		{
			const auto bit = (src[i >> 3] >> (i & 7)) & 1;
			auto& byte = reinterpret_cast<uint8_t&>(data_[write_position_ >> 3]);
			const auto mask = static_cast<uint8_t>(1u << (write_position_ & 7));
			byte = static_cast<uint8_t>(bit ? (byte | mask) : (byte & ~mask));
			++write_position_;
		}
	}

	bool bit_buffer::read_bits(void* bits, const size_t count)
	{
		if (read_position_ + count > write_position_)
		{
			failed_ = true;
			return false;
		}

		auto* dest = static_cast<uint8_t*>(bits);
		std::memset(dest, 0, (count + 7) / 8);

		for (size_t i = 0; i < count; ++i)
		{
			const auto byte = static_cast<uint8_t>(data_[read_position_ >> 3]);
			if ((byte >> (read_position_ & 7)) & 1)
			{
				dest[i >> 3] = static_cast<uint8_t>(dest[i >> 3] | (1u << (i & 7)));
			}

			++read_position_;
		}

		return true;
	}

	void bit_buffer::write_ranged_raw(const uint32_t value, const uint32_t begin, const uint32_t end)
	{
		const auto normalized = std::clamp(value, begin, end) - begin;
		write_bits(&normalized, range_bits(begin, end));
	}

	bool bit_buffer::read_ranged_raw(uint32_t& value, const uint32_t begin, const uint32_t end)
	{
		uint32_t normalized = 0;
		if (!read_bits(&normalized, range_bits(begin, end)))
		{
			return false;
		}

		value = std::clamp(normalized + begin, begin, end);
		return true;
	}

	void bit_buffer::write_type(const bit_type type)
	{
		if (type_checked_)
		{
			write_ranged_raw(static_cast<uint32_t>(type), 0, static_cast<uint32_t>(bit_type::max_type) - 1);
		}
	}

	bool bit_buffer::read_type(const bit_type expected)
	{
		if (!type_checked_)
		{
			return true;
		}

		uint32_t type = 0;
		if (!read_ranged_raw(type, 0, static_cast<uint32_t>(bit_type::max_type) - 1))
		{
			return false;
		}

		if (type != static_cast<uint32_t>(expected))
		{
			failed_ = true;
			return false;
		}

		return true;
	}

	std::optional<bit_type> bit_buffer::peek_type()
	{
		if (!type_checked_)
		{
			return {};
		}

		const auto position = read_position_;
		const auto failed = failed_;

		uint32_t type = 0;
		const auto ok = read_ranged_raw(type, 0, static_cast<uint32_t>(bit_type::max_type) - 1);

		read_position_ = position;
		failed_ = failed;

		if (!ok)
		{
			return {};
		}

		return static_cast<bit_type>(type);
	}

#define WRITE_PLAIN(name, value_type, tag, bits) \
	void bit_buffer::name(const value_type value) \
	{ \
		write_type(bit_type::tag); \
		write_bits(&value, bits); \
	}

#define READ_PLAIN(name, value_type, tag, bits) \
	bool bit_buffer::name(value_type& value) \
	{ \
		value = {}; \
		return read_type(bit_type::tag) && read_bits(&value, bits); \
	}

	WRITE_PLAIN(write_int8, int8_t, int8, 8)
	WRITE_PLAIN(write_uint8, uint8_t, uint8, 8)
	WRITE_PLAIN(write_int16, int16_t, int16, 16)
	WRITE_PLAIN(write_uint16, uint16_t, uint16, 16)
	WRITE_PLAIN(write_int32, int32_t, int32, 32)
	WRITE_PLAIN(write_uint32, uint32_t, uint32, 32)
	WRITE_PLAIN(write_int64, int64_t, int64, 64)
	WRITE_PLAIN(write_uint64, uint64_t, uint64, 64)
	WRITE_PLAIN(write_float32, float, float32, 32)

	READ_PLAIN(read_int8, int8_t, int8, 8)
	READ_PLAIN(read_uint8, uint8_t, uint8, 8)
	READ_PLAIN(read_int16, int16_t, int16, 16)
	READ_PLAIN(read_uint16, uint16_t, uint16, 16)
	READ_PLAIN(read_int32, int32_t, int32, 32)
	READ_PLAIN(read_uint32, uint32_t, uint32, 32)
	READ_PLAIN(read_int64, int64_t, int64, 64)
	READ_PLAIN(read_uint64, uint64_t, uint64, 64)
	READ_PLAIN(read_float32, float, float32, 32)

#undef WRITE_PLAIN
#undef READ_PLAIN

	void bit_buffer::write_bool(const bool value)
	{
		write_type(bit_type::boolean);
		const uint8_t bit = value ? 1 : 0;
		write_bits(&bit, 1);
	}

	bool bit_buffer::read_bool(bool& value)
	{
		uint8_t bit = 0;
		const auto ok = read_type(bit_type::boolean) && read_bits(&bit, 1);
		value = bit != 0;
		return ok;
	}

	void bit_buffer::write_ranged_uint32(const uint32_t value, const uint32_t begin, const uint32_t end)
	{
		write_type(bit_type::ranged_uint32);
		if (type_checked_)
		{
			// a type-checked buffer carries the range too
			write_uint32(begin);
			write_uint32(end);
		}

		write_ranged_raw(value, begin, end);
	}

	bool bit_buffer::read_ranged_uint32(uint32_t& value, const uint32_t begin, const uint32_t end)
	{
		if (!read_type(bit_type::ranged_uint32))
		{
			return false;
		}

		if (type_checked_)
		{
			uint32_t written_begin = 0, written_end = 0;
			if (!read_uint32(written_begin) || !read_uint32(written_end))
			{
				return false;
			}
		}

		return read_ranged_raw(value, begin, end);
	}

	void bit_buffer::write_string(const std::string_view value)
	{
		write_type(bit_type::string);
		write_bits(value.data(), value.size() * 8);
		const char terminator = '\0';
		write_bits(&terminator, 8);
	}

	bool bit_buffer::read_string(std::string& value, const size_t max_length)
	{
		value.clear();
		if (!read_type(bit_type::string))
		{
			return false;
		}

		for (size_t i = 0; i <= max_length; ++i)
		{
			char c = 0;
			if (!read_bits(&c, 8))
			{
				return false;
			}

			if (!c)
			{
				return true;
			}

			value.push_back(c);
		}

		failed_ = true;
		return false;
	}

	void bit_buffer::write_blob(const std::string_view value)
	{
		write_type(bit_type::blob);
		write_uint32(static_cast<uint32_t>(value.size()));
		write_bits(value.data(), value.size() * 8);
	}

	bool bit_buffer::read_blob(std::string& value)
	{
		value.clear();
		uint32_t size = 0;
		if (!read_type(bit_type::blob) || !read_uint32(size) || size > get_bits_left() / 8)
		{
			failed_ = true;
			return false;
		}

		value.resize(size);
		return read_bits(value.data(), static_cast<size_t>(size) * 8);
	}

	std::string bit_buffer::describe()
	{
		std::string result;
		if (!type_checked_)
		{
			return "(not type checked, " + std::to_string(get_bits_left()) + " bits)";
		}

		for (int count = 0; count < 64 && get_bits_left() >= 5; ++count)
		{
			const auto type = peek_type();
			if (!type)
			{
				break;
			}

			char line[512]{};
			bool ok = true;

			switch (*type)
			{
			case bit_type::boolean:
				{
					bool v{};
					ok = read_bool(v);
					snprintf(line, sizeof(line), "bool %d", v);
					break;
				}
			case bit_type::int8:
			case bit_type::uint8:
				{
					uint8_t v{};
					ok = *type == bit_type::int8 ? read_int8(reinterpret_cast<int8_t&>(v)) : read_uint8(v);
					snprintf(line, sizeof(line), "%s %u", to_string(*type), v);
					break;
				}
			case bit_type::int16:
			case bit_type::uint16:
				{
					uint16_t v{};
					ok = *type == bit_type::int16 ? read_int16(reinterpret_cast<int16_t&>(v)) : read_uint16(v);
					snprintf(line, sizeof(line), "%s %u", to_string(*type), v);
					break;
				}
			case bit_type::int32:
			case bit_type::uint32:
				{
					uint32_t v{};
					ok = *type == bit_type::int32 ? read_int32(reinterpret_cast<int32_t&>(v)) : read_uint32(v);
					snprintf(line, sizeof(line), "%s %u (0x%X)", to_string(*type), v, v);
					break;
				}
			case bit_type::int64:
			case bit_type::uint64:
				{
					uint64_t v{};
					ok = *type == bit_type::int64 ? read_int64(reinterpret_cast<int64_t&>(v)) : read_uint64(v);
					snprintf(line, sizeof(line), "%s %llu (0x%llX)", to_string(*type), static_cast<unsigned long long>(v),
					         static_cast<unsigned long long>(v));
					break;
				}
			case bit_type::float32:
				{
					float v{};
					ok = read_float32(v);
					snprintf(line, sizeof(line), "float32 %f", v);
					break;
				}
			case bit_type::string:
				{
					std::string v{};
					ok = read_string(v);
					snprintf(line, sizeof(line), "string \"%s\"", v.c_str());
					break;
				}
			case bit_type::blob:
				{
					std::string v{};
					ok = read_blob(v);
					snprintf(line, sizeof(line), "blob (%zu bytes)", v.size());
					break;
				}
			default:
				snprintf(line, sizeof(line), "%s (stops the dump)", to_string(*type));
				ok = false;
				break;
			}

			result += line;
			result += '\n';

			if (!ok)
			{
				break;
			}
		}

		return result;
	}
}
