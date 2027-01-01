// SPDX-License-Identifier: GPL-3.0-only
// dh_bell: doorbells, the wake-ups that go with a ring (dh_ring.h). Internal, header-only, used by the provider and by the client files.
// A doorbell is one empty Mach message (DH_MSG_DOORBELL) to a port that the peer receives on. Ring after EVERY publish and EVERY release
// (dh_ring.h says why there is no "only if it was empty"). The ring never blocks: it sends with MACH_SEND_TIMEOUT 0, and a full queue
// counts as rung, because whatever is queued wakes the peer (see the rule on any message below). The provider's own ports have a queue limit of 1 (dh_pbell_open);
// the client's ports keep the default, because the private libSystem must not grow a queue, so a few bells can wait there.
//
// A waiter takes one bell, then empties the queue, and only then returns. The caller re-reads its ring AFTER the wait returns and waits
// again only if nothing moved. A bell that arrives after the drain stays queued and ends the next wait at once, so no wake-up is lost.
// ANY message taken from the port is a doorbell: the peer may put anything into it (rights, a body, a message too large for the buffer), and
// a queue of limit 1 that holds such a message makes every later ring "queue full", which counts as rung. So the message ends the wait,
// is destroyed unread (rights included; nothing in it is looked at, not even its id), and a spurious wake costs only a re-read of the ring.
//
// A real-time audio callback NEVER rings: mach_msg can block and allocate. It signals a semaphore (semaphore_signal) of a provider worker,
// and the worker rings.
#ifndef DH_BELL_H
#define DH_BELL_H
#include "dh_proto.h"
#include <mach/mach.h>
#include <mach/mach_time.h>
// The guest's libSystem headers do not have these two; the values are those of mach/message.h in the macOS SDK.
#ifndef MACH_MSG_MASK
#define MACH_MSG_MASK 0x00003e00
#endif
#ifndef MACH_RCV_HEADER_ERROR
#define MACH_RCV_HEADER_ERROR 0x1000400b
#endif

enum { DH_BELL_DRAIN = 64 }; // most messages one wait empties; a peer that floods the port cannot hold a waiter for ever

// Sends one doorbell to `to`, a send right that stays the caller's (COPY_SEND: a right held, never made per ring). Any thread. DH_OK: rung, or the
// queue was full (counts as rung). A port that a guest supplied must have passed dh_pbell.h's dh_bell_target_ok first: a send to a kernel object kills the sender. DH_E_PROVIDER_GONE: the port is dead, the peer is gone (on the provider side: the client). DH_E_PROVIDER: any other refusal.
static inline int32_t dh_bell_ring(mach_port_t to)
{
	mach_msg_header_t h = { 0 };
	h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
	h.msgh_size = sizeof h; h.msgh_remote_port = to; h.msgh_id = DH_MSG_DOORBELL;
	kern_return_t kr = mach_msg(&h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof h, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	if (kr == MACH_SEND_TIMED_OUT) { mach_port_deallocate(mach_task_self(), h.msgh_remote_port); return DH_OK; } // the kernel hands the copied right back
	return kr == KERN_SUCCESS ? DH_OK : kr == MACH_SEND_INVALID_DEST ? DH_E_PROVIDER_GONE : DH_E_PROVIDER;
}

static inline uint64_t dh_bell_now_ns(void)
{
	mach_timebase_info_data_t tb;
	mach_timebase_info(&tb);
	return mach_absolute_time() * tb.numer / tb.denom;
}

// One receive of any message. 1: one was taken (and destroyed unread). 0: nothing in time (ms 0 polls) or a signal. -1: the port is gone.
static inline int dh_bell_take(mach_port_t rp, mach_msg_timeout_t ms, int forever)
{
	union { mach_msg_header_t h; char b[256]; } m;
	m.h = (mach_msg_header_t){ 0 }; // after a header or body error mach_msg_destroy reads it: a leak at worst, never a stranger's name
	mach_msg_option_t o = MACH_RCV_MSG | MACH_RCV_INTERRUPT | (forever ? 0 : MACH_RCV_TIMEOUT);
	kern_return_t kr = mach_msg(&m.h, o, 0, sizeof m, rp, forever ? 0 : ms, MACH_PORT_NULL);
	kr &= ~MACH_MSG_MASK;
	if (kr == MACH_RCV_TIMED_OUT || kr == MACH_RCV_INTERRUPTED) return 0; // the caller repeats with the time that is left
	if (kr == MACH_RCV_TOO_LARGE) return 1; // the kernel destroyed it
	if (kr == MACH_RCV_BODY_ERROR || kr == MACH_RCV_HEADER_ERROR) { mach_msg_destroy(&m.h); return 1; } // taken, with the rights that could be delivered
	if (kr) return -1; // MACH_RCV_INVALID_NAME, PORT_DIED, PORT_CHANGED: nothing was taken
	mach_msg_destroy(&m.h);
	return 1;
}

// Waits for a doorbell on rp, a receive right, and empties the queue. DH_OK: at least one came. DH_E_TIMEOUT: none within timeout_us
// (0 polls, DH_WAIT_FOREVER waits for ever; a client must not use it directly: nothing wakes it when the provider dies, dh_cchan_wait waits in slices). DH_E_HANDLE: the port is gone. One absolute deadline: a signal never shortens the wait.
static inline int32_t dh_bell_wait(mach_port_t rp, uint32_t timeout_us)
{
	uint64_t end = timeout_us == DH_WAIT_FOREVER ? 0 : dh_bell_now_ns() + (uint64_t)timeout_us * 1000;
	int got = 0;
	for (;;) {
		mach_msg_timeout_t ms = 0;
		if (timeout_us != DH_WAIT_FOREVER) { uint64_t t = dh_bell_now_ns(); ms = t >= end ? 0 : (mach_msg_timeout_t)((end - t + 999999) / 1000000); }
		got = dh_bell_take(rp, ms, timeout_us == DH_WAIT_FOREVER);
		if (got) break;
		if (timeout_us != DH_WAIT_FOREVER && dh_bell_now_ns() >= end) return DH_E_TIMEOUT;
	}
	if (got < 0) return DH_E_HANDLE;
	for (int i = 0; i < DH_BELL_DRAIN; i++) {
		got = dh_bell_take(rp, 0, 0);
		if (got < 0) return DH_E_HANDLE;
		if (!got) break;
	}
	return DH_OK;
}
#endif
