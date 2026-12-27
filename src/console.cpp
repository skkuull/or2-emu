#include <std_include.hpp>

#include "console.hpp"

namespace console
{
	namespace
	{
		std::mutex log_mutex;
		std::atomic<level> current_level{level::info};

		const char* level_name(const level lvl)
		{
			switch (lvl)
			{
			case level::debug:
				return "debug";
			case level::info:
				return "info";
			case level::warn:
				return "warn";
			default:
				return "error";
			}
		}
	}

	void set_level(const level min_level)
	{
		current_level = min_level;
	}

	void log(const level lvl, const char* fmt, ...)
	{
		if (lvl < current_level)
		{
			return;
		}

		char message[4096];

		va_list ap;
		va_start(ap, fmt);
		vsnprintf(message, sizeof(message), fmt, ap);
		va_end(ap);

		const auto now = std::time(nullptr);
		tm local{};
#ifdef _WIN32
		localtime_s(&local, &now);
#else
		localtime_r(&now, &local);
#endif

		char stamp[32];
		std::strftime(stamp, sizeof(stamp), "%H:%M:%S", &local);

		std::lock_guard _(log_mutex);
		std::fprintf(lvl >= level::warn ? stderr : stdout, "[%s] [%s] %s\n", stamp, level_name(lvl), message);
		std::fflush(lvl >= level::warn ? stderr : stdout);
	}
}
