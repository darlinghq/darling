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
#else
extern void _MixedModeSetCallableHook(const struct callable_hook *hook);
#endif

enum { MAX_ROUTINES = 64 };

static struct {
	pthread_mutex_t lock;
	struct { uint32_t proc; void *native; } entry[MAX_ROUTINES];
	unsigned n;
	const struct classic_glue_env *env;
} reg = { .lock = PTHREAD_MUTEX_INITIALIZER };

/* Whether the address is memory of the 68k program that no native code can be in: the engine says (classic_glue_env.is_68k_address, which takes
   the engine lock: this runs on Timer's service thread); once the engine has ended, nothing is */
static int in_68k_memory(uint32_t address)
{
	int (*is_68k)(void *, uint32_t) = reg.env != NULL ? reg.env->is_68k_address : NULL;
	void *ctx = reg.env != NULL ? reg.env->call_ctx : NULL;

	return is_68k != NULL && ctx != NULL && is_68k(ctx, address);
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
	if (key <= UINT32_MAX && in_68k_memory((uint32_t)key)) {
		fprintf(stderr, "LaunchCFMApp: the Toolbox was given the 68k routine at 0x%08x, which no Time Manager or Notification Manager call registered\n",
			(unsigned)key);
		fflush(stderr);
		exit(CLASSIC_EXIT_FAILURE);
	}
	return proc;
}

void classic_callable_install(const struct classic_glue_env *env)
{
	static const struct callable_hook hook = { NULL, callable };

	reg.env = env;
	_MixedModeSetCallableHook(&hook);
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
