/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone per-OS probe for trap -47 (mach_msg2_trap) assumptions: queue loopback, timeout, complex port transfer,
 * kobject MIG 3230 classification, MIG 3409 task_get_special_port, and zero-class negative SIGKILL. */
#include "mach_msg.h"

#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <unistd.h>

typedef mach_u32 mach_port_t;
enum { MIG_KOBJECT = 3230, MIG_TASK_GET_SPECIAL = 3409, KOBJECT_NONE = 0xffffffffu };

static mach_port_t task_self(void) { return (mach_port_t)MACH_T1(MACH_N_TASK_SELF, 0); }
static mach_port_t reply_port(void) { return (mach_port_t)MACH_T1(MACH_N_REPLY_PORT, 0); }
static int port_alloc(mach_port_t t, mach_port_t *p) { return (int)MACH_T3(MACH_N_PORT_ALLOCATE, t, MACH_RIGHT_RECEIVE, p); }
static int port_ins(mach_port_t t, mach_port_t p) { return (int)MACH_T4(MACH_N_PORT_INSERT_RIGHT, t, p, p, 20); }

static int run_forked(int (*fn)(void), int *out_st)
{
	fflush(NULL);
	pid_t pid = fork();
	if (pid < 0) return -1;
	if (pid == 0) _exit(fn());
	int st = 0;
	if (waitpid(pid, &st, 0) != pid) return -1;
	*out_st = st;
	return 0;
}

static int probe_queue_loopback(void)
{
	mach_port_t t = task_self(), p = 0;
	if (port_alloc(t, &p) || port_ins(t, p)) return 1;
	struct { mach_hdr_t h; mach_u32 v, pad[8]; } m;
	memset(&m, 0, sizeof m);
	m.h.bits = MACH_DISP_COPY_SEND; m.h.size = sizeof(mach_hdr_t) + 4; m.h.remote = p; m.h.id = 77; m.v = 0x5e1f7e57u;
	if (mach_msg2_trap(&m, MACH_OPT_SEND | MACH_CLASS_QUEUE, m.h.size, 0, 0, 0)) return 2;
	memset(&m, 0, sizeof m);
	if (mach_msg2_trap(&m, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT | MACH_CLASS_QUEUE, 0, sizeof m, p, 1000)) return 3;
	return (m.h.id == 77 && m.v == 0x5e1f7e57u) ? 0 : 4;
}

static int probe_queue_timeout(void)
{
	mach_port_t t = task_self(), p = 0;
	if (port_alloc(t, &p)) return 1;
	struct { mach_hdr_t h; mach_u32 pad[8]; } m;
	memset(&m, 0, sizeof m);
	int kr = mach_msg2_trap(&m, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT | MACH_CLASS_QUEUE, 0, sizeof m, p, 1);
	return kr == 0x10004003 ? 0 : 2;
}

static int probe_queue_complex_port(void)
{
	mach_port_t t = task_self(), p = 0, q = 0;
	if (port_alloc(t, &p) || port_ins(t, p) || port_alloc(t, &q) || port_ins(t, q)) return 1;
	struct { mach_hdr_t h; mach_u32 ndesc, name, pad1, disp, pad[16]; } cm;
	memset(&cm, 0, sizeof cm);
	cm.h.bits = MACH_BITS_COMPLEX | MACH_DISP_COPY_SEND;
	cm.h.size = sizeof(mach_hdr_t) + 16; cm.h.remote = p; cm.h.id = 88;
	cm.ndesc = 1; cm.name = q; cm.disp = (mach_u32)MACH_DISP_COPY_SEND << 16;
	if (mach_msg2_trap(&cm, MACH_OPT_SEND | MACH_CLASS_QUEUE, cm.h.size, 0, 0, 0)) return 2;
	memset(&cm, 0, sizeof cm);
	if (mach_msg2_trap(&cm, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT | MACH_CLASS_QUEUE, 0, sizeof cm, p, 1000)) return 3;
	if (!(cm.h.bits & MACH_BITS_COMPLEX) || cm.ndesc != 1 || !cm.name) return 4;
	struct { mach_hdr_t h; mach_u32 v, pad[8]; } m;
	memset(&m, 0, sizeof m);
	m.h.bits = MACH_DISP_COPY_SEND; m.h.size = sizeof(mach_hdr_t) + 4; m.h.remote = cm.name; m.h.id = 89; m.v = 0x4d334f4bu;
	if (mach_msg2_trap(&m, MACH_OPT_SEND | MACH_CLASS_QUEUE, m.h.size, 0, 0, 0)) return 5;
	memset(&m, 0, sizeof m);
	if (mach_msg2_trap(&m, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT | MACH_CLASS_QUEUE, 0, sizeof m, q, 1000)) return 6;
	return (m.h.id == 89 && m.v == 0x4d334f4bu) ? 0 : 7;
}

