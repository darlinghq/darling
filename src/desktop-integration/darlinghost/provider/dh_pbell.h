// SPDX-License-Identifier: GPL-3.0-only
// dh_pbell: the provider's doorbell, the one the guest rings (dh_bell.h has the ring and the wait). The client cannot do this part: its
// port keeps the default queue limit.
//
// Threads. dh_pbell_open and dh_pbell_close: the control queue (open(), close()) or the kind's own thread. Close only AFTER the reader
// thread is joined and no dh_pbell_wake is still running: the name may be reused at once, and a late wake would ring a stranger (a kernel
// object, if it is one, kills the provider). dh_bell_wait(b.rx, ...): one reader thread, or a dispatch source on a serial queue that reads rx
// (then close may run in the source's cancel handler, on that queue). dh_pbell_wake and dh_bell_ring(b.tx): any thread, also from close();
// never blocks, never leaks a reference (tx is one right, copied per ring).
// Stopping the reader: the caller stores its stop flag FIRST (__atomic_store_n(&stop, 1, __ATOMIC_RELEASE)), then calls dh_pbell_wake. The
// reader checks the flag after EVERY return of dh_bell_wait (__atomic_load_n(&stop, __ATOMIC_ACQUIRE)), also after DH_E_TIMEOUT. The message
// is the synchronisation: a wake after the reader's last check stays queued and ends its next wait at once. No other fence is needed.
#ifndef DH_PBELL_H
#define DH_PBELL_H
#include "dh_bell.h"
#include "dh_log.h"
#include <stdio.h>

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
// Whether a port that a guest supplied may be rung: a send right to a port that is not one of ours and not dead, and not a kernel object (memory
// entry, semaphore, host, task name, clock): a send to one of those ends the sender with EXC_GUARD, so one guest could end the provider for all.
// Every kind calls this ONCE for every doorbell it takes from a request (open and control), before the first dh_bell_ring. It changes and releases
// nothing: on 0 the kind returns DH_E_INVAL and does not release the right, because after any status but DH_OK the core destroys the ports of the
// request (dh_channel.h); only after dh_take_reply does the kind own them. The same test as dh_foreign_right in the core, plus the send right and
// the kernel object.
__attribute__((weak)) int dh_bell_kobject_said; // one flag for the whole program, whatever number of files include this
static inline int dh_bell_target_ok(mach_port_t p)
{
	mach_port_type_t ty = 0; natural_t kt = 0; mach_vm_address_t ka = 0;
	if (!MACH_PORT_VALID(p) || mach_port_type(mach_task_self(), p, &ty) || (ty & (MACH_PORT_TYPE_DEAD_NAME | MACH_PORT_TYPE_RECEIVE)) || !(ty & MACH_PORT_TYPE_SEND)) return 0;
	kern_return_t kr = mach_port_kobject(mach_task_self(), p, &kt, &ka);
	if (kr) {
		if (mach_port_type(mach_task_self(), p, &ty) || (ty & MACH_PORT_TYPE_DEAD_NAME)) return 0; // it died just now: not a failure of the call
		// the call itself failed (an older macOS, an Intel Mac?): every honest bell is refused, so say so, once per provider process
		if (!__atomic_exchange_n(&dh_bell_kobject_said, 1, __ATOMIC_RELAXED)) dh_log("dh-provider: mach_port_kobject failed (kr=%#x): doorbell ports are refused\n", kr);
		return 0;
	}
	// Measured on this macOS (arm64): EVERY plain port gives -1 (IPC_OTYPE_UNKNOWN), our own, launchd's and the window server's alike, and
	// mach_port_kobject_description does not tell them apart either, so -1 must be accepted. The price: a kernel object whose kind has no name in
	// the SDK's list also gives -1 and passes (known-issues.md). The kinds we know (memory entry, semaphore, host, task name, clock) are refused.
	return kt == 0 || kt == (natural_t)-1;
}
static inline void dh_pbell_wake(const dh_pbell *b) { if (b->tx) dh_bell_ring(b->tx); }
// Releases both rights; safe on a zeroed or closed object. The client's send rights then see a dead port.
static inline void dh_pbell_close(dh_pbell *b)
{
	if (b->rx) { mach_port_mod_refs(mach_task_self(), b->rx, MACH_PORT_RIGHT_SEND, -1); mach_port_mod_refs(mach_task_self(), b->rx, MACH_PORT_RIGHT_RECEIVE, -1); }
	*b = (dh_pbell){ MACH_PORT_NULL, MACH_PORT_NULL };
}
#endif
