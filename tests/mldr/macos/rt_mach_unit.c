/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone unit test compiling dyld-port/rt/rt_mach.c directly at -O2: verifies mach_init, mach_msg queue loopback,
 * kobject MIG query, and mach_msg_overwrite in-place vs distinct receive buffer rejection. */
#include <dlfcn.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stddef.h>
#include "../../../src/startup/mldr/macos/libsystem/mach_host_ops.h"

typedef unsigned int port_t;
extern port_t mach_task_self_;
void mach_init(const char **apple);
port_t task_self_trap(void);
unsigned long long mach_absolute_time(void);
int mach_port_allocate(port_t t, int right, port_t *name);
int mach_port_mod_refs(port_t t, port_t name, int right, int delta);
int mach_port_insert_right(port_t t, port_t name, port_t poly, int ptype);
int mach_msg(void *m, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify);
int mach_msg_overwrite(void *m, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify, void *rm, unsigned rl);

int rt_errno;

typedef struct { unsigned bits, size, remote, local, voucher; int id; } hdr_t;
enum { O_SEND = 1, O_RCV = 2, O_RCV_TIMEOUT = 0x100, RIGHT_RECEIVE = 1, MAKE_SEND = 20, MAKE_ONCE = 21, COPY_SEND = 19 };
enum { KR_INVALID_ARGUMENT = 4, KR_NOT_SUPPORTED = 46 };

static int g_msg_hits, g_ow_hits;
static void *g_last_ow_rm;
static unsigned g_last_ow_rl;

static int fake_msg(void *msg, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify)
{
	(void)msg; (void)opt; (void)ssz; (void)rsz; (void)rn; (void)to; (void)notify;
	g_msg_hits++;
	return 0x2a2a;
}

static int fake_ow(void *msg, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify, void *rm, unsigned rl)
{
	(void)msg; (void)opt; (void)ssz; (void)rsz; (void)rn; (void)to; (void)notify;
	g_ow_hits++;
	g_last_ow_rm = rm;
	g_last_ow_rl = rl;
	return 0x3b3b;
}

