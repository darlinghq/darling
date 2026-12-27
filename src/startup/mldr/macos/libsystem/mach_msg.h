// SPDX-License-Identifier: GPL-3.0-only
// mach_msg2 (trap -47) request layout for the private libSystem. Option bits and register layout: PROVENANCE.md, "Mach layer M0".
#ifndef MACH_MSG_H
#define MACH_MSG_H
#include "mach_trap.h"

enum { MACH_N_MSG2 = -47 };
enum { MACH_OPT_SEND = 0x1, MACH_OPT_RCV = 0x2, MACH_OPT_SEND_TIMEOUT = 0x10, MACH_OPT_RCV_TIMEOUT = 0x100 };
// destination class the trap needs in its options: a message queue or a kernel object (a wrong or missing class is SIGKILL)
#define MACH_CLASS_QUEUE 0x400000000UL
#define MACH_CLASS_KOBJECT 0x200000000UL

enum { MACH_DISP_MOVE_SEND = 17, MACH_DISP_COPY_SEND = 19, MACH_DISP_MAKE_ONCE = 21, MACH_RIGHT_RECEIVE = 1 };

typedef struct { mach_u32 bits, size, remote, local, voucher; int id; } mach_hdr_t;
#define MACH_BITS_COMPLEX 0x80000000u

// Header fields travel in registers and must equal the memory copy; x5 = descriptor count | receive name << 32.
static inline int mach_msg2_trap(void *m, mach_u64 option, mach_u32 send_size, mach_u32 rcv_size, mach_u32 rcv_name, mach_u32 timeout)
{
	mach_hdr_t z = { 0 }, *h = (option & MACH_OPT_SEND) ? (mach_hdr_t *)m : &z; // a receive-only call sends no header
	mach_u32 ndesc = (h->bits & MACH_BITS_COMPLEX) ? ((const mach_u32 *)m)[6] : 0;
	return (int)mach_trap(MACH_N_MSG2, (long)m, (long)option, (long)((mach_u64)h->bits | ((mach_u64)send_size << 32)),
		(long)((mach_u64)h->remote | ((mach_u64)h->local << 32)), (long)((mach_u64)h->voucher | ((mach_u64)(mach_u32)h->id << 32)),
		(long)(ndesc | ((mach_u64)rcv_name << 32)), (long)rcv_size, (long)timeout);
}

// As Apple's mach_msg: these two options are the caller's request to see the error and never reach the kernel.
enum { MACH_OPT_SEND_INTERRUPT = 0x40, MACH_OPT_RCV_INTERRUPT = 0x400, MACH_SEND_INTERRUPTED = 0x10000007, MACH_RCV_INTERRUPTED = 0x10004005 };

// Restarts after a signal. The kernel writes an interrupted send back into *m with its rights, so the header is read again; after an
// interrupted receive the message is gone, so only the receive repeats. Exact codes: a send error with more bits is the caller's.
static inline int mach_msg2_restart(void *m, mach_u64 option, mach_u32 send_size, mach_u32 rcv_size, mach_u32 rcv_name, mach_u32 timeout)
{
	mach_u64 o = option & ~(mach_u64)(MACH_OPT_SEND_INTERRUPT | MACH_OPT_RCV_INTERRUPT);
	int kr;
	do kr = mach_msg2_trap(m, o, send_size, rcv_size, rcv_name, timeout);
	while (kr == MACH_SEND_INTERRUPTED && !(option & MACH_OPT_SEND_INTERRUPT));
	while (kr == MACH_RCV_INTERRUPTED && !(option & MACH_OPT_RCV_INTERRUPT))
		kr = mach_msg2_trap(m, o & ~(mach_u64)MACH_OPT_SEND, 0, rcv_size, rcv_name, timeout);
	return kr;
}
#endif
