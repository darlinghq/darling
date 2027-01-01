/* SPDX-License-Identifier: GPL-3.0-only */
/* Stopping the other guest threads while code is changed. A thread is waited for only while it may run translated code
 * (RUN, or SIG: RUN and asked to park); it parks in the stop signal's handler if it was in translated code, and otherwise
 * the signal is sent again until it parks or reaches a gate. Everywhere else it already counts as stopped, and a gate
 * keeps it from going back while a stop is in progress. A thread is parked only where it holds no lock. */
#ifndef MACMLDR_GUEST_STOP_H
#define MACMLDR_GUEST_STOP_H

#include <stdatomic.h>
#include <stdint.h>

enum guest_stop_state {
	GUEST_STOP_NEW,     /* slot claimed, not past its first gate */
	GUEST_STOP_RUN,     /* translated code, engine code or a fault handler */
	GUEST_STOP_SIG,     /* RUN, asked to park */
	GUEST_STOP_HOST,    /* in the syscall handler, blocked or not */
	GUEST_STOP_GATE,    /* waiting at a gate */
	GUEST_STOP_PARK,    /* waiting in the stop signal handler */
	GUEST_STOP_STOPPER, /* requesting or doing a stop */
};

struct guest_stop_thread {
	_Atomic uint32_t state;
	_Atomic uint32_t pending; /* a stop signal of ours is outstanding */
};

struct guest_stop_engine {
	/* May this thread be parked at pc? Called in a signal handler on the thread itself. */
	int (*translated)(void *engine, uint64_t pc);
	/* Drop translations of [addr, addr+len) from the shared buffers and from every listed thread's caches, taking the
	 * engine's own lock. All other threads are stopped and the table lock is held: may free, must not allocate. It must not free,
	 * reuse or unprotect host code memory: a parked thread's pc is in translated code, maybe in a block being dropped, and it
	 * goes on there. So "stopped" does not mean the old translation is gone: a thread still finishes its block, and maybe
	 * one branch target it had already loaded. */
	void (*flush)(void *const *engines, unsigned n, uint64_t addr, uint64_t len);
};

struct guest_thr;

/* Once, before a second thread exists and before any other call here, also a code_change by the loader: keeps the callbacks
 * and installs the stop signal handler. 0, or an errno value. */
int guest_stop_init(const struct guest_stop_engine *engine);

/* These four act on the calling thread; enter_host, leave_host and gate do nothing for a thread with no slot. start,
 * leave_host and gate may wait out a stop: call them with no lock held, and never between begin and end (the thread would
 * wait for its own stop). Call gate only in RUN. */
/* a new thread's first gate, before it first runs guest code and after guest_thr_set_current, t->pthread, t->engine and
 * the thread's sigaltstack are set */
void guest_stop_start(struct guest_thr *t);
void guest_stop_enter_host(void);           /* before the syscall handler may block */
void guest_stop_leave_host(void);           /* on the way back; waits out a stop */
void guest_stop_gate(void);                 /* before compiling */

/* code_change in two halves: begin returns with every other thread stopped, end flushes and lets them run. One end per
 * begin, on the same thread. They work for a thread with no slot too. Call with no lock held, never from a signal handler.
 * A thread with a slot that nests a stop dies with a message; a thread with no slot that nests one hangs without one. */
void guest_stop_begin(void);
void guest_stop_end(uint64_t addr, uint64_t len);
void guest_stop_code_change(uint64_t addr, uint64_t len);

/* For the host's fault handler, which must not block the stop signal in its sa_mask. fault_entry takes the signal number
 * and answers 0 for all but real faults (SEGV, BUS, ILL, TRAP): a fault happens again after a return, another signal does
 * not. It goes before every other branch: 1 means return at once. The interrupted context is a stop handler that has
 * not started, delivered together with the fault; it runs next and the instruction faults again.
 * fault_gate goes last on every path on which the handler returns, with no lock held: a thread that keeps faulting is
 * stopped there. */
int guest_stop_fault_entry(int sig, const void *uc);
void guest_stop_fault_gate(const void *uc);

#endif
