#pragma once

namespace console
{
	enum class level
	{
		debug,
		info,
		warn,
		error,
	};

	void set_level(level min_level);

	void log(level lvl, const char* fmt, ...);

#define CONSOLE_FORWARD(name, lvl) \
	template <typename... Args> \
	void name(const char* fmt, Args&&... args) \
	{ \
		log(level::lvl, fmt, std::forward<Args>(args)...); \
	}

	CONSOLE_FORWARD(debug, debug)
	CONSOLE_FORWARD(info, info)
	CONSOLE_FORWARD(warn, warn)
	CONSOLE_FORWARD(error, error)

#undef CONSOLE_FORWARD
}
