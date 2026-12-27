#include <std_include.hpp>

#include "console.hpp"
#include "server.hpp"

namespace
{
	constexpr auto usage = "Usage: or2-emu [--port <port>] [--bind <ip>] [--data <folder>] [--secondary-port <port>] [--public-ip <ip>] [--verbose]";

	server* running_server = nullptr;

	void on_signal(int)
	{
		if (running_server)
		{
			running_server->stop();
		}
	}

	server_options parse_options(const int argc, char** argv)
	{
		server_options options{};

		for (int i = 1; i < argc; ++i)
		{
			const std::string_view arg = argv[i];
			const auto value = [&]() -> std::string
			{
				if (i + 1 >= argc)
				{
					throw std::runtime_error(std::string(arg) + " needs a value");
				}

				return argv[++i];
			};

			if (arg == "--port")
			{
				const auto port = std::stoul(value());
				if (port == 0 || port > 0xFFFF)
				{
					throw std::runtime_error("Invalid port");
				}

				options.port = static_cast<uint16_t>(port);
			}
			else if (arg == "--bind")
			{
				options.bind = value();
			}
			else if (arg == "--secondary-port")
			{
				options.secondary_port = static_cast<uint16_t>(std::stoul(value()));
			}
			else if (arg == "--public-ip")
			{
				options.public_ip = value();
			}
			else if (arg == "--data")
			{
				options.data = value();
			}
			else if (arg == "--verbose")
			{
				console::set_level(console::level::debug);
			}
			else
			{
				throw std::runtime_error(usage);
			}
		}

		return options;
	}
}

int main(const int argc, char** argv)
{
	try
	{
		network::initializer network_init{};

		server srv(parse_options(argc, argv));
		running_server = &srv;

		std::signal(SIGINT, on_signal);
		std::signal(SIGTERM, on_signal);

		console::info("or2-emu: OutRun 2006: Coast 2 Coast Demonware server");
		srv.run();

		running_server = nullptr;
		return 0;
	}
	catch (const std::exception& e)
	{
		console::error("%s", e.what());
		return 1;
	}
}
