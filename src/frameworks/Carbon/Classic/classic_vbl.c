/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_vbl.h. */
#include "classic_vbl.h"

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "classic_be.h"

#include "classic_callable.h"
#include "classic_glue.h"
#include "classic_toolbox.h"

/* uppVBLProcInfo: a register-based routine with one parameter, the task, in A0 (Mixed Mode: kRegisterBased, a four byte parameter in the
   register code of A0 = 4) */
enum { VBL_PROC_INFO = 0x9802, TICK_NS = 16625000 };  /* 60.15 Hz */
/* A slot interrupt routine: register based, the parameter (sqParm) in A1 (register code 5), a four byte result in D0 */
enum { SINT_PROC_INFO = 0xB832 };
/* The slot interrupt queue element (Inside Macintosh: Devices, "Slot Manager", SQElem): sqLink, sqType, sqPrio, sqAddr, sqParm */
enum { SQ_PRIO = 6, SQ_ADDR = 8, SQ_PARM = 12, SQ_SIZE = 16, SINT_MAX = 32 };

static const struct classic_glue_env *vbl_env;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int timer_on;
static pthread_t thread;
static unsigned timer_gen;  /* the tick thread that is current: one that was stopped may still be asleep when the next one starts */
static void (*retrace_on)(int);
static void (*retrace_tick)(void);
/* what keeps the tick going: the VBL queue has tasks (the Toolbox state's timer), the slot interrupt queue has elements */
static int tb_timer;
static uint32_t sint[SINT_MAX];  /* the elements, guest addresses, highest priority first */
static unsigned nsint;

void classic_vbl_bind(const struct classic_glue_env *env)
{
	vbl_env = env;
}

static uint8_t *tb_guest(void *ctx, uint32_t address, uint32_t length)
{
	const struct classic_glue_env *e = ctx;

	/* The queue and the tasks hold addresses as the program passed them; with 24-bit addressing the high byte is not part of the address. */
	if (e->addr_mask)
		address &= e->addr_mask;
	if (address < CLASSIC_GLUE_LOWMEM_SIZE || (uint64_t)address + length > 0xFFFFFFFFull)
		return NULL;
	return cg_host(e, address);
}

/* Whether the task is still queued and its count is over: asked by call68k_irq once the routine may run, without the VBL lock (run_task let go of it) */
static int claim_task(void *ctx)
{
	uint32_t task = *(const uint32_t *)ctx;
	struct classic_tb_env env = { .ctx = (void *)vbl_env, .guest = tb_guest };
	int claimed;
	const char *m;

	pthread_mutex_lock(&lock);
	m = classic_tb_vbl_claim(classic_tb_process(), &env, task, &claimed);
	pthread_mutex_unlock(&lock);
	if (m != NULL) {
		fprintf(stderr, "classic_vbl: %s\n", m);
		abort();
	}
	return claimed;
}

static int run_task(void *ctx, uint32_t task, uint32_t proc)
{
	const struct classic_glue_env *e = classic_callable_enter();  /* the run's end waits until this thread has left (classic_callable_end) */
	uint32_t args[1] = { task }, result = 0;

	(void)ctx;
	if (e == NULL)
		return 0;
	if (e->call68k_irq == NULL || proc == 0) {
		classic_callable_leave();
		return 0;
	}
	pthread_mutex_unlock(&lock);   /* the task may install or remove tasks itself */
	e->call68k_irq(e->call_ctx, proc, VBL_PROC_INFO, args, NULL, 0, &result, claim_task, &task);
	classic_callable_leave();
	pthread_mutex_lock(&lock);
	return 1;
}

static int sint_queued(uint32_t element)
{
	for (unsigned i = 0; i < nsint; i++)
		if (sint[i] == element)
			return 1;
	return 0;
}

/* Whether the element is still queued, asked once its routine may run (call68k_irq), without the VBL lock */
static int sint_still_queued(void *ctx)
{
	int queued;

	pthread_mutex_lock(&lock);
	queued = sint_queued(*(const uint32_t *)ctx);
	pthread_mutex_unlock(&lock);
	return queued;
}

