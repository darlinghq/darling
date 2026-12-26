/* SPDX-License-Identifier: GPL-3.0-only */
/* Release -O2 arm64 guest exercising private libdispatch.dylib under dyld + launch. */
#include <dispatch/dispatch.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int g_once_count = 0;
static _Atomic int g_once_f_count = 0;
static int g_serial_order[8];
static int g_serial_idx = 0;
static _Atomic int g_conc_sum = 0;
static _Atomic int g_group_done = 0;
static _Atomic int g_group_notify = 0;
static _Atomic int g_timer_ticks = 0;
static _Atomic int g_wtimer_ticks = 0;
static _Atomic int g_sync_val = 0;
static _Atomic int g_block_val = 0;

static void
once_cb(void *ctx)
{
	(void)ctx;
	atomic_fetch_add(&g_once_f_count, 1);
}

static void
sync_cb(void *ctx)
{
	int v = *(int *)ctx;
	atomic_store(&g_sync_val, v);
}

static void
serial_order_cb(void *ctx)
{
	int v = (int)(intptr_t)ctx;
	if (g_serial_idx < 8) {
		g_serial_order[g_serial_idx++] = v;
	}
}

static void
conc_add_cb(void *ctx)
{
	int v = (int)(intptr_t)ctx;
	atomic_fetch_add(&g_conc_sum, v);
}

struct sem_ctx {
	dispatch_semaphore_t sem;
	_Atomic int flag;
};

static void *
sem_poster(void *arg)
{
	struct sem_ctx *sc = (struct sem_ctx *)arg;
	atomic_store(&sc->flag, 1);
	dispatch_semaphore_signal(sc->sem);
	return NULL;
}

