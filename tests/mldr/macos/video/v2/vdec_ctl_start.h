/* SPDX-License-Identifier: GPL-3.0-only */
/* Cases of vdec_ctl_test.m: START, its one answer, and the shutdown. */
#ifndef VDEC_CTL_START_H
#define VDEC_CTL_START_H

/* control() refuses a START without record 0 and a second START itself, and the core answers. */
static void t_start(AVURLAsset *a)
{
	dh_vdec_desc d = desc_of(a);
	Sess s = { 0 }, s1 = { 0 };
	CHECK(!sess_open(&s, &d) && call(&s, DH_MSG_VDEC_START, NULL) == DH_E_INVAL && !atomic_load(&g_late), @"START without record 0");
	sess_end(&s);
	open_fmt(&s1, &d, 1);
	atomic_store(&g_late, 0);
	CHECK(call(&s1, DH_MSG_VDEC_START, NULL) == DH_E_INVAL && !atomic_load(&g_late), @"a second START");
	sess_end(&s1);
	Sess b = { 0 }, n = { 0 };
	int32_t host = 0;
	CHECK(!sess_open(&b, &d), @"open"); /* a record 0 that is no avcC: the host's paramErr, and no VideoToolbox session */
	rings_push(b.rings, VDEC_REC_FORMAT, 0, kCMTimeInvalid, kCMTimeInvalid, "\x01\x02\x03", 3);
	int32_t st = call(&b, DH_MSG_VDEC_START, &host);
	CHECK(st == DH_E_INVAL && host == -50 && !stat_of("vt_sessions="), @"bad avcC: status %d, host %d", st, host);
	sess_end(&b);
	open_fmt(&n, &d, 0); /* nobody to answer: refused, no engine made */
	CHECK(core_control(&n, DH_MSG_VDEC_START, MACH_PORT_NULL) == DH_E_INVAL && !stat_of("threads="), @"START without a reply right");
	sess_end(&n);
}

/* A START that carries a right is refused before the reply right is taken: the core answers and destroys the right. Had the kind taken
 * the reply first, the rights would be the channel's, and the core would send nothing. */
static void t_start_ports(AVURLAsset *a)
{
	dh_vdec_desc d = desc_of(a);
	Sess s = { 0 };
	open_fmt(&s, &d, 0);
	mach_port_t p = rx_new();
	CHECK(!mach_port_insert_right(mach_task_self(), p, p, MACH_MSG_TYPE_MAKE_SEND), @"send right");
	CHECK(core_control_ports(&s, DH_MSG_VDEC_START, once_of(s.rr), &p, 1) == DH_E_INVAL && !s.ch->took, @"START with a right");
	CHECK(reply_status(&s, DH_MSG_VDEC_START, NULL) == DH_E_INVAL && !atomic_load(&g_late) && !stat_of("threads="),
	    @"no reply from the core, a late reply, or an engine");
	CHECK(!refs(p, 1), @"the right was not destroyed");
	mach_port_destruct(mach_task_self(), p, 0, 0);
	sess_end(&s);
}

/* A thread that cannot be made: one reply, DH_E_PROVIDER, no thread left, the session still closes. */
static void t_engine_fail(AVURLAsset *a)
{
	dh_vdec_desc d = desc_of(a);
	for (int n = 1; n <= 2; n++) {
		Sess s = { 0 };
		open_fmt(&s, &d, 0);
		vdec_engine_test_fail_spawn(n);
		int32_t st = call(&s, DH_MSG_VDEC_START, NULL);
		vdec_engine_test_fail_spawn(0);
		CHECK(st == DH_E_PROVIDER && atomic_load(&g_late) == 1 && !stat_of("threads="), @"thread %d: status %d", n, st);
		sess_end(&s);
	}
}

/* START is answered once, whichever side is first. Mode 0: the engine's answer comes first. Mode 1: the engine's answer is held at
 * the start gate and the close comes first (the guest is told DH_E_DISCONNECTED). Mode 2: the guest dies while it is held, then the
 * close comes: its ports are dead names. */