/* Runs the routine of every element of the slot interrupt queue, called with the lock held. The queue may change while a routine runs (the lock
   is let go), so the elements are taken from a copy and each is checked again before its routine runs. */
static void run_slot_interrupts(void)
{
	uint32_t copy[SINT_MAX];
	unsigned n = nsint;

	memcpy(copy, sint, n * sizeof copy[0]);
	for (unsigned i = 0; i < n; i++) {
		uint32_t element = copy[i], proc, args[1], result = 0;
		const uint8_t *q;
		const struct classic_glue_env *e;

		if (!sint_queued(element) || (q = tb_guest((void *)vbl_env, element, SQ_SIZE)) == NULL)
			continue;
		proc = classic_get32(q + SQ_ADDR);
		args[0] = classic_get32(q + SQ_PARM);
		if (proc == 0 || (e = classic_callable_enter()) == NULL)
			continue;
		if (e->call68k_irq != NULL) {
			pthread_mutex_unlock(&lock);
			e->call68k_irq(e->call_ctx, proc, SINT_PROC_INFO, args, NULL, 0, &result, sint_still_queued, &element);
			pthread_mutex_lock(&lock);
		}
		classic_callable_leave();
	}
}

int64_t classic_vbl_next(int64_t due, int64_t now)
{
	due += TICK_NS;
	if (due < now)
		due += (now - due + TICK_NS - 1) / TICK_NS * TICK_NS;
	return due;
}

