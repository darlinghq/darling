/* SPDX-License-Identifier: GPL-3.0-only */
/* Host probe: the shared QoS/workloop/setschedparam matrix against the live macOS libSystem. */
#include <pthread.h>
#include <stdio.h>

extern int pthread_qos_max_parallelism(unsigned int qos, unsigned long flags);
extern int _pthread_workloop_destroy(unsigned long long handle);
#include <errno.h>
#define __error() (&errno)
#include "libsystem_qos_cases.h"

int main(void)
{
	cases_run();
	return 0;
}
