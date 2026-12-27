#pragma once

#include "stream_connection.hpp"
#include "bit_buffer.hpp"
#include "keys.hpp"

namespace demonware
{
	constexpr uint8_t auth_service_id = 7;

	enum lobby_message : uint8_t
	{
		task_reply = 1,
		push_message = 2,
		error_result = 3,
		connection_id = 4,
	};

	constexpr uint32_t no_error = 0;

	struct lobby_session
	{
		uint64_t user_id{};
		std::string username{};
		uint32_t title_id{};
		uint64_t connection_id{};
	};

	// One remote task: the frame's type is the service ID; the type-checked body starts with the
	// client's task slot (0..9) and its sequence byte (both echoed by the reply), then the task ID.
	struct task
	{
		uint8_t service{};
		uint8_t slot{};
		uint8_t sequence{};
		uint8_t id{};
		bit_buffer params{};
	};

	// The reply of a task: [slot] [sequence] [u32 error]; without an error, [u8 result kind] and
	// what `results` writes (1: one result; 7 / 8: a count then the results).
	void send_task_reply(stream_connection& connection, const task& t, uint32_t error,
	                     const std::function<void(bit_buffer&)>& results = {}, uint8_t result_kind = 1);

	// Result kinds of a task reply: one result, or a typed u32 count and that many results.
	constexpr uint8_t result_single = 1;
	constexpr uint8_t result_list = 7;

	// Success with no results.
	void send_empty_list_reply(stream_connection& connection, const task& t);

	// A lobby service: the tasks of one Demonware service ID.
	class service
	{
	public:
		virtual ~service() = default;

		[[nodiscard]] virtual uint8_t get_id() const = 0;
		[[nodiscard]] virtual const char* get_name() const = 0;

		// One task; false when it is not handled (logged, and answered generically by the caller).
		virtual bool handle(stream_connection& connection, lobby_session& session, task& t) = 0;

		// The client's lobby connection closed.
		virtual void on_disconnect(const lobby_session&)
		{
		}
	};

	// lsg.<title>.mmp.demonware.net: the encrypted task connection after login.
	class lobby_service
	{
	public:
		void register_service(std::unique_ptr<service> handler);

		// False when the connection must be closed.
		bool handle(stream_connection& connection, std::optional<lobby_session>& session, const message& msg);

		void on_disconnect(const lobby_session& session);

	private:
		std::unordered_map<uint8_t, std::unique_ptr<service>> services_{};
		uint64_t next_connection_id_{1};

		bool handle_hello(stream_connection& connection, std::optional<lobby_session>& session, const message& msg);
	};
}
