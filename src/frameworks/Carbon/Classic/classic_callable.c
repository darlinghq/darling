/* SPDX-License-Identifier: GPL-3.0-only */
/* See classic_callable.h. */
#include "classic_callable.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#include "classic_glue.h"
#include "classic_launch.h"

/* the structure of CarbonCore's MixedModeCallable.h, which the launcher does not include (as cfm_native.c) */
struct callable_hook {
	void *ctx;
	void *(*callable)(void *ctx, void *proc);
};

#ifdef CLASSIC_LATE_BIND
#include "classic_late.h"

CLASSIC_LATE_VOID(_MixedModeSetCallableHook, (const struct callable_hook *hook), (hook))
#define set_hook(h) _MixedModeSetCallableHook(h)
#else
/* a host test that links no CarbonCore has no such function (weak), and installs nothing */
extern void _MixedModeSetCallableHook(const struct callable_hook *hook) __attribute__((weak));
#define set_hook(h) do { if (_MixedModeSetCallableHook != NULL) _MixedModeSetCallableHook(h); } while (0)
#endif

enum { MAX_ROUTINES = 64 };

static struct {
	pthread_mutex_t lock;
	struct { uint32_t proc; void *native; } entry[MAX_ROUTINES];
	unsigned n;
	pthread_cond_t idle;
	const struct classic_glue_env *env;
	unsigned users;  /* the threads that hold env (classic_callable_enter) */
	int ending;
} reg = { .lock = PTHREAD_MUTEX_INITIALIZER, .idle = PTHREAD_COND_INITIALIZER };

const struct classic_glue_env *classic_callable_enter(void)
{
	const struct classic_glue_env *env;

	pthread_mutex_lock(&reg.lock);
	env = reg.ending ? NULL : reg.env;
	if (env != NULL)
		reg.users++;
	pthread_mutex_unlock(&reg.lock);
	return env;
}

void classic_callable_leave(void)
{
	pthread_mutex_lock(&reg.lock);
	if (--reg.users == 0)
		pthread_cond_broadcast(&reg.idle);
	pthread_mutex_unlock(&reg.lock);
}

void classic_callable_end(void)
{
	pthread_mutex_lock(&reg.lock);
	reg.ending = 1;
	while (reg.users != 0)
		pthread_cond_wait(&reg.idle, &reg.lock);
	pthread_mutex_unlock(&reg.lock);
}

/* Whether the address is memory of the 68k program that no native code can be in: the engine says (classic_glue_env.is_68k_address, which takes
   the engine lock: this runs on Timer's service thread); once the engine has ended, nothing is */
static int in_68k_memory(uint32_t address)
{
	const struct classic_glue_env *env = classic_callable_enter();
	int yes;

	if (env == NULL)
		return 0;
	yes = env->is_68k_address != NULL && env->call_ctx != NULL && env->is_68k_address(env->call_ctx, address);
	classic_callable_leave();
	return yes;
}

/* A routine of a PowerPC fragment the 68k program loaded: what native code calls for it, else NULL */
static void *powerpc_routine(uint32_t address)
{
	const struct classic_glue_env *env = classic_callable_enter();
	void *native;

	if (env == NULL)
		return NULL;
	native = env->powerpc_callable != NULL && env->call_ctx != NULL ? env->powerpc_callable(env->call_ctx, address) : NULL;
	classic_callable_leave();
	return native;
}

static void *callable(void *ctx, void *proc)
{
	uintptr_t key = (uintptr_t)proc;
	void *native = NULL;
	unsigned i;

	(void)ctx;
	pthread_mutex_lock(&reg.lock);
	for (i = 0; i < reg.n; i++)
		if (reg.entry[i].proc == key && key <= UINT32_MAX) {
			native = reg.entry[i].native;
			break;
		}
	pthread_mutex_unlock(&reg.lock);
	if (native != NULL)
		return native;
	if (key <= UINT32_MAX && (native = powerpc_routine((uint32_t)key)) != NULL)
		return native;
	if (key <= UINT32_MAX && in_68k_memory((uint32_t)key)) {
		fprintf(stderr, "LaunchCFMApp: the Toolbox was given the 68k routine at 0x%08x, which no Time Manager or Notification Manager call registered\n",
			(unsigned)key);
		fflush(stderr);
		exit(CLASSIC_EXIT_FAILURE);
	}
	return proc;
}

void classic_callable_install(void)
{
	static const struct callable_hook hook = { NULL, callable };

	set_hook(&hook);
}

void classic_callable_begin(const struct classic_glue_env *env)
{
	pthread_mutex_lock(&reg.lock);
	reg.env = env;
	reg.ending = 0;
	pthread_mutex_unlock(&reg.lock);
}

void classic_callable_register_or_end(uint32_t proc, void *native)
{
	const char *why = classic_callable_register(proc, native);

	if (why != NULL) {
		fprintf(stderr, "LaunchCFMApp: %s\n", why);
		fflush(stderr);
		exit(CLASSIC_EXIT_FAILURE);
	}
}

const char *classic_callable_register(uint32_t proc, void *native)
{
	const char *why = NULL;
	unsigned i;

	pthread_mutex_lock(&reg.lock);
	for (i = 0; i < reg.n && reg.entry[i].proc != proc; i++)
		;
	if (i < reg.n) {
		if (reg.entry[i].native != native)
			why = "a 68k routine is registered as both a Time Manager task and a Notification Manager response";
	} else if (reg.n == MAX_ROUTINES) {
		why = "more than 64 different 68k routines are registered for the Time Manager and the Notification Manager";
	} else {
		reg.entry[reg.n].proc = proc;
		reg.entry[reg.n].native = native;
		reg.n++;
	}
	pthread_mutex_unlock(&reg.lock);
	return why;
}
