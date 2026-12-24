/* SPDX-License-Identifier: GPL-3.0-only */
/* PPC guest for Mach M5: exercises task_self, reply_port, port_allocate, vm_allocate, MIG 3409/-303,
 * XPC bootstrap_look_up (allowed echo + denied host service), and echo_service round trip. */
#include "sys_ppc.h"
IMPORT(int, vm_allocate, (unsigned, unsigned *, unsigned, int));
IMPORT(int, vm_deallocate, (unsigned, unsigned, unsigned));
IMPORT(int, mach_port_allocate, (unsigned, unsigned, unsigned *));
IMPORT(int, mach_port_deallocate, (unsigned, unsigned));
IMPORT(int, mach_port_mod_refs, (unsigned, unsigned, unsigned, int));
IMPORT(int, mach_port_insert_right, (unsigned, unsigned, unsigned, unsigned));
IMPORT(unsigned, mach_reply_port, (void));
IMPORT(unsigned, mach_task_self, (void));
IMPORT(int, mach_msg, (void *, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned));
#define vm_allocate vm_allocate_imp
#define vm_deallocate vm_deallocate_imp
#define mach_port_allocate mach_port_allocate_imp
#define mach_port_deallocate mach_port_deallocate_imp
#define mach_port_mod_refs mach_port_mod_refs_imp
#define mach_port_insert_right mach_port_insert_right_imp
#define mach_reply_port mach_reply_port_imp
#define mach_task_self mach_task_self_imp
#define mach_msg mach_msg_imp

enum {
	MSG_COMPLEX = 0x80000000u, OPT_SEND = 1u, OPT_RCV = 2u, OPT_STMO = 0x10u, OPT_RTMO = 0x100u,
	DISP_COPY_SEND = 19u, DISP_MAKE_SEND = 20u, DISP_MAKE_ONCE = 21u, RIGHT_RECV = 1u,
	ERR_TIMED_OUT = 0x10004003, ERR_NO_SPACE = 3, ERR_BAD_ADDR = 1, ERR_UNKNOWN_SVC = 0x44e,
	LOOKUP_ID = 0x400000cfu, REPLY_ID = 0x20000000u, MAGIC = 0x40585043u,
	T_DICT = 0xf000u, T_I64 = 0x3000u, T_U64 = 0x4000u, T_STR = 0x9000u, T_SEND = 0xd000u,
};

