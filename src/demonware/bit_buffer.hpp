#pragma once

namespace demonware
{
	// Demonware 2 bit buffer data types (the 5-bit tags of a type-checked buffer).
	enum class bit_type : uint32_t
	{
		no_type = 0,
		boolean = 1,
		int8 = 2,
		uint8 = 3,
		wchar16 = 4,
		int16 = 5,
		uint16 = 6,
		int32 = 7,
		uint32 = 8,
		int64 = 9,
		uint64 = 10,
		ranged_int32 = 11,
		ranged_uint32 = 12,
		float32 = 13,
		float64 = 14,
		ranged_float32 = 15,
		string = 16,
		ustring = 17,
		mbstring = 18,
		blob = 19,
		nan = 20,
		full_type = 21,
		max_type = 32,
	};

	const char* to_string(bit_type type);

	// Bits are packed LSB first; values are little-endian. A type-checked buffer starts with
	// a set bit and prefixes every value with its 5-bit type.
	class bit_buffer
	{
	public:
		bit_buffer() = default;
		// A buffer over received bytes; the first bit says whether it is type checked.
		explicit bit_buffer(std::string data);

		// A new buffer for writing; `type_checked` writes the leading bit.
		static bit_buffer for_writing(bool type_checked = true);

		[[nodiscard]] bool is_type_checked() const;
		void set_type_checked(bool type_checked);

		[[nodiscard]] const std::string& get_data() const;
		[[nodiscard]] size_t get_bits_written() const;
		[[nodiscard]] size_t get_bits_left() const;
		[[nodiscard]] bool has_failed() const;

		// Raw bits, no type.
		void write_bits(const void* bits, size_t count);
		bool read_bits(void* bits, size_t count);

		void write_bool(bool value);
		void write_int8(int8_t value);
		void write_uint8(uint8_t value);
		void write_int16(int16_t value);
		void write_uint16(uint16_t value);
		void write_int32(int32_t value);
		void write_uint32(uint32_t value);
		void write_int64(int64_t value);
		void write_uint64(uint64_t value);
		void write_float32(float value);
		void write_ranged_uint32(uint32_t value, uint32_t begin, uint32_t end);
		void write_string(std::string_view value);
		void write_blob(std::string_view value);

		bool read_bool(bool& value);
		bool read_int8(int8_t& value);
		bool read_uint8(uint8_t& value);
		bool read_int16(int16_t& value);
		bool read_uint16(uint16_t& value);
		bool read_int32(int32_t& value);
		bool read_uint32(uint32_t& value);
		bool read_int64(int64_t& value);
		bool read_uint64(uint64_t& value);
		bool read_float32(float& value);
		bool read_ranged_uint32(uint32_t& value, uint32_t begin, uint32_t end);
		bool read_string(std::string& value, size_t max_length = 0x10000);
		bool read_blob(std::string& value);

		// The type of the next value of a type-checked buffer, without consuming it.
		std::optional<bit_type> peek_type();

		// The values left, one per line (a type-checked buffer), for logging unknown requests.
		std::string describe();

	private:
		std::string data_{};
		size_t write_position_{0};
		size_t read_position_{0};
		bool type_checked_{false};
		bool failed_{false};

		void write_type(bit_type type);
		bool read_type(bit_type expected);
		void write_ranged_raw(uint32_t value, uint32_t begin, uint32_t end);
		bool read_ranged_raw(uint32_t& value, uint32_t begin, uint32_t end);
	};
}
