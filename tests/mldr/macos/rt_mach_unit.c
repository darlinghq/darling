/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone unit test compiling dyld-port/rt/rt_mach.c directly at -O2: verifies mach_init, mach_msg queue loopback,
 * kobject MIG query, and mach_msg_overwrite in-place vs distinct receive buffer rejection. */
#include <stdio.h>
#include <string.h>

typedef unsigned int port_t;
extern port_t mach_task_self_;
void mach_init(const char **apple);
port_t task_self_trap(void);
int mach_port_allocate(port_t t, int right, port_t *name);
int mach_port_mod_refs(port_t t, port_t name, int right, int delta);
int mach_port_insert_right(port_t t, port_t name, port_t poly, int ptype);
int mach_msg(void *m, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify);
int mach_msg_overwrite(void *m, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify, void *rm, unsigned rl);

int rt_errno;

typedef struct { unsigned bits, size, remote, local, voucher; int id; } hdr_t;
enum { O_SEND = 1, O_RCV = 2, O_RCV_TIMEOUT = 0x100, RIGHT_RECEIVE = 1, MAKE_SEND = 20, MAKE_ONCE = 21, COPY_SEND = 19 };
enum { KR_INVALID_ARGUMENT = 4, KR_NOT_SUPPORTED = 46 };

int main(void)
{
	const char *apple[1] = { 0 };
	mach_init(apple);
	if (!mach_task_self_ || mach_task_self_ != task_self_trap()) return 2;

	port_t t = mach_task_self_, q = 0;
	if (mach_port_allocate(t, RIGHT_RECEIVE, &q)) return 3;
	if (mach_port_insert_right(t, q, q, MAKE_SEND)) return 4;

	struct { hdr_t h; unsigned val, pad[8]; } m;
	memset(&m, 0, sizeof m);
	m.h.bits = COPY_SEND; m.h.size = 28; m.h.remote = q; m.h.id = 0x1234; m.val = 0xfeedfaceu;
	if (mach_msg(&m, O_SEND, 28, 0, 0, 0, 0)) return 5;
	memset(&m, 0, sizeof m);
	if (mach_msg(&m, O_RCV | O_RCV_TIMEOUT, 0, sizeof m, q, 1000, 0)) return 6;
	if (m.h.id != 0x1234 || m.val != 0xfeedfaceu) return 7;

	/* Kobject MIG call (task_get_special_port bootstrap=4): exercises dest_class() M_CLASS_KOBJECT path. */
	port_t rp = 0;
	if (mach_port_allocate(t, RIGHT_RECEIVE, &rp)) return 8;
	struct { hdr_t h; unsigned ndr0, ndr1, which, pad[16]; } km;
	memset(&km, 0, sizeof km);
	km.h.bits = COPY_SEND | (MAKE_ONCE << 8);
	km.h.size = 36; km.h.remote = t; km.h.local = rp; km.h.id = 3409;
	km.ndr1 = 1; km.which = 4;
	if (mach_msg(&km, O_SEND | O_RCV | O_RCV_TIMEOUT, 36, sizeof km, rp, 2000, 0)) return 9;
	if (!(km.h.bits & 0x80000000u) || !km.ndr1) return 10;
	/* Kobject send-only call with rsz > 0 and valid local port promotes to send+rcv without SIGKILL. */
	memset(&km, 0, sizeof km);
	km.h.bits = COPY_SEND | (MAKE_ONCE << 8);
	km.h.size = 36; km.h.remote = t; km.h.local = rp; km.h.id = 3409;
	km.ndr1 = 1; km.which = 4;
	if (mach_msg(&km, O_SEND | O_RCV_TIMEOUT, 36, sizeof km, 0, 2000, 0)) return 18;
	if (!(km.h.bits & 0x80000000u) || !km.ndr1) return 19;

	/* Null send buffer, undersized complex send, and send-only kobject without rcv must return KR_INVALID_ARGUMENT. */
	if (mach_msg(0, O_SEND, 24, 0, 0, 0, 0) != KR_INVALID_ARGUMENT) return 11;
	struct { hdr_t h; unsigned pad[8]; } badk;
	memset(&badk, 0, sizeof badk);
	badk.h.bits = 0x80000000u | COPY_SEND; badk.h.size = 24; badk.h.remote = q;
	if (mach_msg(&badk, O_SEND, 24, 0, 0, 0, 0) != KR_INVALID_ARGUMENT) return 17;
	memset(&badk, 0, sizeof badk);
	badk.h.bits = COPY_SEND; badk.h.size = 24; badk.h.remote = t;
	if (mach_msg(&badk, O_SEND, 24, 0, 0, 0, 0) != KR_INVALID_ARGUMENT) return 12;

	/* mach_msg_overwrite: distinct receive buffer refused (46); rm == m uses rl (not rsz) and rm == 0 uses rsz. */
	unsigned alt[16];
	if (mach_msg_overwrite(&m, O_RCV, 0, sizeof m, q, 0, 0, alt, sizeof alt) != KR_NOT_SUPPORTED) return 13;
	memset(&m, 0, sizeof m);
	m.h.bits = COPY_SEND; m.h.size = 28; m.h.remote = q; m.h.id = 0x55; m.val = 0xcafebabeu;
	if (mach_msg_overwrite(&m, O_SEND, 28, 0, 0, 0, 0, 0, 0)) return 14;
	memset(&m, 0, sizeof m);
	if (mach_msg_overwrite(&m, O_RCV | O_RCV_TIMEOUT, 0, 4, q, 1000, 0, &m, sizeof m)) return 15;
	if (m.h.id != 0x55 || m.val != 0xcafebabeu) return 16;
	memset(&m, 0, sizeof m);
	m.h.bits = COPY_SEND; m.h.size = 28; m.h.remote = q; m.h.id = 0x56; m.val = 0xdeadbeefu;
	if (mach_msg_overwrite(&m, O_SEND, 28, 0, 0, 0, 0, 0, 0)) return 20;
	if (mach_msg_overwrite(&m, O_RCV | 0x4 | O_RCV_TIMEOUT, 0, sizeof m, q, 1000, 0, &m, 4) == 0) return 21;
	memset(&m, 0, sizeof m);
	if (mach_msg_overwrite(&m, O_RCV | O_RCV_TIMEOUT, 0, sizeof m, q, 1000, 0, 0, 4)) return 22;
	if (m.h.id != 0x56 || m.val != 0xdeadbeefu) return 23;

	mach_port_mod_refs(t, rp, RIGHT_RECEIVE, -1);
	mach_port_mod_refs(t, q, RIGHT_RECEIVE, -1);
	return 0;
}
