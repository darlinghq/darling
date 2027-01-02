/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of the converter that gives Darling's Time Manager and Notification Manager the routines of a 68k program (plan task T2,
   classic_callable.c): the hook that the launcher installs, the registry behind it, and the end of the run for a 68k address nobody registered. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <sys/wait.h>
#include <unistd.h>

#include "classic_callable.h"
#include "classic_glue.h"
#include "classic_launch.h"
#include "classic_test.h"

/* what CarbonCore's MixedModeCallable.h declares; the test is the CarbonCore that takes the hook */
struct callable_hook {
	void *ctx;
	void *(*callable)(void *ctx, void *proc);
};

static struct callable_hook hook;
static unsigned installs;

void _MixedModeSetCallableHook(const struct callable_hook *h)
{
	hook = *h;
	installs++;
}

/* The registry's lock is counted, so that a call that does not take it is seen (a race that loses an entry shows only now and then) */
static unsigned locks;

int pthread_mutex_lock(pthread_mutex_t *m)
{
	static int (*real)(pthread_mutex_t *);

	if (real == NULL)
		real = (int (*)(pthread_mutex_t *))dlsym(RTLD_NEXT, "pthread_mutex_lock");
	__atomic_fetch_add(&locks, 1, __ATOMIC_RELAXED);
	return real(m);
}

static volatile int ended;

static void *end_thread(void *p)
{
	(void)p;
	classic_callable_end();
	ended = 1;
	return NULL;
}

static void *convert(uintptr_t proc) { return hook.callable(hook.ctx, (void *)proc); }

static void tm_fire(void) {}
static void nm_respond(void) {}

#define STACK_AT 0x00800000u
#define SEG_AT 0x00900000u

/* the engine's answer: the 68k program's memory is a region at STACK_AT and a segment at SEG_AT */
static int is_68k(void *ctx, uint32_t address)
{
	(void)ctx;
	return (address - STACK_AT < 0x1000u) || (address - SEG_AT < 0x100u);
}

enum { THREADS = 8, PER_THREAD = 7 };
/* what a barrier does, which macOS has none of: the threads go on when all of them have come */
static struct { pthread_mutex_t lock; pthread_cond_t all; unsigned come; } start = { PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0 };

static void start_together(void)
{
	pthread_mutex_lock(&start.lock);
	if (++start.come == THREADS)
		pthread_cond_broadcast(&start.all);
	while (start.come < THREADS)
		pthread_cond_wait(&start.all, &start.lock);
	pthread_mutex_unlock(&start.lock);
}

static void *register_run(void *arg)
{
	uint32_t base = (uint32_t)(uintptr_t)arg, i;
	unsigned bad = 0;

	start_together();
	for (i = 0; i < PER_THREAD; i++)
		bad += classic_callable_register(base + 2 * i, (void *)tm_fire) != NULL;
	return (void *)(uintptr_t)bad;
}

/* The hook with this address, in a child that the run ends: its exit status, -1 if it did not exit */
static int exit_status_of(uintptr_t proc)
{
	pid_t pid;
	int status;

	fflush(stdout);
	pid = fork();
	if (pid == 0) {
		freopen("/dev/null", "w", stderr);
		(void)convert(proc);
		_exit(77);
	}
	waitpid(pid, &status, 0);
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

int main(void)
{
	static struct classic_glue_env env = { .is_68k_address = is_68k, .call_ctx = &env };
	pthread_t th[THREADS];
	unsigned i, n, lost = 0;
	void *bad;
	const char *why;

	classic_callable_install();
	classic_callable_begin(&env);
	CHECK("the launcher installs the hook", installs == 1 && hook.callable != NULL);

	CHECK("NULL stays NULL", convert(0) == NULL);
	CHECK("a pointer nobody registered, outside the program's memory, is returned unchanged", convert(0x70001234u) == (void *)0x70001234u);
	CHECK("a registered routine gives its native function", classic_callable_register(0x1000, (void *)tm_fire) == NULL);
	n = locks;
	CHECK("and the conversion takes the registry's lock once", convert(0x1000) == (void *)tm_fire && locks == n + 1);
	n = locks;
	(void)classic_callable_register(0x1000, (void *)tm_fire);
	CHECK("a registration takes the registry's lock once", locks == n + 1);
	CHECK("the same routine registered again with the same function is no change", classic_callable_register(0x1000, (void *)tm_fire) == NULL
		&& convert(0x1000) == (void *)tm_fire);
	why = classic_callable_register(0x1000, (void *)nm_respond);
	CHECK("a routine registered as both kinds is refused with a message", why != NULL && strstr(why, "both") != NULL);
	CHECK("and keeps its first function", convert(0x1000) == (void *)tm_fire);
	CHECK("the key is the raw value: a flag byte makes another routine", convert(0x80001000u) == (void *)0x80001000u);
	CHECK("a 68k address of the stack region nobody registered ends the run", exit_status_of(STACK_AT + 0x10) == CLASSIC_EXIT_FAILURE);
	CHECK("so does one of a loaded code segment", exit_status_of(SEG_AT + 0x10) == CLASSIC_EXIT_FAILURE);
	env.is_68k_address = NULL;
	CHECK("with no engine, an unregistered address is returned unchanged", convert(STACK_AT + 0x30) == (void *)(uintptr_t)(STACK_AT + 0x30));
	env.is_68k_address = is_68k;
	CHECK("a registered routine of the program's memory is converted, the run goes on", classic_callable_register(STACK_AT + 0x20, (void *)nm_respond) == NULL
		&& convert(STACK_AT + 0x20) == (void *)nm_respond);

	/* eight threads register 7 different routines each, started together: none is lost */
	for (i = 0; i < THREADS; i++)
		pthread_create(&th[i], NULL, register_run, (void *)(uintptr_t)(0x10000 + 0x100 * i));
	for (i = 0; i < THREADS; i++) {
		pthread_join(th[i], &bad);
		lost += (unsigned)(uintptr_t)bad;
	}
	CHECK("registering from eight threads is accepted", lost == 0);
	for (i = 0, n = 0; i < THREADS; i++) {
		unsigned k;

		for (k = 0; k < PER_THREAD; k++)
			n += convert(0x10000 + 0x100 * i + 2 * k) == (void *)tm_fire;
	}
	CHECK("and loses no entry", n == THREADS * PER_THREAD);

	/* 58 routines are registered (0x1000, STACK_AT + 0x20 and 56): six more fill the 64, the 65th is refused */
	for (i = 0, n = 0; i < 6; i++)
		n += classic_callable_register(0x3001 + i, (void *)tm_fire) == NULL;
	CHECK("the 59th to the 64th routine are accepted", n == 6);
	why = classic_callable_register(0x3003 + 6, (void *)tm_fire);
	CHECK("the 65th is refused with a message", why != NULL && strstr(why, "64") != NULL);
	CHECK("and is not found", convert(0x3009) == (void *)0x3009);
	CHECK("a routine that is already registered can still be registered again", classic_callable_register(0x3002, (void *)tm_fire) == NULL);

	/* the environment is held by a thread until it leaves; the end waits for it, and nothing enters after */
	CHECK("a thread enters while the engine runs", classic_callable_enter() == &env);
	pthread_create(&th[0], NULL, end_thread, NULL);
	usleep(100000);
	CHECK("the end waits for the thread that holds the environment", !ended);
	classic_callable_leave();
	pthread_join(th[0], NULL);
	CHECK("and goes on when it has left", ended);
	CHECK("no thread enters after the end", classic_callable_enter() == NULL);

	printf("%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
