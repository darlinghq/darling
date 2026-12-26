/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest of cxa_demangle.sh: the shared matrix against the private libc++abi.dylib and libSystem, freestanding. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern char *__cxa_demangle(const char *, char *, size_t *, int *);
extern void _exit(int);
#include CORPUS_INC
#include "cxa_demangle_cases.h"

int main(void)
{
	cases_run();
	fflush(0);
	_exit(0);
	return 0;
}
