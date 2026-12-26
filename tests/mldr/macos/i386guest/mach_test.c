/* SPDX-License-Identifier: GPL-3.0-only */
/* Release -O2 i386 guest exercising int $0x81 Mach traps, LE Mach IPC, MIG 3409/3418/3419/206/1000,
 * -303 MIG_BAD_ID replies on task_self/host_self, 4K gmem vm_allocate/vm_deallocate, semaphores,
 * swtch_pri, mach_timebase_info, mach_absolute_time, and clock_get_time. */
#include <stdint.h>

typedef unsigned int mach_port_t;
typedef int kern_return_t;

struct mach_timebase_info_data {
	uint32_t numer;
	uint32_t denom;
};

struct mach_timespec_data {
	unsigned int tv_sec;
	int tv_nsec;
};

extern int write(int fd, const void *buf, unsigned long n);
extern mach_port_t mach_task_self(void);
extern mach_port_t mach_thread_self(void);
extern mach_port_t mach_host_self(void);
extern mach_port_t mach_reply_port(void);
extern kern_return_t mach_port_allocate(mach_port_t task, unsigned int right, mach_port_t *name);
extern kern_return_t mach_port_deallocate(mach_port_t task, mach_port_t name);
extern kern_return_t mach_port_mod_refs(mach_port_t task, mach_port_t name, unsigned int right, int delta);
extern kern_return_t mach_port_insert_right(mach_port_t task, mach_port_t name, mach_port_t poly, unsigned int polyPoly);
extern kern_return_t vm_allocate(mach_port_t task, unsigned int *addr, unsigned int size, int flags);
extern kern_return_t vm_deallocate(mach_port_t task, unsigned int addr, unsigned int size);
extern kern_return_t mach_msg(void *msg, unsigned int opt, unsigned int send_sz, unsigned int rcv_sz,
                              mach_port_t rcv_name, unsigned int timeout, mach_port_t notify);
extern kern_return_t semaphore_create(mach_port_t task, mach_port_t *sem, int policy, int value);
extern kern_return_t semaphore_destroy(mach_port_t task, mach_port_t sem);
extern kern_return_t semaphore_signal(mach_port_t sem);
extern kern_return_t semaphore_signal_all(mach_port_t sem);
extern kern_return_t semaphore_wait(mach_port_t sem);
extern kern_return_t semaphore_timedwait(mach_port_t sem, struct mach_timespec_data to);
extern int swtch_pri(int pri);
extern kern_return_t mach_timebase_info(struct mach_timebase_info_data *info);
extern uint64_t mach_absolute_time(void);
extern kern_return_t host_get_clock_service(mach_port_t host, int cid, mach_port_t *cs);
extern kern_return_t clock_get_time(mach_port_t cs, struct mach_timespec_data *cur_time);

enum {
	MSG_COMPLEX = 0x80000000u,
	OPT_SEND = 1u,
	OPT_RCV = 2u,
	OPT_STMO = 0x10u,
	OPT_RTMO = 0x100u,
	BITS_COPYOUT_ONCE = 0x1200u, /* MACH_MSGH_BITS(0, MACH_MSG_TYPE_PORT_SEND_ONCE) */
	DISP_COPY_SEND = 19u,
	DISP_MAKE_SEND = 20u,
	DISP_MAKE_ONCE = 21u,
	RIGHT_SEND = 0u,
	RIGHT_RECV = 1u,
	KERN_ERR_BAD_ADDR = 1,
	KERN_ERR_NO_SPACE = 3,
	KERN_ERR_BAD_ARG = 4,
	KERN_ERR_TIMED_OUT = 49,
	SEND_ERR_INVALID_DATA = 0x10000002,
	SEND_ERR_TOO_SMALL = 0x10000008,
	SEND_ERR_INVALID_NOTIFY = 0x1000000b,
	SEND_ERR_INVALID_TYPE = 0x1000000f,
	RCV_ERR_TIMED_OUT = 0x10004003,
	MIG_BAD_ID = -303,
	CALENDAR_CLOCK_ID = 1,
	SYNC_FIFO = 0,
};

