/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest of libsystem_zone.sh: the shared matrix against the private libSystem, freestanding, with the private libc headers. */
#include <malloc/malloc.h>
#include <pthread.h>
#include <sys/mman.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int *__error(void);
extern void _exit(int);
#include "libsystem_zone_cases.h"

int main(void)
{
	zc_race();
	zc_cases();
	fflush(0);
	_exit(0);
	return 0;
}
