/* SPDX-License-Identifier: GPL-3.0-only */
/* Host unit test of the thread table in libsystem_thread.c (linked in, with a fake thread service): eight threads register at the same moment,
 * 300 rounds, and each must find itself in the table while all eight are live. Prints "thread table ok". */
#include <mach/mach.h>
#include <pthread.h>
#include <stdio.h>

struct service { int (*create)(void **, void *(*)(void *, void *), void *, void *, unsigned long); int (*join)(void *, void **); int (*detach)(void *); void (*exit)(void *); void *(*self)(void); };
extern void libsystem_thread_init(char **apple);
extern void *libsystem_thread_entry(void *fn, void *arg);
extern int libsystem_thread_registered(void);
void libsystem_tlv_thread_exit(void) {} /* the thread-local storage code is not linked into this test */
unsigned int libsystem_self_port(void) { return mach_task_self(); }
void libsystem_wait_word(volatile unsigned int *w, unsigned int v) { (void)w; (void)v; }
void libsystem_wake_word(volatile unsigned int *w, int n) { (void)w; (void)n; }

static void *fake_self(void) { return (void *)pthread_self(); }
static struct service fake = { 0, 0, 0, 0, fake_self };
enum { N = 8, ROUNDS = 300 };
static volatile int arrived, bad, round_no;

static void *body(void *a)
{
	(void)a;
	if (!libsystem_thread_registered()) __atomic_add_fetch(&bad, 1, __ATOMIC_SEQ_CST);
	__atomic_add_fetch(&arrived, 1, __ATOMIC_SEQ_CST);
	while (arrived < N * (round_no + 1)) {}
	if (!libsystem_thread_registered()) __atomic_add_fetch(&bad, 1, __ATOMIC_SEQ_CST); /* still there once all eight are live */
	return 0;
}
static volatile int go;
static void *start_gated(void *a)
{
	__atomic_add_fetch(&go, 1, __ATOMIC_SEQ_CST);
	while (go < N) {}
	return libsystem_thread_entry((void *)body, a);
}

int main(void)
{
	char apple[64], *vec[2] = { apple, 0 };
	snprintf(apple, sizeof apple, "thread_service=%lx", (unsigned long)&fake);
	libsystem_thread_init(vec);
	for (round_no = 0; round_no < ROUNDS; round_no++) {
		pthread_t t[N];
		go = 0;
		for (int i = 0; i < N; i++) pthread_create(&t[i], 0, start_gated, 0);
		for (int i = 0; i < N; i++) pthread_join(t[i], 0);
	}
	if (bad) { printf("FAIL: %d lookups of a registered thread failed\n", bad); return 1; }
	printf("thread table ok\n");
	return 0;
}
