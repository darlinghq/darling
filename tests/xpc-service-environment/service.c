#include <xpc/xpc.h>
#include <stdlib.h>

static void connection_handler(xpc_connection_t connection)
{
	xpc_connection_set_event_handler(connection, ^(xpc_object_t message) {
		if (xpc_get_type(message) != XPC_TYPE_DICTIONARY)
			return;
		xpc_object_t reply = xpc_dictionary_create_reply(message);
		if (!reply)
			return;
		const char *v;
		if ((v = getenv("XPCENV_FIRST"))) xpc_dictionary_set_string(reply, "first", v);
		if ((v = getenv("XPCENV_SECOND"))) xpc_dictionary_set_string(reply, "second", v);
		if ((v = getenv("XPCENV_NUMBER"))) xpc_dictionary_set_string(reply, "number", v);
		xpc_connection_send_message(connection, reply);
	});
	xpc_connection_resume(connection);
}

int main(void)
{
	xpc_main(connection_handler);
}
