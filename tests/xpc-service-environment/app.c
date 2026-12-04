// An application's XPC service bundle may give the service environment variables (XPCService > EnvironmentVariables,
// string values): the service sees them. The service answers with the values of the variables it was told about.
#include <xpc/xpc.h>
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
	xpc_connection_t connection = xpc_connection_create("org.example.xpcenv.service", NULL);
	xpc_connection_set_event_handler(connection, ^(xpc_object_t event) {});
	xpc_connection_resume(connection);
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	xpc_object_t reply = xpc_connection_send_message_with_reply_sync(connection, message);
	int failures = 0;
	if (xpc_get_type(reply) != XPC_TYPE_DICTIONARY) {
		printf("FAIL: no reply from the service\n");
		return 1;
	}
	const char *first = xpc_dictionary_get_string(reply, "first");
	const char *second = xpc_dictionary_get_string(reply, "second");
	const char *number = xpc_dictionary_get_string(reply, "number");
	if (!first || strcmp(first, "value one") != 0) { printf("FAIL: first = %s\n", first ? first : "(unset)"); failures++; }
	if (!second || strcmp(second, "two=2") != 0) { printf("FAIL: second = %s\n", second ? second : "(unset)"); failures++; }
	if (number && *number) { printf("FAIL: a non-string value became %s\n", number); failures++; }
	if (!failures) printf("PASS\n");
	return failures != 0;
}
