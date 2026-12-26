/* SPDX-License-Identifier: GPL-3.0-only */
/* Host probe of cxa_demangle.sh: the shared matrix against the live macOS libc++abi. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern char *__cxa_demangle(const char *, char *, size_t *, int *);
#include CORPUS_INC
#include "cxa_demangle_cases.h"

int main(void)
{
	cases_run();
	return 0;
}