int
main(void)
{
	/* 0. mach_absolute_time / mach_continuous_time snapshot for host drift check */
	uint64_t t_abs = mach_absolute_time();
	uint64_t t_cont = mach_continuous_time();
	printf("mach_times abs=%llu cont=%llu\n", (unsigned long long)t_abs, (unsigned long long)t_cont);
	fflush(stdout);

	/* 1. dispatch_once (block) + dispatch_once_f */
	static dispatch_once_t once_tok = 0;
	static dispatch_once_t once_f_tok = 0;
	for (int i = 0; i < 5; i++) {
		dispatch_once(&once_tok, ^{
			g_once_count++;
		});
		dispatch_once_f(&once_f_tok, NULL, once_cb);
	}
	int once_ok = (g_once_count == 1 && atomic_load(&g_once_f_count) == 1);
	printf("once_ok=%d count=%d fcount=%d\n", once_ok, g_once_count, atomic_load(&g_once_f_count));
	fflush(stdout);

	/* 2. dispatch_sync + dispatch_sync_f + block capture */
	dispatch_queue_t sq = dispatch_queue_create("com.darling.test.serial", DISPATCH_QUEUE_SERIAL);
	int arg = 42;
	dispatch_sync_f(sq, &arg, sync_cb);
	dispatch_sync(sq, ^{
		atomic_store(&g_block_val, 99);
	});
	int sync_ok = (sq != NULL && atomic_load(&g_sync_val) == 42 && atomic_load(&g_block_val) == 99);
	printf("sync_ok=%d val=%d bval=%d\n", sync_ok, atomic_load(&g_sync_val), atomic_load(&g_block_val));
	fflush(stdout);

	/* 3. dispatch_async serial FIFO ordering */
	dispatch_semaphore_t sdone = dispatch_semaphore_create(0);
	for (int i = 1; i <= 8; i++) {
		dispatch_async_f(sq, (void *)(intptr_t)i, serial_order_cb);
	}
	dispatch_async(sq, ^{
		dispatch_semaphore_signal(sdone);
	});
	long sret = dispatch_semaphore_wait(sdone, dispatch_time(DISPATCH_TIME_NOW, 5ULL * NSEC_PER_SEC));
	int order_ok = (sret == 0 && g_serial_idx == 8);
	for (int i = 0; i < 8 && order_ok; i++) {
		if (g_serial_order[i] != i + 1) {
			order_ok = 0;
		}
	}
	printf("serial_async_ok=%d idx=%d wait=%ld\n", order_ok, g_serial_idx, sret);
	fflush(stdout);

	/* 4. dispatch_async concurrent queue + dispatch_group */
	dispatch_queue_t cq = dispatch_queue_create("com.darling.test.concurrent", DISPATCH_QUEUE_CONCURRENT);
	dispatch_group_t grp = dispatch_group_create();
	dispatch_semaphore_t gsem = dispatch_semaphore_create(0);
	for (int i = 1; i <= 10; i++) {
		dispatch_group_enter(grp);
		dispatch_async(cq, ^{
			conc_add_cb((void *)(intptr_t)i);
			atomic_fetch_add(&g_group_done, 1);
			dispatch_group_leave(grp);
		});
	}
	dispatch_group_notify(grp, sq, ^{
		atomic_store(&g_group_notify, 1);
		dispatch_semaphore_signal(gsem);
	});
	long gwait = dispatch_group_wait(grp, dispatch_time(DISPATCH_TIME_NOW, 5ULL * NSEC_PER_SEC));
	long nwait = dispatch_semaphore_wait(gsem, dispatch_time(DISPATCH_TIME_NOW, 5ULL * NSEC_PER_SEC));
	int group_ok = (gwait == 0 && nwait == 0 &&
		atomic_load(&g_conc_sum) == 55 &&
		atomic_load(&g_group_done) == 10 &&
		atomic_load(&g_group_notify) == 1);
	printf("group_conc_ok=%d sum=%d done=%d notify=%d gwait=%ld nwait=%ld\n",
		group_ok, atomic_load(&g_conc_sum), atomic_load(&g_group_done),
		atomic_load(&g_group_notify), gwait, nwait);
	fflush(stdout);

	/* 5. dispatch_semaphore cross-thread wake + timeout */
	struct sem_ctx sc = {
		.sem = dispatch_semaphore_create(0),
		.flag = 0,
	};
	pthread_t th;
	int prc = pthread_create(&th, NULL, sem_poster, &sc);
	long w1 = (prc == 0) ? dispatch_semaphore_wait(sc.sem, dispatch_time(DISPATCH_TIME_NOW, 5ULL * NSEC_PER_SEC)) : -1;
	if (prc == 0) {
		pthread_join(th, NULL);
	}
	long w_to = dispatch_semaphore_wait(sc.sem, dispatch_time(DISPATCH_TIME_NOW, 20ULL * NSEC_PER_MSEC));
	int sem_ok = (prc == 0 && w1 == 0 && atomic_load(&sc.flag) == 1 && w_to == 49);
	printf("sem_ok=%d prc=%d w1=%ld flag=%d w_to=%ld\n", sem_ok, prc, w1, atomic_load(&sc.flag), w_to);
	fflush(stdout);

	/* 6. dispatch_data_create + dispatch_data_get_size + dispatch_data_create_map */
	static const char payload[] = "hello-dispatch";
	dispatch_data_t dd = dispatch_data_create(payload, sizeof(payload) - 1, NULL, DISPATCH_DATA_DESTRUCTOR_DEFAULT);
	size_t dsz = dd ? dispatch_data_get_size(dd) : 0;
	size_t msz = 0;
	const void *mbuf = NULL;
	dispatch_data_t mapped = dd ? dispatch_data_create_map(dd, &mbuf, &msz) : NULL;
	int data_ok = (dsz == sizeof(payload) - 1 && mapped != NULL &&
		msz == sizeof(payload) - 1 && mbuf != NULL &&
		memcmp(mbuf, payload, sizeof(payload) - 1) == 0);
	printf("data_ok=%d size=%zu msz=%zu\n", data_ok, dsz, msz);
	fflush(stdout);
	if (mapped) {
		dispatch_release(mapped);
	}
	if (dd) {
		dispatch_release(dd);
	}

	/* 7. dispatch_source timer (dispatch_time / mach_absolute_time) */
	dispatch_semaphore_t tsem = dispatch_semaphore_create(0);
	dispatch_source_t timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, sq);
	if (timer) {
		dispatch_source_set_timer(timer,
			dispatch_time(DISPATCH_TIME_NOW, 10ULL * NSEC_PER_MSEC),
			20ULL * NSEC_PER_MSEC,
			5ULL * NSEC_PER_MSEC);
		dispatch_source_set_event_handler(timer, ^{
			if (atomic_fetch_add(&g_timer_ticks, 1) + 1 == 3) {
				dispatch_source_cancel(timer);
				dispatch_semaphore_signal(tsem);
			}
		});
		dispatch_resume(timer);
	}
	long twait = timer ? dispatch_semaphore_wait(tsem, dispatch_time(DISPATCH_TIME_NOW, 3ULL * NSEC_PER_SEC)) : -1;
	int timer_ok = (timer != NULL && twait == 0 && atomic_load(&g_timer_ticks) == 3);
	printf("timer_ok=%d ticks=%d twait=%ld\n", timer_ok, atomic_load(&g_timer_ticks), twait);
	fflush(stdout);

	/* 8. dispatch_source timer (dispatch_walltime / mach_continuous_time) */
	dispatch_semaphore_t wtsem = dispatch_semaphore_create(0);
	dispatch_source_t wtimer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, sq);
	if (wtimer) {
		dispatch_source_set_timer(wtimer,
			dispatch_walltime(NULL, 10ULL * NSEC_PER_MSEC),
			20ULL * NSEC_PER_MSEC,
			5ULL * NSEC_PER_MSEC);
		dispatch_source_set_event_handler(wtimer, ^{
			if (atomic_fetch_add(&g_wtimer_ticks, 1) + 1 == 2) {
				dispatch_source_cancel(wtimer);
				dispatch_semaphore_signal(wtsem);
			}
		});
		dispatch_resume(wtimer);
	}
	long wtwait = wtimer ? dispatch_semaphore_wait(wtsem, dispatch_time(DISPATCH_TIME_NOW, 3ULL * NSEC_PER_SEC)) : -1;
	int wtimer_ok = (wtimer != NULL && wtwait == 0 && atomic_load(&g_wtimer_ticks) == 2);
	printf("wtimer_ok=%d wticks=%d wtwait=%ld\n", wtimer_ok, atomic_load(&g_wtimer_ticks), wtwait);
	fflush(stdout);

	dispatch_release(wtsem);
	if (wtimer) {
		dispatch_release(wtimer);
	}
	dispatch_release(tsem);
	if (timer) {
		dispatch_release(timer);
	}
	dispatch_release(sc.sem);
	dispatch_release(gsem);
	dispatch_release(grp);
	dispatch_release(sdone);
	dispatch_release(cq);
	dispatch_release(sq);

	if (!(once_ok && sync_ok && order_ok && group_ok && sem_ok && data_ok && timer_ok && wtimer_ok)) {
		return 1;
	}
	printf("ALL_OK=1\n");
	return 0;
}
