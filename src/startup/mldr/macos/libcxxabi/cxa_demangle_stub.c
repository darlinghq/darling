// SPDX-License-Identifier: GPL-3.0-only
// Minimal __cxa_demangle stub: sets *status = -1 (memory alloc failure, Itanium ABI 3.4) and returns NULL.
#include <stddef.h>

__attribute__((__visibility__("default")))
char *__cxa_demangle(const char *mangled_name, char *output_buffer, size_t *length, int *status)
{
	(void)mangled_name;
	(void)output_buffer;
	(void)length;
	if (status) *status = -1;
	return NULL;
}
