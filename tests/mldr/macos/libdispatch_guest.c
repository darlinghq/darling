/* SPDX-License-Identifier: GPL-3.0-only */
/* Release -O2 arm64 guest exercising private libdispatch.dylib under dyld + launch. */
#include <dispatch/dispatch.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/message.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct dispatch_mach_s *dm_chan_t;
typedef struct dispatch_mach_msg_s *dm_msg_t;

enum {
	DM_CONNECTED = 1,
	DM_MESSAGE_RECEIVED = 2,
	DM_MESSAGE_SENT = 3,
	DM_DISCONNECTED = 7,
	DM_CANCELED = 8,
};

extern dm_msg_t dispatch_mach_msg_create(mach_msg_header_t *msg, size_t size,
	unsigned int destructor, mach_msg_header_t **msg_ptr);
extern mach_msg_header_t *dispatch_mach_msg_get_msg(dm_msg_t msg, size_t *size_ptr);
extern dm_chan_t dispatch_mach_create_f(const char *label, dispatch_queue_t q, void *ctx,
	void (*handler)(void *ctx, unsigned long reason, dm_msg_t msg, int error));
extern void dispatch_mach_connect(dm_chan_t ch, mach_port_t recv, mach_port_t send, dm_msg_t checkin);
extern void dispatch_mach_send(dm_chan_t ch, dm_msg_t msg, mach_msg_option_t options);
extern dm_msg_t dispatch_mach_send_and_wait_for_reply(dm_chan_t ch, dm_msg_t msg, mach_msg_option_t options);
extern void dispatch_mach_cancel(dm_chan_t ch);

struct dm_test_msg {
	mach_msg_header_t hdr;
	uint32_t value;
};

struct dm_ctx {
	dm_chan_t ch;
	dispatch_semaphore_t async_sem;
	dispatch_semaphore_t cancel_sem;
	_Atomic int connected;
	_Atomic int sent;
	_Atomic int async_recv;
	_Atomic int rpc_recv;
	_Atomic int canceled;
};

