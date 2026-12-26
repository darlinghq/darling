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
#include "libsystem_zone_cases.h"

int main(void)
{
	zc_race();
	zc_cases();
	return 0;
}
