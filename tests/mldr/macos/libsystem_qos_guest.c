/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest of libsystem_qos.sh: the shared matrix against the private libSystem, freestanding. */
#define CASES_GUEST 1
typedef void *pthread_t;
struct sched_param { int sched_priority; char __opaque[4]; };
typedef struct { unsigned long __stack; int __detach; int __sched_policy; int __sched_prio; } pthread_attr_t;
extern int printf(const char *fmt, ...);
extern int *__error(void);
extern int pthread_create(pthread_t *t, const pthread_attr_t *a, void *(*fn)(void *), void *arg);
extern int pthread_join(pthread_t t, void **ret);
extern pthread_t pthread_self(void);
extern unsigned int pthread_mach_thread_np(pthread_t t);
extern int pthread_setschedparam(pthread_t t, int policy, const struct sched_param *param);
extern int pthread_qos_max_parallelism(unsigned int qos, unsigned long flags);
extern int _pthread_workloop_destroy(unsigned long long handle);
extern int fflush(void *);
extern void _exit(int);
#include "libsystem_qos_cases.h"

int main(void)
{
	cases_run();
	fflush(0);
	_exit(0);
	return 0;
}
