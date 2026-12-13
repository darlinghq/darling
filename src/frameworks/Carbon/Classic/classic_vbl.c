/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_vbl.h. */
#include "classic_vbl.h"

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "classic_callable.h"
#include "classic_glue.h"
#include "classic_toolbox.h"

/* uppVBLProcInfo: a register-based routine with one parameter, the task, in A0 (Mixed Mode: kRegisterBased, a four byte parameter in the
   register code of A0 = 4) */
enum { VBL_PROC_INFO = 0x9802, TICK_NS = 16625000 };  /* 60.15 Hz */

static const struct classic_glue_env *vbl_env;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int timer_on;
static pthread_t thread;

void classic_vbl_bind(const struct classic_glue_env *env)
{
	vbl_env = env;
}

static uint8_t *tb_guest(void *ctx, uint32_t address, uint32_t length)
{
	const struct classic_glue_env *e = ctx;

	/* the guest address as the 68k holds it (24-bit addressing keeps flag bits in the high byte of a pointer, which a task's address does not) */
	if (address < CLASSIC_GLUE_LOWMEM_SIZE || (uint64_t)address + length > 0xFFFFFFFFull)
		return NULL;
	return cg_host(e, address);
}

/* Whether the task is still queued: asked by call68k_irq once the routine may run, without the VBL lock (run_task let go of it) */
static int still_queued(void *ctx)
{
	uint32_t task = *(const uint32_t *)ctx;
	struct classic_tb_env env = { .ctx = (void *)vbl_env, .guest = tb_guest };
	int queued;
	const char *m;

	pthread_mutex_lock(&lock);
	m = classic_tb_vbl_queued(classic_tb_process(), &env, task, &queued);
	pthread_mutex_unlock(&lock);
	if (m != NULL) {
		fprintf(stderr, "classic_vbl: %s\n", m);
		abort();
	}
	return queued;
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
	e->call68k_irq(e->call_ctx, proc, VBL_PROC_INFO, args, NULL, 0, &result, still_queued, &task);
	classic_callable_leave();
	pthread_mutex_lock(&lock);
	return 1;
}

static void *tick_thread(void *arg)
{
	struct classic_tb_env env = { .ctx = (void *)vbl_env, .guest = tb_guest };
	const struct timespec tick = { 0, TICK_NS };

	(void)arg;
	pthread_mutex_lock(&lock);
	while (timer_on) {
		pthread_mutex_unlock(&lock);
		nanosleep(&tick, NULL);
		pthread_mutex_lock(&lock);
		if (timer_on)
			classic_tb_vbl_tick(classic_tb_process(), &env, run_task, (void *)vbl_env);
	}
	pthread_mutex_unlock(&lock);
	return NULL;
}

/* The environment's timer: starts or stops the thread */
static int vbl_timer(void *ctx, int on)
{
	(void)ctx;
	if (on && !timer_on) {
		timer_on = 1;
		if (pthread_create(&thread, NULL, tick_thread, NULL) != 0) {
			timer_on = 0;
			return 0;
		}
		pthread_detach(thread);
	} else if (!on) {
		timer_on = 0;
	}
	return 1;
}

static int16_t queue_call(void *task, int install)
{
	struct classic_tb_env env = { .ctx = (void *)vbl_env, .guest = tb_guest, .timer = vbl_timer };
	int32_t err = 0;
	const char *m;

	if (vbl_env == NULL || task == NULL)
		return -50;
	pthread_mutex_lock(&lock);
	if (install)
		m = classic_tb_vinstall(classic_tb_process(), &env, cg_guest(vbl_env, task), &err);
	else
		m = classic_tb_vremove(classic_tb_process(), &env, cg_guest(vbl_env, task), &err);
	pthread_mutex_unlock(&lock);
	return m != NULL ? (int16_t)-50 : (int16_t)err;
}

int16_t classic_VInstall(void *task)
{
	return queue_call(task, 1);
}

int16_t classic_VRemove(void *task)
{
	return queue_call(task, 0);
}

/* GUESS C108: the slot VBL queues are the one VBL queue, whatever the slot */
int16_t classic_SlotVInstall(void *task, int16_t slot)
{
	(void)slot;
	return queue_call(task, 1);
}

int16_t classic_SlotVRemove(void *task, int16_t slot)
{
	(void)slot;
	return queue_call(task, 0);
}