static void t_answer_once(AVURLAsset *a)
{
	dh_vdec_desc d = desc_of(a);
	for (int mode = 0; mode < 3; mode++) {
		Sess s = { 0 };
		open_fmt(&s, &d, 0);
		if (mode)
			vdec_engine_test_hold_start();
		core_control(&s, DH_MSG_VDEC_START, once_of(s.rr));
		if (mode) {
			WAIT(vdec_engine_test_start_parked() == 1);
			CHECK(!atomic_load(&g_late), @"mode %d: answered while held", mode);
			if (mode == 2)
				guest_die(&s);
			core_close(&s);
			CHECK(atomic_load(&g_late) == 1, @"mode %d: close() did not answer", mode);
			vdec_engine_test_release_start();
		}
		if (mode < 2) {
			int32_t st = reply_status(&s, DH_MSG_VDEC_START, NULL);
			CHECK(st == (mode ? DH_E_DISCONNECTED : 0), @"mode %d: status %d", mode, st);
		}
		sess_end(&s); /* closes after the answer, or waits for the engine's */
		CHECK(atomic_load(&g_late) == 1, @"mode %d: %d answers", mode, atomic_load(&g_late));
	}
}

/* close() only starts the shutdown, even with the engine's callbacks parked: it returns before dh_chan_closed. */
static void t_close_stuck(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	Sess s = { 0 };
	dh_vdec_desc d = desc_of(a);
	open_fmt(&s, &d, 1);
	vdec_engine_test_hold(0);
	push_clip(s.rings, smp, 3);
	WAIT(atomic_load(&s.rings->popped) == 5); /* record 0, three frames and the barrier are in */
	core_close(&s);
	CHECK(!atomic_load(&s.ch->closed), @"close() waited for the engine"); /* the drain takes 2 s */
	vdec_engine_test_release();
	sess_end(&s);
	CHECK(vdec_engine_wait_background(40), @"the background drain never ended");
}

/* A release that breaks the rules and arrives while close() stops the engine is counted, and the count reaches the stats line. The
 * deliver thread reads releases (service) only while it waits for a free slot; with every slot held by the guest it waits there, and
 * close() wakes it. The fake ring hands the bad release over at that wake-up, so the order is fixed and not a matter of luck. Reading
 * the stats before the close misses it. */
static void t_close_counts_drain(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	Sess s = { 0 };
	dh_vdec_desc d = desc_of(a);
	d.slots = VDEC_SLOTS_MIN;
	vdec_engine_test_slot_wait = fake_slot_wait;
	open_fmt(&s, &d, 1);
	unsigned bad = stat_of("bad_release=");
	push_clip(s.rings, smp, VDEC_SLOTS_MIN + 1);
	WAIT(atomic_load(&s.rings->published) >= VDEC_SLOTS_MIN); /* every slot is lent and never released: the next frame waits for one */
	/* The deliver thread says (test hook) that it waits for a slot: all slots are lent, the next frame is in its hands. */
	CHECK(wait_for(^int { int n; LOCKED n = s.rings->slot_waits; return n > 0; }, 15000), @"the deliver thread never waited for a slot");
	rings_release_on_stop(s.rings, 99, 0); /* a slot that nobody holds */
	sess_end(&s);
	vdec_engine_test_slot_wait = NULL;
	CHECK(stat_of("bad_release=") == bad + 1, @"a bad release while closing is %u, want 1", stat_of("bad_release=") - bad);
}

/* When no thread can be made, the dispatch pool does the shutdown. */
static void t_pool_close(AVURLAsset *a)
{
	dh_vdec_desc d = desc_of(a);
	Sess s = { 0 };
	vdec_ctl_test_fail_close_thread(1);
	atomic_store(&g_pool_ok, 1);
	CHECK(!sess_open(&s, &d), @"open");
	sess_end(&s);
	atomic_store(&g_pool_ok, 0);
	vdec_ctl_test_fail_close_thread(0);
}

/* The guest dies mid-decode: its doorbells and reply port are dead names, descriptors are never consumed. */
static void t_guest_dies(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	dh_vdec_desc d = desc_of(a);
	Sess s = { 0 };
	open_fmt(&s, &d, 1);
	push_clip(s.rings, smp, smp.count);
	WAIT(atomic_load(&s.rings->published) > 0);
	guest_die(&s);
	sess_end(&s);
	CHECK(!stat_of("threads="), @"engine threads left");
}

#endif