static unsigned int slen(const char *s)
{
	unsigned int n = 0;
	while (s[n]) n++;
	return n;
}

static void puts1(const char *s) { write(1, s, slen(s)); }

static void putu32(uint32_t v)
{
	char buf[16];
	int i = 0;
	if (v == 0) {
		puts1("0");
		return;
	}
	while (v > 0) {
		buf[i++] = (char)('0' + (v % 10u));
		v /= 10u;
	}
	char out[16];
	for (int j = 0; j < i; j++) out[j] = buf[i - 1 - j];
	write(1, out, (unsigned long)i);
}

static void kv(const char *k, int v)
{
	puts1(k);
	puts1(v ? "=1\n" : "=0\n");
}

static void zfill(void *p, unsigned int n)
{
	unsigned char *b = (unsigned char *)p;
	for (unsigned int i = 0; i < n; i++) b[i] = 0;
}

static unsigned int bits(unsigned int rem, unsigned int loc)
{
	return rem | (loc << 8);
}

static uint32_t parse_u32(const char *s)
{
	uint32_t v = 0;
	for (; *s >= '0' && *s <= '9'; s++) v = v * 10u + (uint32_t)(*s - '0');
	return v;
}

int main(int argc, char **argv)
{
	uint32_t ref_hi = (argc > 1) ? parse_u32(argv[1]) : 0u;
	mach_port_t task = mach_task_self();
	mach_port_t task2 = mach_task_self();
	mach_port_t thr = mach_thread_self();
	mach_port_t host = mach_host_self();
	mach_port_t rp = mach_reply_port();
	int task_ok = (task != 0 && task == task2 && thr != 0 && host != 0 && rp != 0 && rp != task && rp != host);
	if (thr) mach_port_deallocate(task, thr);

	mach_port_t q = 0;
	int port_ok = 0;
	int desc_ok = 0;
	if (mach_port_allocate(task, RIGHT_RECV, &q) == 0 && q != 0) {
		if (mach_port_insert_right(task, q, q, DISP_MAKE_SEND) == 0) {
			uint32_t mb[16];
			zfill(mb, sizeof mb);
			mb[0] = bits(DISP_COPY_SEND, 0);
			mb[1] = 32;
			mb[2] = q;
			mb[5] = 0x7100u;
			mb[6] = 0x11223344u;
			mb[7] = 0xaabbccddu;
			int skr = mach_msg(mb, OPT_SEND | OPT_STMO, 32, 0, 0, 1000u, 0);
			zfill(mb, sizeof mb);
			int rkr = mach_msg(mb, OPT_RCV | OPT_RTMO, 0, sizeof mb, q, 1000u, 0);
			int tkr = mach_msg(mb, OPT_RCV | OPT_RTMO, 0, sizeof mb, q, 20u, 0);
			port_ok = (skr == 0 && rkr == 0 && mb[1] == 32u && mb[5] == 0x7100u &&
			           mb[6] == 0x11223344u && mb[7] == 0xaabbccddu && tkr == RCV_ERR_TIMED_OUT);

			/* Send invalid descriptors to q (a real send right) so only validate_mach_msg_buf can reject them. */
			uint32_t db[16];
			zfill(db, sizeof db);
			db[0] = bits(DISP_COPY_SEND, 0); db[1] = 20; db[2] = q;
			int e_small = mach_msg(db, OPT_SEND, 20, 0, 0, 0, 0);
			int e_opt = mach_msg(db, 0x80000000u, 24, 0, 0, 0, 0);
			int e_notify = mach_msg(db, OPT_SEND, 24, 0, 0, 0, rp);
			int e_oof_s = mach_msg((void *)0xfffffffcu, OPT_SEND, 24, 0, 0, 0, 0);
			int e_oof_r = mach_msg((void *)0xfffffffcu, OPT_RCV, 0, 24, q, 0, 0);

			zfill(db, sizeof db);
			db[0] = MSG_COMPLEX | bits(DISP_COPY_SEND, 0); db[1] = 40; db[2] = q; db[6] = 1u;
			((unsigned char *)db)[39] = 1u; /* MACH_MSG_OOL_DESCRIPTOR */
			int e_ool = mach_msg(db, OPT_SEND, 40, 0, 0, 0, 0);

			((unsigned char *)db)[39] = 2u; /* MACH_MSG_OOL_PORTS_DESCRIPTOR */
			int e_oolp = mach_msg(db, OPT_SEND, 40, 0, 0, 0, 0);

			db[6] = 10u; /* ndesc exceeds message size */
			int e_ndesc = mach_msg(db, OPT_SEND, 40, 0, 0, 0, 0);

			desc_ok = (e_small == SEND_ERR_TOO_SMALL && e_opt == KERN_ERR_BAD_ARG &&
			           e_notify == SEND_ERR_INVALID_NOTIFY && e_ool == SEND_ERR_INVALID_TYPE &&
			           e_oolp == SEND_ERR_INVALID_TYPE && e_ndesc == SEND_ERR_INVALID_DATA &&
			           e_oof_s == SEND_ERR_INVALID_DATA && e_oof_r == 0x10004008);
			mach_port_deallocate(task, q);
		}
		mach_port_mod_refs(task, q, RIGHT_RECV, -1);
	}

	uint32_t va = 0, va_fix = 0;
	int vm_ok = 0;
	if (vm_allocate(task, &va, 8192u, 1) == 0 && va >= 0x40000000u && va < 0x7f000000u && (va & 0xfffu) == 0) {
		volatile uint32_t *vp = (volatile uint32_t *)va;
		vp[0] = 0x71c0de42u;
		vp[1024] = 0x55aa1234u;
		uint32_t v0 = vp[0], v1 = vp[1024];
		va_fix = va;
		int ov = vm_allocate(task, &va_fix, 4096u, 0);
		int bad = vm_allocate(task, (unsigned int *)0x100u, 4096u, 1);
		int oof_vm = vm_allocate(task, (unsigned int *)0xfffffffcu, 4096u, 1);
		int oof_pa = mach_port_allocate(task, RIGHT_RECV, (mach_port_t *)0xfffffffcu);
		int oof_tb = mach_timebase_info((struct mach_timebase_info_data *)0xfffffffcu);
		int zok = vm_allocate(task, &va_fix, 0u, 1);
		int de = vm_deallocate(task, va, 8192u);
		va_fix = va;
		int re = vm_allocate(task, &va_fix, 4096u, 0);
		int de2 = (re == 0) ? vm_deallocate(task, va_fix, 4096u) : -1;
		vm_ok = (v0 == 0x71c0de42u && v1 == 0x55aa1234u && ov == KERN_ERR_NO_SPACE &&
		         bad == KERN_ERR_BAD_ADDR && oof_vm == KERN_ERR_BAD_ADDR &&
		         oof_pa == KERN_ERR_BAD_ADDR && oof_tb == KERN_ERR_BAD_ADDR &&
		         zok == 0 && de == 0 && re == 0 && va_fix == va && de2 == 0);
	}

	uint32_t mig[16];
	int mig_ok = 0;
	{
		/* Whitelisted TASK_HOST_PORT (2) returns copyout complex 40B header with host port. */
		zfill(mig, sizeof mig);
		mig[0] = bits(DISP_COPY_SEND, DISP_MAKE_ONCE); mig[1] = 36; mig[2] = task; mig[3] = rp;
		mig[5] = 3409u; mig[7] = 1u; mig[8] = 2u; /* TASK_HOST_PORT */
		int mk1 = mach_msg(mig, OPT_SEND | OPT_RCV, 36, 40, rp, 0, 0);
		int r1_ok = (mk1 == 0 && mig[0] == (MSG_COMPLEX | BITS_COPYOUT_ONCE) && mig[1] == 40u &&
		             mig[2] == 0u && mig[3] == rp && mig[5] == 3509u && mig[6] == 1u && mig[7] == host);
		if (r1_ok && mig[7]) mach_port_deallocate(task, mig[7]);

		/* Non-whitelisted TASK_BOOTSTRAP_PORT (4) must be rejected with KERN_INVALID_ARGUMENT (4). */
		zfill(mig, sizeof mig);
		mig[0] = bits(DISP_COPY_SEND, DISP_MAKE_ONCE); mig[1] = 36; mig[2] = task; mig[3] = rp;
		mig[5] = 3409u; mig[7] = 1u; mig[8] = 4u; /* TASK_BOOTSTRAP_PORT */
		int mk1b = mach_msg(mig, OPT_SEND | OPT_RCV, 36, 40, rp, 0, 0);
		int r1b_ok = (mk1b == 0 && mig[0] == BITS_COPYOUT_ONCE && mig[1] == 36u && mig[2] == 0u &&
		              mig[3] == rp && mig[5] == 3509u && ((unsigned char *)mig)[28] == 1u &&
		              mig[8] == (uint32_t)KERN_ERR_BAD_ARG);

		zfill(mig, sizeof mig);
		mig[0] = bits(DISP_COPY_SEND, DISP_MAKE_ONCE); mig[1] = 36; mig[2] = task; mig[3] = rp;
		mig[5] = 3409u; mig[7] = 1u; mig[8] = 99u;
		int mk2 = mach_msg(mig, OPT_SEND | OPT_RCV, 36, 40, rp, 0, 0);
		int r2_ok = (mk2 == 0 && mig[0] == BITS_COPYOUT_ONCE && mig[1] == 36u && mig[2] == 0u &&
		             mig[3] == rp && mig[5] == 3509u && ((unsigned char *)mig)[28] == 1u &&
		             mig[8] == (uint32_t)KERN_ERR_BAD_ARG);

		zfill(mig, sizeof mig);
		mig[0] = bits(DISP_COPY_SEND, DISP_MAKE_ONCE); mig[1] = 36; mig[2] = task; mig[3] = rp;
		mig[5] = 9999u; mig[7] = 1u;
		int mk3 = mach_msg(mig, OPT_SEND | OPT_RCV, 36, 40, rp, 0, 0);
		int r3_ok = (mk3 == 0 && mig[0] == BITS_COPYOUT_ONCE && mig[1] == 36u && mig[2] == 0u &&
		             mig[3] == rp && mig[5] == 10099u && ((unsigned char *)mig)[28] == 1u &&
		             (int)mig[8] == MIG_BAD_ID);

		zfill(mig, sizeof mig);
		mig[0] = bits(DISP_COPY_SEND, DISP_MAKE_ONCE); mig[1] = 36; mig[2] = host; mig[3] = rp;
		mig[5] = 9999u; mig[7] = 1u;
		int mk4 = mach_msg(mig, OPT_SEND | OPT_RCV, 36, 40, rp, 0, 0);
		int r4_ok = (mk4 == 0 && mig[0] == BITS_COPYOUT_ONCE && mig[1] == 36u && mig[2] == 0u &&
		             mig[3] == rp && mig[5] == 10099u && ((unsigned char *)mig)[28] == 1u &&
		             (int)mig[8] == MIG_BAD_ID);

		mig_ok = (r1_ok && r1b_ok && r2_ok && r3_ok && r4_ok);
	}

	int swtch_ok = (swtch_pri(0) == 0);

	mach_port_t sem = 0;
	int sem_ok = 0;
	if (semaphore_create(task, &sem, SYNC_FIFO, 0) == 0 && sem != 0) {
		int s1 = semaphore_signal(sem);
		int w1 = semaphore_wait(sem);
		int s2 = semaphore_signal_all(sem);
		struct mach_timespec_data to = { 0u, 1000000 };
		int tw = semaphore_timedwait(sem, to);
		/* Hold 2 send refs: COPY_SEND (19) leaves both alive; MOVE_SEND (17) consumes exactly 1. */
		int mr_add = mach_port_mod_refs(task, sem, RIGHT_SEND, 1);
		uint32_t sd[12];
		zfill(sd, sizeof sd);
		sd[0] = MSG_COMPLEX | bits(DISP_COPY_SEND, DISP_MAKE_ONCE);
		sd[1] = 40; sd[2] = task; sd[3] = rp; sd[5] = 3419u; sd[6] = 1u; sd[7] = sem;
		((unsigned char *)sd)[38] = 19u; /* MACH_MSG_TYPE_COPY_SEND */
		int c_kr = mach_msg(sd, OPT_SEND | OPT_RCV, 40, 36, rp, 0, 0);
		int c_ref_ok = (c_kr == 0 && sd[5] == 3519u && sd[8] == 0u &&
		                mach_port_mod_refs(task, sem, RIGHT_SEND, -2) == 0);
		mach_port_t sem2 = 0;
		int m_ref_ok = 0;
		if (semaphore_create(task, &sem2, SYNC_FIFO, 0) == 0 && sem2 != 0 &&
		    mach_port_mod_refs(task, sem2, RIGHT_SEND, 1) == 0) {
			int ds = semaphore_destroy(task, sem2);
			int dec1 = mach_port_mod_refs(task, sem2, RIGHT_SEND, -1);
			int dec2 = mach_port_mod_refs(task, sem2, RIGHT_SEND, -1);
			m_ref_ok = (ds == 0 && dec1 == 0 && dec2 != 0);
		}
		sem_ok = (s1 == 0 && w1 == 0 && s2 == 0 && tw == KERN_ERR_TIMED_OUT &&
		          mr_add == 0 && c_ref_ok && m_ref_ok);
	}

	struct mach_timebase_info_data tb = { 0, 0 };
	int timebase_ok = (mach_timebase_info(&tb) == 0 && tb.numer > 0 && tb.denom > 0);

	uint64_t (*abs_fn)(void) = mach_absolute_time;
	uint64_t t1 = 0, t2 = 0;
	__asm__ volatile("xorl %%edx, %%edx; call *%1" : "=A"(t1) : "r"(abs_fn) : "ecx", "cc");
	for (volatile int i = 0; i < 10000; i++) {}
	__asm__ volatile("xorl %%edx, %%edx; call *%1" : "=A"(t2) : "r"(abs_fn) : "ecx", "cc");
	int abs_ok = (t1 != 0 && t2 >= t1 && (ref_hi == 0u || ((uint32_t)(t1 >> 32) >= ref_hi && (uint32_t)(t2 >> 32) >= ref_hi)));

	mach_port_t cs = 0;
	struct mach_timespec_data mts = { 0, -1 };
	int clock_ok = 0;
	if (host_get_clock_service(host, CALENDAR_CLOCK_ID, &cs) == 0 && cs != 0) {
		int ckr = clock_get_time(cs, &mts);
		int dkr = mach_port_deallocate(task, cs);
		clock_ok = (ckr == 0 && dkr == 0 && mts.tv_sec >= 1700000000u && mts.tv_nsec >= 0 && mts.tv_nsec < 1000000000);
	}

	mach_port_deallocate(task, host);
	mach_port_mod_refs(task, rp, RIGHT_RECV, -1);

	kv("task_ok", task_ok);
	kv("port_ok", port_ok);
	kv("desc_ok", desc_ok);
	kv("vm_ok", vm_ok);
	kv("mig_ok", mig_ok);
	kv("swtch_ok", swtch_ok);
	kv("sem_ok", sem_ok);
	kv("timebase_ok", timebase_ok);
	kv("abs_ok", abs_ok);
	kv("clock_ok", clock_ok);
	puts1("tb_numer="); putu32(tb.numer); puts1("\n");
	puts1("tb_denom="); putu32(tb.denom); puts1("\n");

	if (!abs_ok) return 10;
	if (!desc_ok) return 11;
	if (!mig_ok) return 12;
	if (!vm_ok) return 13;
	if (!timebase_ok) return 14;
	if (!port_ok) return 15;
	if (!task_ok) return 16;
	if (!sem_ok) return 17;
	if (!clock_ok) return 18;
	if (!swtch_ok) return 19;
	return 0;
}
