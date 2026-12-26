/* SPDX-License-Identifier: GPL-3.0-only */
/* Raw guest (no libSystem calls) of machsrv_m1_run.sh: registers, looks up and checks in names through machsrv's bootstrap port;
 * "ghost NAME" does one lookup. Prints key=0x%016x lines. Nothing is sent to a port other than ours, so no launchd service is messaged. */
#include "probes/mach/mach_raw.h"

enum { ID_REGISTER = 0x400000cc, ID_CHECK_IN = 0x400000ce, ID_LOOKUP = 0x400000cf, T_DICT = 0xf000, T_U64 = 0x4000, T_STR = 0x9000, T_SEND = 0xd000 };

static u32 *key(u32 *p, const char *k)
{
	char *d = (char *)p; u32 n = 0;
	while (k[n]) { d[n] = k[n]; n++; }
	d[n++] = 0;
	while (n & 3) d[n++] = 0;
	return p + n / 4;
}
static u32 *u64kv(u32 *p, const char *k, u64 v) { p = key(p, k); *p++ = T_U64; *(u64 *)p = v; return p + 2; }

struct rq { u32 id, port, disp; const char *name; u64 type; int has_port, drop_desc; };
struct rp { u32 kr, port, disp; long err; };

/* sends one request and reads the reply; the reply's `error` value is -1 when it carries none */
static struct rp ask(u32 bs, const struct rq *q)
{
	static u32 m[128]; hdr_t *h = (hdr_t *)m; u32 *p = m + 6, *lenp, rp = (u32)T(N_REPLY_PORT), n = 0, nd = 1 + (q->has_port ? 1 : 0) - (q->drop_desc ? 1 : 0), cnt = 3;
	struct rp r; r.kr = 0; r.port = 0; r.disp = 0; r.err = -1;
	while (q->name[n]) n++;
	for (u32 i = 0; i < 128; i++) m[i] = 0;
	*p++ = nd;
	if (q->has_port) { *p++ = q->port; *p++ = 0; *p++ = q->disp << 16; }
	if (!q->drop_desc) { *p++ = bs; *p++ = 0; *p++ = COPY_SEND << 16; }
	cnt += (q->type != 0) + q->has_port + 1;
	*p++ = 0x40585043; *p++ = 5; *p++ = T_DICT; lenp = p++; *p++ = cnt;
	p = u64kv(p, "handle", 0); p = u64kv(p, "flags", 0);
	p = key(p, "name"); *p++ = T_STR; *p++ = n + 1; { char *d = (char *)p; for (u32 i = 0; i < n; i++) d[i] = q->name[i]; p += (n + 4) / 4; }
	if (q->type) p = u64kv(p, "type", q->type);
	if (q->has_port) { p = key(p, "port"); *p++ = T_SEND; }
	p = key(p, "domain-port"); *p++ = T_SEND;
	*lenp = (u32)((char *)p - (char *)(lenp + 1));
	h->bits = COMPLEX | BITS(COPY_SEND, MAKE_ONCE); h->remote = bs; h->local = rp; h->id = (i32)q->id; h->size = (u32)((char *)p - (char *)m);
	r.kr = (u32)mmsg(m, O_SEND | O_RCV | O_RCV_TIMEOUT, h->size, rp, sizeof m, 3000, nd);
	T(N_PORT_MOD_REFS, task_self(), rp, RECEIVE, -1);
	if (r.kr) return r;
	u32 *w = m + 6, *e = (u32 *)((char *)m + h->size);
	if (h->bits & COMPLEX) { r.port = m[7]; r.disp = (m[9] >> 16) & 0xff; w = m + 10; }
	for (; w + 1 < e; w++)
		if (w[0] == 0x6f727265 && w[1] == 0x72) { r.err = (long)*(u64 *)(w + 3); break; } /* "error" */
	return r;
}

static struct rp lookup(u32 bs, const char *name) { struct rq q; q.id = ID_LOOKUP; q.name = name; q.type = 7; q.has_port = q.drop_desc = 0; q.port = q.disp = 0; return ask(bs, &q); }
static struct rp check_in(u32 bs, const char *name) { struct rq q; q.id = ID_CHECK_IN; q.name = name; q.type = 7; q.has_port = q.drop_desc = 0; q.port = q.disp = 0; return ask(bs, &q); }
static struct rp reg(u32 bs, const char *name, u32 port, u32 disp, u64 type, int has_port, int drop_desc)
{
	struct rq q; q.id = ID_REGISTER; q.name = name; q.port = port; q.disp = disp; q.type = type; q.has_port = has_port; q.drop_desc = drop_desc;
	return ask(bs, &q);
}