static unsigned slen(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
static void puts1(const char *s) { write(1, s, slen(s)); }
static void kv(const char *k, int v) { puts1(k); puts1(v ? "=1\n" : "=0\n"); }
static void zfill(void *p, unsigned n) { unsigned char *b = (unsigned char *)p; for (unsigned i = 0; i < n; i++) b[i] = 0; }
static void put_le32(unsigned char *p, unsigned v)
{
	p[0] = (unsigned char)(v & 0xffu); p[1] = (unsigned char)((v >> 8) & 0xffu);
	p[2] = (unsigned char)((v >> 16) & 0xffu); p[3] = (unsigned char)((v >> 24) & 0xffu);
}
static unsigned get_le32(const unsigned char *p)
{
	return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}
static unsigned char *put_key(unsigned char *p, const char *s)
{
	unsigned n = slen(s) + 1, pad = (n + 3u) & ~3u;
	zfill(p, pad);
	for (unsigned i = 0; i < n; i++) p[i] = (unsigned char)s[i];
	return p + pad;
}
static unsigned bits(unsigned rem, unsigned loc) { return rem | (loc << 8); }

static int bs_lookup(unsigned bp, const char *name, unsigned *out_port, int *out_err)
{
	static unsigned m[256];
	unsigned char *b = (unsigned char *)m;
	zfill(m, sizeof m);
	m[6] = 1u;
	m[7] = bp;
	b[38] = (unsigned char)DISP_COPY_SEND;
	b[39] = 0;
	unsigned char *p = b + 40;
	put_le32(p, MAGIC); p += 4;
	put_le32(p, 5u); p += 4;
	put_le32(p, T_DICT); p += 4;
	unsigned char *lenp = p; p += 4;
	put_le32(p, 5u); p += 4;
	p = put_key(p, "handle"); put_le32(p, T_U64); p += 4; put_le32(p, 0); p += 4; put_le32(p, 0); p += 4;
	p = put_key(p, "flags"); put_le32(p, T_U64); p += 4; put_le32(p, 0); p += 4; put_le32(p, 0); p += 4;
	p = put_key(p, "name"); put_le32(p, T_STR); p += 4;
	unsigned n = slen(name) + 1, pad = (n + 3u) & ~3u;
	put_le32(p, n); p += 4;
	for (unsigned i = 0; i < n; i++) p[i] = (unsigned char)name[i];
	p += pad;
	p = put_key(p, "type"); put_le32(p, T_U64); p += 4; put_le32(p, 7u); p += 4; put_le32(p, 0); p += 4;
	p = put_key(p, "domain-port"); put_le32(p, T_SEND); p += 4;
	put_le32(lenp, (unsigned)(p - (lenp + 4)));
	unsigned sz = (unsigned)(p - b);
	unsigned rp = mach_reply_port();
	m[0] = MSG_COMPLEX | bits(DISP_COPY_SEND, DISP_MAKE_ONCE);
	m[1] = sz; m[2] = bp; m[3] = rp; m[4] = 0; m[5] = LOOKUP_ID;
	int kr = mach_msg(m, OPT_SEND | OPT_RCV | OPT_RTMO, sz, sizeof m, rp, 3000u, 0);
	mach_port_mod_refs(mach_task_self(), rp, RIGHT_RECV, -1);
	if (kr || m[5] != REPLY_ID || m[1] < 24u || m[1] > sizeof m) return -1;
	if (m[0] & MSG_COMPLEX) {
		if (m[1] < 40u || m[6] != 1u) return -2;
		*out_port = m[7];
		if (out_err) *out_err = 0;
		return 0;
	}
	for (unsigned off = 24; off + 20 <= m[1]; off += 4) {
		if (get_le32(b + off) == 0x6f727265u && get_le32(b + off + 4) == 0x72u &&
		    get_le32(b + off + 8) == T_I64 && get_le32(b + off + 16) == 0u) {
			if (out_err) *out_err = (int)get_le32(b + off + 12);
			return 1;
		}
	}
	return -3;
}

int main(void)
{
	unsigned task = mach_task_self(), task2 = mach_task_self(), rp = mach_reply_port();
	int task_ok = (task != 0 && task == task2 && rp != 0 && rp != task);

	unsigned q = 0;
	int port_ok = 0;
	if (mach_port_allocate(task, RIGHT_RECV, &q) == 0 && q != 0) {
		if (mach_port_insert_right(task, q, q, DISP_MAKE_SEND) == 0) {
			unsigned mb[16];
			zfill(mb, sizeof mb);
			mb[0] = bits(DISP_COPY_SEND, 0); mb[1] = 28; mb[2] = q; mb[5] = 0x5100u; mb[6] = 0xfeedfaceu;
			int skr = mach_msg(mb, OPT_SEND | OPT_STMO, 28, 0, 0, 1000u, 0);
			zfill(mb, sizeof mb);
			int rkr = mach_msg(mb, OPT_RCV | OPT_RTMO, 0, sizeof mb, q, 1000u, 0);
			int tkr = mach_msg(mb, OPT_RCV | OPT_RTMO, 0, sizeof mb, q, 50u, 0);
			port_ok = (skr == 0 && rkr == 0 && mb[1] == 28u && mb[5] == 0x5100u && mb[6] == 0xfeedfaceu && tkr == ERR_TIMED_OUT);
			mach_port_deallocate(task, q);
		}
		mach_port_mod_refs(task, q, RIGHT_RECV, -1);
	}

	unsigned va = 0, va_ov = 0;
	int vm_ok = 0;
	if (vm_allocate(task, &va, 8192u, 1) == 0 && va >= 0x20000000u && va < 0x70000000u && (va & 0xfffu) == 0) {
		volatile unsigned *vp = (volatile unsigned *)va;
		vp[0] = 0x4d35c0deu;
		unsigned got_v = vp[0];
		va_ov = va;
		int ov = vm_allocate(task, &va_ov, 4096u, 0);
		int bad = vm_allocate(task, (unsigned *)0x100u, 4096u, 1);
		int de = vm_deallocate(task, va, 8192u);
		vm_ok = (got_v == 0x4d35c0deu && ov == ERR_NO_SPACE && bad == ERR_BAD_ADDR && de == 0);
	}

	unsigned bp = 0, mig[16];
	zfill(mig, sizeof mig);
	mig[0] = bits(DISP_COPY_SEND, DISP_MAKE_ONCE); mig[1] = 36; mig[2] = task; mig[3] = rp; mig[5] = 3409u; mig[8] = 4u;
	int mk1 = mach_msg(mig, OPT_SEND | OPT_RCV, 36, 40, rp, 0, 0);
	bp = (mk1 == 0 && mig[1] == 40u && mig[5] == 3509u && (mig[0] & MSG_COMPLEX) && mig[6] == 1u) ? mig[7] : 0;
	zfill(mig, sizeof mig);
	mig[0] = bits(DISP_COPY_SEND, DISP_MAKE_ONCE); mig[1] = 36; mig[2] = task; mig[3] = rp; mig[5] = 3409u; mig[8] = 99u;
	int mk2 = mach_msg(mig, OPT_SEND | OPT_RCV, 36, 40, rp, 0, 0);
	int bad_which_ok = (mk2 == 0 && !(mig[0] & MSG_COMPLEX) && mig[1] == 36u && mig[5] == 3509u && ((unsigned char *)mig)[28] == 0 && mig[8] != 0);
	zfill(mig, sizeof mig);
	mig[0] = bits(DISP_COPY_SEND, DISP_MAKE_ONCE); mig[1] = 36; mig[2] = task; mig[3] = rp; mig[5] = 9999u;
	int mk3 = mach_msg(mig, OPT_SEND | OPT_RCV, 36, 40, rp, 0, 0);
	int bad_id_ok = (mk3 == 0 && !(mig[0] & MSG_COMPLEX) && mig[1] == 36u && mig[5] == 10099u && ((unsigned char *)mig)[28] == 0 && (int)mig[8] == -303);
	int mig_ok = (bp != 0 && bad_which_ok && bad_id_ok);

	unsigned echo_port = 0, denied_port = 0;
	int lookup_err = 0, denied_err = 0;
	int lookup_ok = (bp != 0 && bs_lookup(bp, "darling.test.echo", &echo_port, &lookup_err) == 0 && echo_port != 0);
	int denied_ok = (bp != 0 && bs_lookup(bp, "com.apple.system.opendirectoryd.api", &denied_port, &denied_err) == 1 && denied_err == ERR_UNKNOWN_SVC && denied_port == 0);
	if (denied_port) mach_port_deallocate(task, denied_port);

	int echo_ok = 0;
	if (lookup_ok) {
		unsigned em[16];
		zfill(em, sizeof em);
		em[0] = bits(DISP_COPY_SEND, DISP_MAKE_ONCE); em[1] = 32; em[2] = echo_port; em[3] = rp;
		em[5] = 0x4d35u; em[6] = 0x12345678u; em[7] = 0xdeadbeefu;
		int ekr = mach_msg(em, OPT_SEND | OPT_RCV | OPT_RTMO, 32, sizeof em, rp, 3000u, 0);
		echo_ok = (ekr == 0 && !(em[0] & MSG_COMPLEX) && em[1] == 32u && em[5] == 0x4d36u && em[6] == 0x12345678u && em[7] == 0xdeadbeefu);
		mach_port_deallocate(task, echo_port);
	}
	if (bp) mach_port_deallocate(task, bp);
	mach_port_mod_refs(task, rp, RIGHT_RECV, -1);

	kv("task_ok", task_ok);
	kv("port_ok", port_ok);
	kv("vm_ok", vm_ok);
	kv("mig_ok", mig_ok);
	kv("lookup_ok", lookup_ok);
	kv("denied_ok", denied_ok);
	kv("echo_ok", echo_ok);
	return (task_ok && port_ok && vm_ok && mig_ok && lookup_ok && denied_ok && echo_ok) ? 0 : 1;
}
