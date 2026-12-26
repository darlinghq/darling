/* SPDX-License-Identifier: GPL-3.0-only */
/* Host probe: the shared malloc zone matrix against the live macOS libSystem. */
#include <errno.h>
#include <malloc/malloc.h>
#include <pthread.h>
#include <sys/mman.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __error() (&errno)
#ifdef ZC_FIRST
#define ZC_FIRST_ONLY 1
#else
#define ZC_FIRST_ONLY 0
#endif
#include "libsystem_zone_cases.h"

int main(void)
{
	/* -DZC_FIRST: only the first-use case, in a process where nothing has touched a zone yet */
	if (ZC_FIRST_ONLY) {
		zc_first();
	} else {
		zc_race();
		zc_cases();
	}
	return 0;
}