static int mig_query(mach_port_t dest, int id, mach_u32 arg, mach_u32 *out_bits, mach_u32 *out_w1, mach_u32 *out_w2, mach_u32 *out_w3)
{
	mach_port_t rp = reply_port();
	struct { mach_hdr_t h; mach_u32 b[24]; } m;
	memset(&m, 0, sizeof m);
	m.h.bits = MACH_DISP_COPY_SEND | (MACH_DISP_MAKE_ONCE << 8);
	m.h.size = sizeof(mach_hdr_t) + 12; m.h.remote = dest; m.h.local = rp; m.h.id = id;
	m.b[1] = 1; m.b[2] = arg;
	int kr = mach_msg2_trap(&m, MACH_OPT_SEND | MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT | MACH_CLASS_KOBJECT, m.h.size, sizeof m, rp, 2000);
	if (kr) return kr;
	*out_bits = m.h.bits; *out_w1 = m.b[1]; *out_w2 = m.b[2]; *out_w3 = m.b[3];
	return 0;
}

static int probe_kobject_mig3230(void)
{
	mach_port_t t = task_self(), p = 0;
	if (port_alloc(t, &p)) return 1;
	mach_u32 bits = 0, w1 = 0, w2 = 1, w3 = 0;
	if (mig_query(t, MIG_KOBJECT, t, &bits, &w1, &w2, &w3) || w2 || w3 == KOBJECT_NONE) return 2;
	if (mig_query(t, MIG_KOBJECT, p, &bits, &w1, &w2, &w3) || w2 || w3 != KOBJECT_NONE) return 3;
	return 0;
}

static int probe_kobject_mig3409(void)
{
	mach_port_t t = task_self();
	mach_u32 bits = 0, w1 = 0, w2 = 0, w3 = 0;
	if (mig_query(t, MIG_TASK_GET_SPECIAL, 4, &bits, &w1, &w2, &w3)) return 1;
	return ((bits & MACH_BITS_COMPLEX) && w1 != 0) ? 0 : 2;
}

static int probe_bad_class_sigkill(void)
{
	mach_port_t t = task_self(), p = 0;
	if (port_alloc(t, &p) || port_ins(t, p)) return 1;
	struct { mach_hdr_t h; mach_u32 v, pad[8]; } m;
	memset(&m, 0, sizeof m);
	m.h.bits = MACH_DISP_COPY_SEND; m.h.size = sizeof(mach_hdr_t) + 4; m.h.remote = p; m.h.id = 77;
	(void)mach_msg2_trap(&m, MACH_OPT_SEND, m.h.size, 0, 0, 0);
	return 9;
}

int main(void)
{
	char os[64] = "unknown";
	size_t n = sizeof os - 1;
	if (sysctlbyname("kern.osversion", os, &n, NULL, 0) == 0 && n < sizeof os) os[n] = 0;
	printf("kern.osversion=%s\n", os);

	const struct { const char *name; int (*fn)(void); int expect_sigkill; } checks[] = {
		{ "queue_loopback", probe_queue_loopback, 0 },
		{ "queue_timeout", probe_queue_timeout, 0 },
		{ "queue_complex_port", probe_queue_complex_port, 0 },
		{ "kobject_mig3230", probe_kobject_mig3230, 0 },
		{ "kobject_mig3409", probe_kobject_mig3409, 0 },
		{ "bad_class_sigkill", probe_bad_class_sigkill, 1 },
	};
	for (size_t i = 0; i < sizeof checks / sizeof checks[0]; i++) {
		int st = 0;
		if (run_forked(checks[i].fn, &st) != 0) { fprintf(stderr, "FAIL %s: fork/wait\n", checks[i].name); return 1; }
		int ok = checks[i].expect_sigkill
			? (WIFSIGNALED(st) && WTERMSIG(st) == SIGKILL)
			: (WIFEXITED(st) && WEXITSTATUS(st) == 0);
		if (!ok) {
			fprintf(stderr, "FAIL %s (os=%s): wait status=0x%x\n", checks[i].name, os, st);
			return 2;
		}
		printf("  ok: %s\n", checks[i].name);
	}
	printf("mach_m3_probe OK\n");
	return 0;
}
