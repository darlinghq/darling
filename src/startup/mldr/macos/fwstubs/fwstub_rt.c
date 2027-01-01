// SPDX-License-Identifier: GPL-3.0-only
// fw_die of the stub libraries (see fwstub_rt.h): the only way out of a stub. Writes "STUB <library>: <what>\n" to stderr, then abort.
#include "fwstub_rt.h"

static fw_size_t put(char *b, fw_size_t n, fw_size_t max, const char *s)
{
	while (*s && n + 1 < max) b[n++] = *s++;
	return n;
}
__attribute__((noreturn, visibility("hidden"), noinline)) void fw_die(const char *lib, const char *a, const char *b, const char *c, const char *d)
{
	char buf[512]; fw_size_t n = 0, max = sizeof buf;
	n = put(buf, n, max, "STUB "); n = put(buf, n, max, lib); n = put(buf, n, max, ": ");
	n = put(buf, n, max, a); n = put(buf, n, max, b); n = put(buf, n, max, c); n = put(buf, n, max, d);
	buf[n++] = '\n';
	for (fw_size_t o = 0; o < n; ) { long w = write(2, buf + o, n - o); if (w <= 0) break; o += (fw_size_t)w; }
	abort();
	for (;;) ;
}