static int expect_init_die70(const char **apple)
{
	fflush(NULL);
	pid_t pid = fork();
	if (pid < 0) return -1;
	if (pid == 0) {
		mach_init(apple);
		_exit(0);
	}
	int st = 0;
	if (waitpid(pid, &st, 0) != pid) return -1;
	return (WIFEXITED(st) && WEXITSTATUS(st) == 70) ? 0 : -1;
}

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

	/* mach_msg_overwrite: separate receive buffer (rm != m), plus rm == m (uses rl) and rm == 0 (uses rsz). */
	unsigned alt[24];
	memset(&m, 0, sizeof m);
	m.h.bits = COPY_SEND; m.h.size = 28; m.h.remote = q; m.h.id = 0x54; m.val = 0x11223344u;
	if (mach_msg_overwrite(&m, O_SEND, 28, 0, 0, 0, 0, 0, 0)) return 13;
	memset(&m, 0xaa, sizeof m);
	memset(alt, 0, sizeof alt);
	if (mach_msg_overwrite(&m, O_RCV | O_RCV_TIMEOUT, 0, 4, q, 1000, 0, alt, sizeof alt)) return 32;
	if (alt[5] != 0x54 || alt[6] != 0x11223344u || m.h.bits != 0xaaaaaaaau || m.val != 0xaaaaaaaau) return 33;

	/* Send+Rcv with rm != m and rl >= ssz: kobject MIG 3409 leaves send buffer km byte-identical. */
	memset(&km, 0, sizeof km);
	km.h.bits = COPY_SEND | (MAKE_ONCE << 8);
	km.h.size = 36; km.h.remote = t; km.h.local = rp; km.h.id = 3409;
	km.ndr1 = 1; km.which = 4;
	unsigned char km_orig[sizeof km];
	memcpy(km_orig, &km, sizeof km);
	memset(alt, 0, sizeof alt);
	if (mach_msg_overwrite(&km, O_SEND | O_RCV | O_RCV_TIMEOUT, 36, 4, rp, 2000, 0, alt, sizeof alt)) return 34;
	if (memcmp(&km, km_orig, sizeof km) != 0) return 35;
	if (!(alt[0] & 0x80000000u) || !alt[7]) return 36;

	/* Send+Rcv with rm != m and rl < ssz (ssz = 64 <= 4096, rl = 48): queue 32B first so reply fits in 48B. */
	struct { hdr_t h; unsigned val, pad[9]; } big;
	memset(&big, 0, sizeof big);
	big.h.bits = COPY_SEND; big.h.size = 32; big.h.remote = q; big.h.id = 0x57; big.val = 0x55aa55aau;
	if (mach_msg_overwrite(&big, O_SEND, 32, 0, 0, 0, 0, 0, 0)) return 37;
	memset(&big, 0, sizeof big);
	memset(big.pad, 0x33, sizeof big.pad);
	big.h.bits = COPY_SEND; big.h.size = 64; big.h.remote = q; big.h.id = 0x58; big.val = 0x12345678u;
	unsigned char big_orig[sizeof big];
	memcpy(big_orig, &big, sizeof big);
	memset(alt, 0, sizeof alt);
	if (mach_msg_overwrite(&big, O_SEND | O_RCV | O_RCV_TIMEOUT, 64, 4, q, 1000, 0, alt, 48)) return 38;
	if (memcmp(&big, big_orig, sizeof big) != 0) return 39;
	if (alt[5] != 0x57 || alt[6] != 0x55aa55aau) return 41;
	/* Drain the 64B message we just sent so the queue is clean for subsequent rm == m checks (64B + 8B trailer). */
	if (mach_msg(alt, O_RCV | O_RCV_TIMEOUT, 0, sizeof alt, q, 1000, 0)) return 42;

	/* Send+Rcv with rm != m, rl < ssz, and ssz > 4096: refused with KR_NOT_SUPPORTED. */
	if (mach_msg_overwrite(&big, O_SEND | O_RCV, 4100, 4, q, 0, 0, alt, 48) != KR_NOT_SUPPORTED) return 40;

	/* rm == m uses rl (not rsz) and rm == 0 uses rsz. */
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

	/* Host fallback ops table via apple[] ("darling_mach_ops=0x..." + "darling_mach_mode=fallback"). */
	_Static_assert(offsetof(struct darling_mach_host_ops, mach_msg_fn) == 8 &&
		offsetof(struct darling_mach_host_ops, mach_msg_overwrite_fn) == 16, "host ops layout drifted from rt_mach.c");
	struct darling_mach_host_ops fake = { .magic = DARLING_MACH_HOST_OPS_MAGIC, .version = DARLING_MACH_HOST_OPS_VER, .mach_msg_fn = (void *)fake_msg, .mach_msg_overwrite_fn = (void *)fake_ow };
	char ops_str[64];
	snprintf(ops_str, sizeof ops_str, "darling_mach_ops=0x%llx", (unsigned long long)(uintptr_t)&fake);
	const char *fb_apple[3] = { ops_str, "darling_mach_mode=fallback", 0 };
	mach_init(fb_apple);
	if (mach_msg(&m, O_SEND, 28, 0, 0, 0, 0) != 0x2a2a || g_msg_hits != 1) return 24;
	if (mach_msg_overwrite(&m, O_RCV, 0, sizeof m, q, 0, 0, alt, sizeof alt) != 0x3b3b ||
	    g_ow_hits != 1 || g_last_ow_rm != alt || g_last_ow_rl != sizeof alt) return 25;

	/* mach_msg_overwrite_fn == NULL: rejected at init, never a silent raw-trap fallback. */
	fake.mach_msg_overwrite_fn = NULL;
	if (expect_init_die70(fb_apple) != 0) return 29;
	fake.mach_msg_overwrite_fn = (void *)fake_ow;

	/* Negative fallback controls: missing ops or bad mode must exit 70 loudly. */
	const char *no_ops[2] = { "darling_mach_mode=fallback", 0 };
	if (expect_init_die70(no_ops) != 0) return 26;
	fake.magic = 0xdeadbeefu;
	if (expect_init_die70(fb_apple) != 0) return 27;
	const char *bad_mode[2] = { "darling_mach_mode=bogus", 0 };
	if (expect_init_die70(bad_mode) != 0) return 28;

	const char *rst[1] = { 0 };
	mach_init(rst);

	/* mach_absolute_time must match host sleep-adjusted uptime (trap -3, not raw cntvct_el0). */
	void *ls = dlopen("/usr/lib/libSystem.B.dylib", RTLD_NOW);
	unsigned long long (*host_abs)(void) = ls ? (unsigned long long (*)(void))dlsym(ls, "mach_absolute_time") : NULL;
	if (!ls || !host_abs) return 31;
	unsigned long long h0 = host_abs();
	unsigned long long g = mach_absolute_time();
	unsigned long long h1 = host_abs();
	if (!g || g < h0 || g > h1) return 30;
	return 0;
}
