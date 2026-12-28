// SPDX-License-Identifier: GPL-3.0-only
// A program that never loads libobjc. libSystem looks for _objc_init at start-up; that lookup must not leave an error for the program's
// own first dlerror() to return.
#include <dlfcn.h>
#include <unistd.h>

int main(void)
{
	const char *e = dlerror();
	write(1, e ? "dlerror: set\n" : "dlerror: null\n", e ? 13 : 14);
	return 0;
}
