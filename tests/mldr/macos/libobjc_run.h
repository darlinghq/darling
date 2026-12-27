// SPDX-License-Identifier: GPL-3.0-only
// Shared by libobjc_run.m and libobjc_modes.m: the includes and an unbuffered print. A line the suite prints holds a result, never a pointer
// or a thread id, so the same line comes out of any correct runtime.
#ifndef LIBOBJC_RUN_H
#define LIBOBJC_RUN_H
#include <dlfcn.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static void out(const char *fmt, ...)
{
	char b[512];
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(b, sizeof b, fmt, ap);
	va_end(ap);
	if (n > 0) write(1, b, (size_t)n);
}
__attribute__((unused)) static void nap(long ns)
{
	struct timespec ts = { 0, ns };
	nanosleep(&ts, 0);
}

#endif
