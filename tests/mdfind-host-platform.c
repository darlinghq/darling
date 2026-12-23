/* Stands in for src/mdfind/platform.c on the host: a property list is a file
 * that says "id:<identifier>" or "none"; anything else is not one. */
#include "platform.h"

#include <stdio.h>
#include <string.h>

int plist_identifier(const void* bytes, size_t length, char* identifier, size_t size) {
	if (length >= 4 && memcmp(bytes, "none", 4) == 0)
		return 0;
	if (length < 3 || memcmp(bytes, "id:", 3) != 0)
		return -1;
	snprintf(identifier, size, "%.*s", (int)(length - 3), (const char*)bytes + 3);
	identifier[strcspn(identifier, "\n")] = '\0';
	return 1;
}
