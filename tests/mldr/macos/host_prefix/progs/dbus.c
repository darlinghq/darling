#include <stdio.h>
#include <dbus/dbus.h>
int main(void) {
	DBusError error;
	dbus_error_init(&error);
	puts("unexpected: returned");
	return 0;
}