static int64_t now_ns(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (int64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

void classic_vbl_set_retrace(void (*on)(int), void (*tick)(void))
{
	retrace_on = on;
	retrace_tick = tick;
}

static void *tick_thread(void *arg)
{
	struct classic_tb_env env = { .ctx = (void *)vbl_env, .guest = tb_guest };
	int64_t due = now_ns();
	const unsigned gen = (unsigned)(uintptr_t)arg;

	pthread_mutex_lock(&lock);
	while (timer_on && gen == timer_gen) {
		int64_t now = now_ns(), wait;

		due = classic_vbl_next(due, now);
		wait = due - now;
		pthread_mutex_unlock(&lock);
		if (wait > 0) {
			const struct timespec ts = { (time_t)(wait / 1000000000), (long)(wait % 1000000000) };

			nanosleep(&ts, NULL);
		}
		pthread_mutex_lock(&lock);
		if (gen != timer_gen)
			break;
		if (timer_on && tb_timer)
			classic_tb_vbl_tick(classic_tb_process(), &env, run_task, (void *)vbl_env);
		if (timer_on && nsint)
			run_slot_interrupts();
		/* after the tasks: the hardware reads what they have just put in the buffer */
		if (timer_on && gen == timer_gen && retrace_tick != NULL) {
			pthread_mutex_unlock(&lock);
			retrace_tick();
			pthread_mutex_lock(&lock);
		}
	}
	pthread_mutex_unlock(&lock);
	return NULL;
}

/* Starts the thread while a queue needs the tick, stops it when none does; called with the lock held */
static int update_timer(void)
{
	int want = tb_timer || nsint;

	if (want && !timer_on) {
		timer_on = 1;
		if (pthread_create(&thread, NULL, tick_thread, (void *)(uintptr_t)++timer_gen) != 0) {
			timer_on = 0;
			return 0;
		}
		pthread_detach(thread);
		if (retrace_on != NULL)
			retrace_on(1);
	} else if (!want && timer_on) {
		timer_on = 0;
		if (retrace_on != NULL)
			retrace_on(0);
	}
	return 1;
}

/* The environment's timer for the VBL queue */
static int vbl_timer(void *ctx, int on)
{
	(void)ctx;
	tb_timer = on;
	if (!update_timer()) {
		tb_timer = 0;
		return 0;
	}
	return 1;
}

/* task is the address as the program passed it, which is what goes in the queue: a program may look for its own A0 there */
static int16_t queue_call(uint32_t task, int install)
{
	struct classic_tb_env env = { .ctx = (void *)vbl_env, .guest = tb_guest, .timer = vbl_timer };
	int32_t err = 0;
	const char *m;

	if (vbl_env == NULL || tb_guest((void *)vbl_env, task, 1) == NULL)
		return -50;
	pthread_mutex_lock(&lock);
	if (install)
		m = classic_tb_vinstall(classic_tb_process(), &env, task, &err);
	else
		m = classic_tb_vremove(classic_tb_process(), &env, task, &err);
	pthread_mutex_unlock(&lock);
	return m != NULL ? (int16_t)-50 : (int16_t)err;
}

int16_t classic_VInstall(uint32_t task)
{
	return queue_call(task, 1);
}

int16_t classic_VRemove(uint32_t task)
{
	return queue_call(task, 0);
}

/* The traps take the address in A0 and answer in D0. They read the register themselves: a translated pointer argument loses the high byte.
   GUESS C108: the slot VBL queues are the one VBL queue, whatever the slot, so SlotVInstall and SlotVRemove are the same calls. */
void classic_VInstallTrap(const struct classic_glue_env *e, struct classic_regs *r)
{
	cg_set_d(r, 0, (uint32_t)classic_VInstall(cg_a(r, 0)));
	cg_rts(e, r, 0);
}

void classic_VRemoveTrap(const struct classic_glue_env *e, struct classic_regs *r)
{
	cg_set_d(r, 0, (uint32_t)classic_VRemove(cg_a(r, 0)));
	cg_rts(e, r, 0);
}

/* GUESS C108: a slot interrupt element of any slot runs at the tick; an element is queued once (installing it again moves it to its priority) */
int16_t classic_SIntInstall(void *element, int16_t slot)
{
	uint32_t at;
	const uint8_t *q;
	unsigned i, j;
	int16_t err = 0;

	(void)slot;
	if (vbl_env == NULL || element == NULL || (q = tb_guest((void *)vbl_env, at = cg_guest(vbl_env, element), SQ_SIZE)) == NULL)
		return -50;  /* paramErr */
	pthread_mutex_lock(&lock);
	for (i = 0; i < nsint && sint[i] != at; i++)
		;
	if (i < nsint) {
		memmove(sint + i, sint + i + 1, (nsint - i - 1) * sizeof sint[0]);
		nsint--;
	}
	if (nsint == SINT_MAX) {
		err = -108;  /* memFullErr: no room for another element */
	} else {
		/* sqPrio: the low byte is the priority, higher first (Inside Macintosh: Devices) */
		for (i = 0; i < nsint; i++) {
			const uint8_t *other = tb_guest((void *)vbl_env, sint[i], SQ_SIZE);

			if (other == NULL || (other[SQ_PRIO + 1] < q[SQ_PRIO + 1]))
				break;
		}
		for (j = nsint; j > i; j--)
			sint[j] = sint[j - 1];
		sint[i] = at;
		nsint++;
		if (!update_timer()) {
			memmove(sint + i, sint + i + 1, (nsint - i - 1) * sizeof sint[0]);
			nsint--;
			err = -108;
		}
	}
	pthread_mutex_unlock(&lock);
	return err;
}

int16_t classic_SIntRemove(void *element, int16_t slot)
{
	uint32_t at;
	unsigned i;

	(void)slot;
	if (vbl_env == NULL || element == NULL)
		return -50;
	at = cg_guest(vbl_env, element);
	pthread_mutex_lock(&lock);
	for (i = 0; i < nsint && sint[i] != at; i++)
		;
	if (i < nsint) {
		memmove(sint + i, sint + i + 1, (nsint - i - 1) * sizeof sint[0]);
		nsint--;
		update_timer();
	}
	pthread_mutex_unlock(&lock);
	/* Inside Macintosh lists noErr as the only result */
	return 0;
}
