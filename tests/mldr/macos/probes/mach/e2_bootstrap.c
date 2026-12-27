/* SPDX-License-Identifier: GPL-3.0-only */
/* guest, no libSystem: hand-built launchd lookup (XPC-format dict, layout observed from a public
 * API client), send to the result, swap the bootstrap port. Usage: e2_bootstrap [service [fork|MASK [send]]]. */
#include "mach_raw.h"

enum { BOOTSTRAP_WHICH = 4, LOOKUP_ID = 0x400000cf, X_DICT = 0xf000, X_U64 = 0x4000, X_I64 = 0x3000, X_STR = 0x9000, X_UUID = 0xa000, X_SEND = 0xd000 };

/* task_set_special_port (MIG 3410): complex request carrying the new port as a descriptor */
static long set_bootstrap(u32 port)
{
	u32 m[16] = { 0 }; hdr_t *h = (hdr_t *)m; u32 rp = (u32)T(N_REPLY_PORT);
	m[6] = 1; m[7] = port; m[9] = COPY_SEND << 16; m[11] = 1; m[12] = BOOTSTRAP_WHICH;
	h->bits = COMPLEX | BITS(COPY_SEND, MAKE_ONCE); h->remote = task_self(); h->local = rp; h->id = 3410; h->size = 52;
	long kr = mmsg(m, O_SEND | O_RCV | O_RCV_TIMEOUT | MSG2_KOBJ, 52, rp, sizeof m, 2000, 1);
	T(N_PORT_MOD_REFS, task_self(), rp, RECEIVE, -1);
	return kr ? kr : (long)m[8]; /* reply: header, NDR(2 words), retcode */
}

static u32 *key(u32 *p, const char *k)
{
	char *d = (char *)p; u32 n = 0;
	while (k[n]) { d[n] = k[n]; n++; }
	d[n++] = 0;
	while (n & 3) d[n++] = 0;
	return p + n / 4;
}

/* looks up `name` through bootstrap port `bs`; *port gets the service send right. Returns the
 * mach_msg result, or -1 for a malformed reply; *err is the launchd-style error (0 = ok). */
static long lookup(u32 bs, const char *name, u32 *port, long *err, u32 skip)
{
	static u32 m[128]; hdr_t *h = (hdr_t *)m; u32 *p = m + 6, *lenp, rp = (u32)T(N_REPLY_PORT), n = 0;
	while (name[n]) n++;
	if (n > 120) return -2; /* the request must fit m[] */
	for (u32 i = 0; i < 128; i++) m[i] = 0;
	*p++ = 1; *p++ = bs; *p++ = 0; *p++ = COPY_SEND << 16; /* one port descriptor: our bootstrap port */
	u32 cnt = 7;
	for (u32 i = 0; i < 7; i++) cnt -= (skip >> i) & 1;
	*p++ = 0x40585043; *p++ = 5; *p++ = X_DICT; lenp = p++; *p++ = cnt;
	if (!(skip & 1)) { p = key(p, "handle"); *p++ = X_U64; p += 2; }
	if (!(skip & 2)) { p = key(p, "instance"); *p++ = X_UUID; p += 4; }
	if (!(skip & 4)) { p = key(p, "flags"); *p++ = X_U64; p += 2; }
	if (!(skip & 8)) {
		p = key(p, "name"); *p++ = (skip & 0x80) ? X_U64 : X_STR; /* 0x80: wrong value tag, must be refused */
		*p++ = n + 1; { char *d = (char *)p; for (u32 i = 0; i < n; i++) d[i] = name[i]; p += (n + 4) / 4; }
	}
	if (!(skip & 16)) { p = key(p, "type"); *p++ = X_U64; *(u64 *)p = 7; p += 2; }
	if (!(skip & 32)) { p = key(p, "targetpid"); *p++ = X_I64; p += 2; }
	if (!(skip & 64)) { p = key(p, "domain-port"); *p++ = X_SEND; }
	*lenp = (u32)((char *)p - (char *)(lenp + 1));
	h->bits = COMPLEX | BITS(COPY_SEND, MAKE_ONCE); h->remote = bs; h->local = rp; h->id = LOOKUP_ID; h->size = (u32)((char *)p - (char *)m);
	long kr = mmsg(m, O_SEND | O_RCV | O_RCV_TIMEOUT, h->size, rp, sizeof m, 3000, 1);
	T(N_PORT_MOD_REFS, task_self(), rp, RECEIVE, -1);
	*port = 0; *err = 0;
	if (kr) return kr;
	/* reply: [complex: count, port descriptor] then the dictionary; find our keys by scanning words */
	u32 *w = m + 6, *e = (u32 *)((char *)m + h->size);
	if (h->bits & COMPLEX) { *port = m[7]; w = m + 10; }
	for (; w + 1 < e; w++) {
		if (w[0] == 0x6f727265 && w[1] == 0x72) { *err = (long)*(u64 *)(w + 3); break; } /* "error" */
	}
	return 0;
}

