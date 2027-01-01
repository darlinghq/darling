// SPDX-License-Identifier: GPL-3.0-only
// dh_pbell: the provider's doorbell, the one the guest rings (dh_bell.h has the ring and the wait). The client cannot do this part: its
// port keeps the default queue limit.
//
// Threads. dh_pbell_open and dh_pbell_close: the control queue (open(), close()) or the kind's own thread. Close only AFTER the reader
// thread is joined. dh_bell_wait(b.rx, ...): one reader thread, or a dispatch source on a serial queue that reads rx (then close may run in the source's cancel handler, on that queue). dh_pbell_wake and dh_bell_ring(b.tx): any thread, also from close(); never
// blocks, never leaks a reference (tx is one right, copied per ring).
// Stopping the reader: the caller stores its stop flag FIRST (__atomic_store_n(&stop, 1, __ATOMIC_RELEASE)), then calls dh_pbell_wake. The
// reader checks the flag after EVERY return of dh_bell_wait (__atomic_load_n(&stop, __ATOMIC_ACQUIRE)), also after DH_E_TIMEOUT. The message
// is the synchronisation: a wake after the reader's last check stays queued and ends its next wait at once. No other fence is needed.
#ifndef DH_PBELL_H
#define DH_PBELL_H
#include "dh_bell.h"

typedef struct dh_pbell {
	mach_port_t rx; // the receive right, queue limit 1
	mach_port_t tx; // a send right to rx, held by the provider: give the client COPY_SEND of it in the reply, and wake with it
} dh_pbell;

static inline int32_t dh_pbell_open(dh_pbell *b)
{
	mach_port_limits_t l = { 1 };
	*b = (dh_pbell){ MACH_PORT_NULL, MACH_PORT_NULL };
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &b->rx)) { b->rx = MACH_PORT_NULL; return DH_E_PROVIDER; }
	if (mach_port_set_attributes(mach_task_self(), b->rx, MACH_PORT_LIMITS_INFO, (mach_port_info_t)&l, MACH_PORT_LIMITS_INFO_COUNT) ||
	    mach_port_insert_right(mach_task_self(), b->rx, b->rx, MACH_MSG_TYPE_MAKE_SEND)) {
		mach_port_mod_refs(mach_task_self(), b->rx, MACH_PORT_RIGHT_RECEIVE, -1);
		*b = (dh_pbell){ MACH_PORT_NULL, MACH_PORT_NULL };
		return DH_E_PROVIDER;
	}
	b->tx = b->rx; // the same name: a port's send and receive rights share one
	return DH_OK;
}
static inline void dh_pbell_wake(const dh_pbell *b) { if (b->tx) dh_bell_ring(b->tx); }
// Releases both rights; safe on a zeroed or closed object. The client's send rights then see a dead port.
static inline void dh_pbell_close(dh_pbell *b)
{
	if (b->rx) { mach_port_mod_refs(mach_task_self(), b->rx, MACH_PORT_RIGHT_SEND, -1); mach_port_mod_refs(mach_task_self(), b->rx, MACH_PORT_RIGHT_RECEIVE, -1); }
	*b = (dh_pbell){ MACH_PORT_NULL, MACH_PORT_NULL };
}
#endif