static u32 newport(void)
{
	u32 p = 0;
	T(N_PORT_ALLOCATE, task_self(), RECEIVE, &p); T(N_PORT_INSERT_RIGHT, task_self(), p, p, MAKE_SEND);
	return p;
}
/* a header-only message to `to`, then the id of what arrives on `rcv` (0 when nothing does) */
static long ping(u32 to, i32 id) { hdr_t t; t.bits = BITS(COPY_SEND, 0); t.size = 24; t.remote = to; t.local = 0; t.voucher = 0; t.id = id; return mmsg(&t, O_SEND | O_SEND_TIMEOUT, 24, 0, 0, 1000, 0); }
static long take(u32 rcv)
{
	static u32 b[64]; hdr_t *h = (hdr_t *)b;
	long kr = mmsg(b, O_RCV | O_RCV_TIMEOUT, 0, rcv, sizeof b, 2000, 0);
	return kr ? -1 : h->id;
}
static u32 port_type(u32 name)
{
	mig_t r; i32 arg = (i32)name;
	return mig(task_self(), 3201, &arg, 4, &r, MSG2_KOBJ) || mig_rc(&r) ? ~0u : r.body[3];
}

int main(int argc, char **argv)
{
	u32 bs = get_bootstrap();
	if (argc > 2 && argv[1][0] == 'g') {
		struct rp r = lookup(bs, argv[2]);
		outn("ghost_kr", r.kr); outn("ghost_error", r.err); outn("ghost_port_nonzero", r.port != 0);
		sys(1, 0, 0, 0);
	}
	char name[64] = "darling.test.m1.";
	{ long pid = sys(20, 0, 0, 0); char d[12]; int n = 0, l = 16; while (pid) { d[n++] = (char)('0' + pid % 10); pid /= 10; } while (n) name[l++] = d[--n]; name[l] = 0; }
	out("reg_name="); out(name); out("\n");
	u32 G = newport();
	struct rp r = reg(bs, name, G, COPY_SEND, 7, 1, 0);
	outn("register_kr", r.kr); outn("register_error", r.err); outn("register_complex", r.port != 0);
	r = lookup(bs, name);
	outn("lookup_kr", r.kr); outn("lookup_is_registered_port", r.port == G);
	r = reg(bs, name, G, COPY_SEND, 7, 1, 0); outn("duplicate_error", r.err);
	{ /* a forked child looks the name up (the bootstrap port is inherited) and sends to what it gets */
		register long x0 __asm__("x0"), x1 __asm__("x1"), x16 __asm__("x16") = 2;
		__asm__ volatile("svc #0x80" : "=r"(x0), "=r"(x1) : "r"(x16) : "memory", "cc");
		if (x1) { struct rp c = lookup(get_bootstrap(), name); outn("child_lookup_kr", c.kr); outn("child_ping_kr", c.port ? ping(c.port, 0x7fff0011) : -1); sys(1, 0, 0, 0); }
		int st = -1; sys(7, x0, (long)&st, 0);
		outn("child_exit_status", st); outn("child_message_id", take(G));
	}
	/* hostile register requests: each is refused and the next request is still answered */
	r = reg(bs, "darling.test.m1.evil1", G, COPY_SEND, 7, 0, 0); outn("no_port_key_error", r.err);
	r = reg(bs, "darling.test.m1.evil2", G, COPY_SEND, 8, 1, 0); outn("wrong_type_error", r.err);
	r = reg(bs, "darling.test.m1.evil3", G, COPY_SEND, 7, 1, 1); outn("one_descriptor_error", r.err);
	{ u32 H = newport(); r = reg(bs, "darling.test.m1.evil4", H, MOVE_RECV, 7, 1, 0); outn("receive_right_descriptor_error", r.err); }
	r = lookup(bs, "darling.test.m1.evil1"); outn("refused_names_not_stored_error", r.err);
	r = reg(bs, "darling.test.m1.after", G, COPY_SEND, 7, 1, 0); outn("register_after_hostile_error", r.err);
	/* check_in of the name the helper declared */
	r = check_in(bs, "darling.test.m1.seed");
	u32 R = r.port;
	outn("check_in_kr", r.kr); outn("check_in_port_nonzero", R != 0); outn("check_in_disposition", r.disp);
	outn("check_in_port_is_receive", R && (port_type(R) & 0x20000) != 0);
	r = check_in(bs, "darling.test.m1.seed"); outn("check_in_twice_error", r.err);
	r = check_in(bs, name); outn("check_in_of_registered_error", r.err);
	r = lookup(bs, "darling.test.m1.seed"); outn("lookup_seed_is_checked_in_port", R && r.port == R);
	outn("self_ping_kr", ping(R, 0x7fff0012)); outn("self_message_id", take(R));
	/* an allowlisted real service name registered by the guest must resolve to the guest's port, never to the real launchd's */
	r = reg(bs, "com.apple.system.notification_center", G, COPY_SEND, 7, 1, 0); outn("shadow_register_error", r.err);
	r = lookup(bs, "com.apple.system.notification_center"); outn("shadow_lookup_is_registered_port", r.port == G);
	r = lookup(bs, "darling.test.m1.nobody"); outn("unknown_error", r.err);
	sys(1, 0, 0, 0);
	return 0;
}