static void
dm_handler(void *ctx, unsigned long reason, dm_msg_t msg, int error)
{
	struct dm_ctx *dc = (struct dm_ctx *)ctx;
	(void)error;
	if (reason == DM_CONNECTED) {
		atomic_store(&dc->connected, 1);
	} else if (reason == DM_MESSAGE_SENT) {
		atomic_fetch_add(&dc->sent, 1);
	} else if (reason == DM_MESSAGE_RECEIVED && msg != NULL) {
		size_t sz = 0;
		mach_msg_header_t *hdr = dispatch_mach_msg_get_msg(msg, &sz);
		if (hdr && sz >= sizeof(struct dm_test_msg)) {
			struct dm_test_msg *tm = (struct dm_test_msg *)hdr;
			if (hdr->msgh_id == 0x101 && tm->value == 0x12345678u) {
				atomic_store(&dc->async_recv, 1);
				dispatch_semaphore_signal(dc->async_sem);
			} else if (hdr->msgh_id == 0x102 && tm->value == 0x11223344u) {
				atomic_store(&dc->rpc_recv, 1);
				struct dm_test_msg rep;
				memset(&rep, 0, sizeof(rep));
				rep.hdr.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
				rep.hdr.msgh_size = sizeof(rep);
				rep.hdr.msgh_remote_port = hdr->msgh_remote_port;
				rep.hdr.msgh_local_port = MACH_PORT_NULL;
				rep.hdr.msgh_id = 0x202;
				rep.value = tm->value ^ 0x0f0f0f0fu;
				dm_msg_t rmsg = dispatch_mach_msg_create(&rep.hdr, sizeof(rep), 0, NULL);
				if (rmsg) {
					dispatch_mach_send(dc->ch, rmsg, 0);
					dispatch_release(rmsg);
				}
			}
		}
	} else if (reason == DM_CANCELED) {
		atomic_store(&dc->canceled, 1);
		dispatch_semaphore_signal(dc->cancel_sem);
	}
}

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

	/* 9. dispatch_mach real src/mach.c: connect, async send/recv, sync RPC (special reply port), cancel */
	mach_port_t self = mach_task_self();
	mach_port_t dm_port = MACH_PORT_NULL;
	kern_return_t mkr1 = mach_port_allocate(self, MACH_PORT_RIGHT_RECEIVE, &dm_port);
	kern_return_t mkr2 = (mkr1 == 0) ? mach_port_insert_right(self, dm_port, dm_port, MACH_MSG_TYPE_MAKE_SEND) : mkr1;
	struct dm_ctx dctx = {
		.ch = NULL,
		.async_sem = dispatch_semaphore_create(0),
		.cancel_sem = dispatch_semaphore_create(0),
		.connected = 0,
		.sent = 0,
		.async_recv = 0,
		.rpc_recv = 0,
		.canceled = 0,
	};
	int dm_rpc_ok = 0;
	long dm_await = -1, dm_cwait = -1;
	if (mkr2 == 0) {
		dctx.ch = dispatch_mach_create_f("com.darling.test.mach", sq, &dctx, dm_handler);
		if (dctx.ch) {
			dispatch_mach_connect(dctx.ch, dm_port, dm_port, NULL);
			struct dm_test_msg req;
			memset(&req, 0, sizeof(req));
			req.hdr.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
			req.hdr.msgh_size = sizeof(req);
			req.hdr.msgh_id = 0x101;
			req.value = 0x12345678u;
			dm_msg_t amsg = dispatch_mach_msg_create(&req.hdr, sizeof(req), 0, NULL);
			if (amsg) {
				dispatch_mach_send(dctx.ch, amsg, 0);
				dispatch_release(amsg);
			}
			dm_await = dispatch_semaphore_wait(dctx.async_sem, dispatch_time(DISPATCH_TIME_NOW, 3ULL * NSEC_PER_SEC));

			if (dm_await == 0) {
				memset(&req, 0, sizeof(req));
				req.hdr.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
				req.hdr.msgh_size = sizeof(req);
				req.hdr.msgh_local_port = MACH_PORT_NULL;
				req.hdr.msgh_id = 0x102;
				req.value = 0x11223344u;
				dm_msg_t rpc_req = dispatch_mach_msg_create(&req.hdr, sizeof(req), 0, NULL);
				dm_msg_t rpc_rep = rpc_req ? dispatch_mach_send_and_wait_for_reply(dctx.ch, rpc_req, 0) : NULL;
				if (rpc_req) {
					dispatch_release(rpc_req);
				}
				if (rpc_rep) {
					size_t rsz = 0;
					mach_msg_header_t *rh = dispatch_mach_msg_get_msg(rpc_rep, &rsz);
					if (rh && rsz >= sizeof(struct dm_test_msg) &&
					    rh->msgh_id == 0x202 &&
					    ((struct dm_test_msg *)rh)->value == (0x11223344u ^ 0x0f0f0f0fu)) {
						dm_rpc_ok = 1;
					}
					dispatch_release(rpc_rep);
				}
			}

			dispatch_mach_cancel(dctx.ch);
			dm_cwait = dispatch_semaphore_wait(dctx.cancel_sem, dispatch_time(DISPATCH_TIME_NOW, 3ULL * NSEC_PER_SEC));
			dispatch_release(dctx.ch);
		}
	}
	if (mkr1 == 0) {
		mach_port_mod_refs(self, dm_port, MACH_PORT_RIGHT_RECEIVE, -1);
		if (mkr2 == 0) {
			mach_port_deallocate(self, dm_port);
		}
	}
	int mach_ok = (mkr2 == 0 && dm_await == 0 && dm_cwait == 0 && dm_rpc_ok == 1 &&
		atomic_load(&dctx.connected) == 1 &&
		atomic_load(&dctx.async_recv) == 1 &&
		atomic_load(&dctx.rpc_recv) == 1 &&
		atomic_load(&dctx.canceled) == 1);
	printf("mach_ok=%d conn=%d sent=%d arecv=%d rrecv=%d rpc=%d canc=%d aw=%ld cw=%ld\n",
		mach_ok, atomic_load(&dctx.connected), atomic_load(&dctx.sent),
		atomic_load(&dctx.async_recv), atomic_load(&dctx.rpc_recv),
		dm_rpc_ok, atomic_load(&dctx.canceled), dm_await, dm_cwait);
	fflush(stdout);

	/* 10. thread_destruct_special_reply_port rights semantics (ALL, RECEIVE_ONLY, SEND_ONLY, invalid, NULL) */
	mach_port_t p0 = thread_get_special_reply_port();
	int r0 = thread_destruct_special_reply_port(p0, THREAD_SPECIAL_REPLY_PORT_ALL);
	int r0_re = thread_destruct_special_reply_port(p0, THREAD_SPECIAL_REPLY_PORT_ALL);
	int r0_de = mach_port_deallocate(self, p0);

	mach_port_t p1 = thread_get_special_reply_port();
	int r1 = thread_destruct_special_reply_port(p1, THREAD_SPECIAL_REPLY_PORT_RECEIVE_ONLY);
	int r1_rcv = mach_port_mod_refs(self, p1, MACH_PORT_RIGHT_RECEIVE, -1);
	int r1_de = mach_port_deallocate(self, p1);

	mach_port_t p2 = thread_get_special_reply_port();
	int r2 = thread_destruct_special_reply_port(p2, THREAD_SPECIAL_REPLY_PORT_SEND_ONLY);
	int r2_de = mach_port_deallocate(self, p2);
	int r2_rcv = mach_port_mod_refs(self, p2, MACH_PORT_RIGHT_RECEIVE, -1);

	mach_port_t p3 = thread_get_special_reply_port();
	int r3 = thread_destruct_special_reply_port(p3, (enum thread_destruct_special_reply_port_rights)3);
	int r3_clean = thread_destruct_special_reply_port(p3, THREAD_SPECIAL_REPLY_PORT_ALL);

	int rnull = thread_destruct_special_reply_port(MACH_PORT_NULL, THREAD_SPECIAL_REPLY_PORT_ALL);
	int srp_ok = (MACH_PORT_VALID(p0) && r0 == 0 && r0_re == 15 && r0_de == 15 &&
		MACH_PORT_VALID(p1) && r1 == 0 && r1_rcv == 17 && r1_de == 0 &&
		MACH_PORT_VALID(p2) && r2 == 0 && r2_de == 17 && r2_rcv == 0 &&
		MACH_PORT_VALID(p3) && r3 == 4 && r3_clean == 0 &&
		rnull == 15);
	printf("srp_ok=%d r0=%d/%d/%d r1=%d/%d/%d r2=%d/%d/%d r3=%d/%d rnull=%d\n",
		srp_ok, r0, r0_re, r0_de, r1, r1_rcv, r1_de, r2, r2_de, r2_rcv, r3, r3_clean, rnull);
	fflush(stdout);

	dispatch_release(dctx.cancel_sem);
	dispatch_release(dctx.async_sem);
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

	if (!(once_ok && sync_ok && order_ok && group_ok && sem_ok && data_ok && timer_ok && wtimer_ok && mach_ok && srp_ok)) {
		return 1;
	}
	printf("ALL_OK=1\n");
	return 0;
}
