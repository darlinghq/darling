/* SPDX-License-Identifier: GPL-3.0-only */
/* See classic_tmgr.h. */
#include "classic_tmgr.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#include "classic_be.h"
#include "classic_callable.h"
#include "classic_glue.h"
#include "classic_launch.h"

#ifdef CLASSIC_LATE_BIND
#include "classic_late.h"

CLASSIC_LATE_VOID(InsTime, (void *task), (task))
CLASSIC_LATE_VOID(InsXTime, (void *task), (task))
CLASSIC_LATE_VOID(PrimeTime, (void *task, long count), (task, count))
CLASSIC_LATE_VOID(RmvTime, (void *task), (task))
#else
/* Darling's, declared as the generated glue declares what it calls */
extern void InsTime(void *task);
extern void InsXTime(void *task);
extern void PrimeTime(void *task, long count);
extern void RmvTime(void *task);
#endif

/* the TMTask: qLink 0, qType 4, tmAddr 6, tmCount 10 (P-55, 57, 64, 73); the active flag is bit 15 of qType (P-56) */
enum { TM_QTYPE = 4, TM_ADDR = 6, TM_COUNT = 10, TM_ACTIVE = 0x8000 };
/* uppTimerProcInfo (GUESS C120): a register-based routine with one four-byte parameter, the task, in A1 */
enum { TM_PROC_INFO = 0xB802 };

/* The one fire that is in flight (Timer has one service thread): RmvTime of its record cancels it while it waits for interrupts to be unmasked */
static struct {
	pthread_mutex_t lock;
	const void *record;
	int cancelled;
} flight = { .lock = PTHREAD_MUTEX_INITIALIZER };

static void refused(const char *why)
{
	fprintf(stderr, "LaunchCFMApp: %s\n", why);
	fflush(stderr);
	exit(CLASSIC_EXIT_FAILURE);
}

static void register_routine(void *task)
{
	uint32_t proc = classic_get32((uint8_t *)task + TM_ADDR);
	const char *why;

	if (proc != 0 && (why = classic_callable_register(proc, (void *)classic_tm_fire)) != NULL)
		refused(why);
}

static int still_wanted(void *ctx)
{
	int wanted;

	(void)ctx;
	pthread_mutex_lock(&flight.lock);
	wanted = !flight.cancelled;
	pthread_mutex_unlock(&flight.lock);
	return wanted;
}

/* What Timer's service thread calls for a registered routine (classic_callable): runs the 68k routine with the task in A1, at interrupt level
   (classic_glue_env.call68k_irq). The thread holds no lock of Darling's. A no-op once the engine has ended. */
void classic_tm_fire(void *task)
{
	const struct classic_glue_env *env = classic_callable_enter();
	uint32_t args[1], result = 0;

	if (env == NULL)
		return;
	if (env->call68k_irq != NULL && env->call_ctx != NULL) {
		args[0] = cg_guest(env, task);
		pthread_mutex_lock(&flight.lock);
		flight.record = task;
		flight.cancelled = 0;
		pthread_mutex_unlock(&flight.lock);
		(void)env->call68k_irq(env->call_ctx, classic_get32((uint8_t *)task + TM_ADDR), TM_PROC_INFO, args, NULL, 0, &result, still_wanted, NULL);
		pthread_mutex_lock(&flight.lock);
		flight.record = NULL;
		pthread_mutex_unlock(&flight.lock);
	}
	classic_callable_leave();
}

static void install(void *task)
{
	if (task != NULL) {
		register_routine(task);
		classic_put16((uint8_t *)task + TM_QTYPE, classic_get16((uint8_t *)task + TM_QTYPE) & ~TM_ACTIVE);  /* P-66, 67; Darling's leaves the bit */
	}
}

void classic_InsTime(void *task)
{
	install(task);
	InsTime(task);
}

void classic_InsXTime(void *task)
{
	install(task);  /* tmWakeUp and tmReserved are the application's to use (P-57), not written */
	InsXTime(task);
}

void classic_PrimeTime(void *task, int32_t count)
{
	if (task != NULL)
		register_routine(task);  /* tmAddr may have changed since InsTime (P-66) */
	PrimeTime(task, count);
}

void classic_RmvTime(void *task)
{
	if (task == NULL) {
		RmvTime(task);
		return;
	}
	pthread_mutex_lock(&flight.lock);
	if (flight.record == task)
		flight.cancelled = 1;
	pthread_mutex_unlock(&flight.lock);
	classic_put32((uint8_t *)task + TM_COUNT, 0);  /* GUESS C116: Darling's overwrites it only for a task it finds queued (Timer.cpp:188) */
	RmvTime(task);
}