/* raw fork (BSD 2, child sees x1 == 1): a new task; does it keep our bootstrap port? */
static void fork_probe(u32 bs, const char *svc)
{
	register long x0 __asm__("x0"), x1 __asm__("x1"), x16 __asm__("x16") = 2;
	__asm__ volatile("svc #0x80" : "=r"(x0), "=r"(x1) : "r"(x16) : "memory", "cc");
	if (x1) { /* child */
		u32 cb = get_bootstrap(), port = 0; long err = 0;
		outn("fork_child_bootstrap_nonzero", cb != 0);
		outn("fork_child_lookup_kr", lookup(cb, svc, &port, &err, 0)); outn("fork_child_service_port_nonzero", port != 0);
		sys(1, 0, 0, 0);
	}
	int st = -1;
	sys(7, x0, (long)&st, 0); /* wait4(pid, &st, 0) */
	outn("fork_child_exit_status", st);
}

int main(int argc, char **argv)
{
	const char *svc = argc > 1 ? argv[1] : "com.apple.system.notification_center";
	u32 bs = get_bootstrap(), svcport = 0, np = 0, skip = 0; long err = 0;
	if (argc > 2 && argv[2][0] >= '0' && argv[2][0] <= '9') { /* key ablation: bit i drops key i; 0x80 corrupts the name tag */
		for (const char *c = argv[2]; *c; c++) skip = skip * 10 + (u32)(*c - '0');
		outn("ablate_lookup_kr", lookup(bs, svc, &svcport, &err, skip)); outn("ablate_lookup_error", err);
		outn("ablate_service_port_nonzero", svcport != 0);
		sys(1, 0, 0, 0);
	}
	outn("bootstrap_port_nonzero", bs != 0);
	outn("lookup_kr", lookup(bs, svc, &svcport, &err, skip)); outn("lookup_error", err); outn("service_port_nonzero", svcport != 0);
	if (svcport && argc > 3 && argv[3][0] == 's') { /* opt-in: a junk header-only message (id 0x7fff0001) to the service */
		hdr_t t = { BITS(COPY_SEND, 0), 24, svcport, 0, 0, 0x7fff0001 };
		outn("send_to_service_kr", mmsg(&t, O_SEND | O_SEND_TIMEOUT, 24, 0, 0, 1000, 0));
	}
	u32 none = 0; long e2 = 0;
	outn("lookup_missing_kr", lookup(bs, "com.example.no-such-service", &none, &e2, 0)); outn("lookup_missing_error", e2);
	/* replace our bootstrap port with a fresh port we hold the receive right for, read it back, restore */
	T(N_PORT_ALLOCATE, task_self(), RECEIVE, &np); T(N_PORT_INSERT_RIGHT, task_self(), np, np, MAKE_SEND);
	outn("set_bootstrap_kr", set_bootstrap(np));
	u32 now = get_bootstrap();
	outn("bootstrap_is_new_port", now == np);
	outn("restore_kr", set_bootstrap(bs));
	outn("bootstrap_restored", get_bootstrap() == bs);
	if (argc > 2 && argv[2][0] == 'f') fork_probe(bs, svc);
	sys(1, 0, 0, 0);
	return 0;
}
