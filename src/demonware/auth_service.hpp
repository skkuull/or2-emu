#pragma once

#include "stream_connection.hpp"
#include "bit_buffer.hpp"
#include "account_store.hpp"

namespace demonware
{
	enum auth_message : uint8_t
	{
		create_account_request = 0,
		create_account_reply = 1,
		change_user_key_request = 2,
		change_user_key_reply = 3,
		reset_account_request = 4,
		reset_account_reply = 5,
		delete_account_request = 6,
		delete_account_reply = 7,
		migrate_accounts_request = 8,
		migrate_accounts_reply = 9,
		account_for_mmp_request = 10,
		account_for_mmp_reply = 11,
		host_for_mmp_request = 12,
		host_for_mmp_reply = 13,
		account_for_host_request = 14,
		account_for_host_reply = 15,
		anonymous_for_mmp_request = 16,
		anonymous_for_mmp_reply = 17,
	};

	// The lobby's half of a ticket: the auth ticket encrypted with the server's own key, so the
	// lobby gets the session key back from what the client forwards, with no state kept here.
	std::string seal_lobby_ticket(const auth_ticket& ticket, uint32_t iv_seed);
	std::optional<auth_ticket> open_lobby_ticket(std::string_view sealed, uint32_t iv_seed);

	// auth.<title>.mmp.demonware.net: accounts and tickets.
	class auth_service
	{
	public:
		explicit auth_service(account_store& accounts);

		// One request of an auth connection; replies on it.
		void handle(stream_connection& connection, const message& msg);

	private:
		account_store& accounts_;

		void create_account(stream_connection& connection, bit_buffer& request);
		void account_for_mmp(stream_connection& connection, bit_buffer& request, uint8_t reply_type);
	};
}
