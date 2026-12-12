/* SPDX-License-Identifier: GPL-3.0-only */
/* Raw arm64 Mach traps (no libSystem calls). Our own constants and structs, each confirmed by probing
 * macOS 26.1; where they came from is recorded in src/startup/mldr-macos/PROVENANCE.md. */
#ifndef MACH_RAW_H
#define MACH_RAW_H
typedef unsigned int u32;
typedef int i32;
typedef unsigned long u64;

static inline long trap(long n, long a, long b, long c, long d, long e, long f, long g, long h)
{
	register long x0 __asm__("x0") = a, x1 __asm__("x1") = b, x2 __asm__("x2") = c, x3 __asm__("x3") = d;
	register long x4 __asm__("x4") = e, x5 __asm__("x5") = f, x6 __asm__("x6") = g, x7 __asm__("x7") = h, x16 __asm__("x16") = n;
	__asm__ volatile("svc #0x80" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5), "r"(x6), "r"(x7), "r"(x16) : "memory", "cc");
	return x0;
}
#define T(n, ...) trap_(n, ##__VA_ARGS__, 0, 0, 0, 0, 0, 0, 0, 0)
#define trap_(n, a, b, c, d, e, f, g, h, ...) trap(n, (long)(a), (long)(b), (long)(c), (long)(d), (long)(e), (long)(f), (long)(g), (long)(h))

/* arm64 numbering: Mach trap N is x16 = -N */
enum {
	N_VM_ALLOCATE = -10, N_VM_DEALLOCATE = -12, N_PORT_ALLOCATE = -16, N_PORT_DEALLOCATE = -18,
	N_PORT_MOD_REFS = -19, N_PORT_INSERT_RIGHT = -21, N_PORT_CONSTRUCT = -24, N_PORT_DESTRUCT = -25,
	N_REPLY_PORT = -26, N_MSG2 = -47, N_THREAD_SELF = -27, N_TASK_SELF = -28, N_HOST_SELF = -29, N_MSG = -31,
	N_SEM_SIGNAL = -33, N_SEM_WAIT = -36, N_MK_TIMER_CREATE = -91, N_MK_TIMER_DESTROY = -92,
	N_MK_TIMER_ARM = -93, N_MK_TIMER_CANCEL = -94, N_TASK_FOR_PID = -45, N_PID_FOR_TASK = -46,
	N_SWTCH_PRI = -59, N_SWTCH = -60, N_THREAD_SWITCH = -61, N_CLOCK_SLEEP = -62
};
enum { SEND = 0, RECEIVE = 1, SEND_ONCE = 2, PSET = 3, DEAD = 4 };
enum { MOVE_RECV = 16, MOVE_SEND = 17, MOVE_ONCE = 18, COPY_SEND = 19, MAKE_SEND = 20, MAKE_ONCE = 21 };
#define KOBJ_FLAG MSG2_KOBJ
enum { O_SEND = 1, O_RCV = 2, O_SEND_TIMEOUT = 0x10, O_RCV_TIMEOUT = 0x100 };
#define BITS(remote, local) ((u32)(remote) | ((u32)(local) << 8))
#define COMPLEX 0x80000000u

typedef struct { u32 bits, size, remote, local, voucher; i32 id; } hdr_t;
/* trap -47 wants the destination class in the options: message-queue port or kernel object */
#define MSG2 0x400000000UL
#define MSG2_KOBJ 0x200000000UL

static inline long sys(long n, long a, long b, long c) { return trap(n, a, b, c, 0, 0, 0, 0, 0); }
static void out(const char *s)
{
	long n = 0;
	while (s[n]) n++;
	sys(4, 1, (long)s, n);
}
static void outn(const char *name, long v)
{
	char b[96];
	int i = 0, j = 0;
	while (name[j] && i < 60) b[i++] = name[j++];
	b[i++] = '='; b[i++] = '0'; b[i++] = 'x';
	for (int s = 60; s >= 0; s -= 4) b[i++] = "0123456789abcdef"[(v >> s) & 15];
	b[i++] = '\n'; b[i] = 0;
	out(b);
}
/* mach_msg via trap -47: header fields travel in registers (and must match memory), body in *m.
 * x5 = descriptor count | rcv name << 32. mach_msg_trap (-31) send is killed by a guard on 26.1. */
static inline long mmsg(void *m, u64 opt, u32 send_sz, u32 rcv_name, u32 rcv_sz, u32 timeout, u32 ndesc)
{
	hdr_t *h = m;
	return trap(N_MSG2, (long)m, opt | ((opt & KOBJ_FLAG) ? 0 : MSG2), (u64)h->bits | ((u64)send_sz << 32), (u64)h->remote | ((u64)h->local << 32),
		(u64)h->voucher | ((u64)(u32)h->id << 32), ndesc | ((u64)rcv_name << 32), rcv_sz, timeout);
}
static inline u32 task_self(void) { return (u32)T(N_TASK_SELF); }

/* One MIG call: header, NDR (8 bytes), `n` argument bytes. `dest` is MSG2 (queue port) or MSG2_KOBJ
 * (task, thread, host ports). Reply lands in *rep; returns the mach_msg result. */
typedef struct { hdr_t h; u32 body[60]; } mig_t;
static inline long mig(u32 port, i32 id, const void *args, u32 n, mig_t *rep, u64 dest)
{
	mig_t rq = { { 0 } };
	static const u32 ndr[2] = { 0, 1 }; /* mig_reserved/pad, int_rep = little endian */
	u32 rp = (u32)T(N_REPLY_PORT);
	rq.body[0] = ndr[0]; rq.body[1] = ndr[1];
	for (u32 i = 0; i < n; i++) ((char *)&rq.body[2])[i] = ((const char *)args)[i];
	rq.h.bits = BITS(COPY_SEND, MAKE_ONCE); rq.h.remote = port; rq.h.local = rp; rq.h.id = id;
	rq.h.size = sizeof(hdr_t) + 8 + n;
	long kr = mmsg(&rq, O_SEND | O_RCV | O_RCV_TIMEOUT | dest, rq.h.size, rp, sizeof *rep, 2000, 0);
	if (kr == 0) { u32 *s = (u32 *)&rq, *d = (u32 *)rep; for (u32 i = 0; i < sizeof *rep / 4; i++) d[i] = s[i]; }
	T(N_PORT_MOD_REFS, task_self(), rp, RECEIVE, -1);
	return kr;
}
/* the process's bootstrap port: task_get_special_port(TASK_BOOTSTRAP_PORT = 4), MIG 3409 */
static inline u32 get_bootstrap(void)
{
	mig_t r; i32 which = 4;
	if (mig(task_self(), 3409, &which, 4, &r, MSG2_KOBJ) || !(r.h.bits & COMPLEX)) return 0;
	return r.body[1];
}
static inline i32 mig_rc(const mig_t *r) { return (r->h.bits & COMPLEX) ? 0 : (i32)r->body[2]; }
#endif
