/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest on the private libSystem: a thread plays a bootstrap server that answers with replies the client does not expect. Every
 * right in such a reply must be released, so the user references of the carried port end where they began. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#include "probes/mach/mach_raw.h"
#pragma clang diagnostic pop

extern int mach_msg(void *msg, int option, u32 send_size, u32 rcv_size, u32 rcv_name, u32 timeout, u32 notify);
extern int mach_port_allocate(u32 task, u32 right, u32 *name);
extern int mach_port_deallocate(u32 task, u32 name);
extern int mach_port_insert_right(u32 task, u32 name, u32 poly, u32 how);
extern int bootstrap_look_up(u32 bp, const char *name, u32 *port);
extern int bootstrap_register(u32 bp, const char *name, u32 port);
extern int bootstrap_check_in(u32 bp, const char *name, u32 *port);
extern int pthread_create(void **t, const void *attr, void *(*fn)(void *), void *arg);
extern int pthread_join(void *t, void **ret);
extern void _exit(int status);

enum { REPLY_ID = 0x20000000 };
enum { WRONG_ID, WRONG_ID_PLAIN, TWO_RIGHTS, SHORT, SEND_ONCE_RIGHT, RECEIVE_RIGHT, OOL_PORTS, FOR_REGISTER,
	TOO_LARGE, CHECKIN_SEND_RIGHT, CHECKIN_GOOD,
	NULL_NAME, DEAD_NAME, GOOD_AND_HEADER, LATE, CASES };
typedef struct { hdr_t h; u32 b[64]; } msg_t;

static u32 self, q, p, once, moved, service, current;
static u32 ool_names[1];
static struct { hdr_t h; u32 b[2000]; } big;

static void port_desc(u32 *d, u32 name, u32 disp) { d[0] = name; d[1] = 0; d[2] = disp << 16; }

static void *server(void *arg)
{
	for (;;) {
		msg_t req, r = { { 0 }, { 0 } };
		if (mach_msg(&req, O_RCV, 0, sizeof req, q, 0, 0)) return arg;
		if (current == CASES) return arg;
		/* the request's rights are ours now: give them back, so that only the reply moves the counts */
		for (u32 i = 0; i < req.b[0]; i++) mach_port_deallocate(self, req.b[1 + 3 * i]);
		u32 size = sizeof(hdr_t), local = 0, complex = COMPLEX;
		r.h.id = REPLY_ID;
		r.b[0] = 1;
		switch (current) {
		case WRONG_ID: r.h.id = REPLY_ID + 1; port_desc(r.b + 1, p, COPY_SEND); size += 16; break;
		case WRONG_ID_PLAIN: r.h.id = REPLY_ID + 1; complex = 0; local = p; break;
		case TWO_RIGHTS: r.b[0] = 2; port_desc(r.b + 1, p, COPY_SEND); port_desc(r.b + 4, p, COPY_SEND); size += 28; break;
		case SHORT: r.b[0] = 0; local = p; size += 4; break;
		case SEND_ONCE_RIGHT: port_desc(r.b + 1, once, MAKE_ONCE); size += 16; break;
		case RECEIVE_RIGHT: port_desc(r.b + 1, moved, MOVE_RECV); size += 16; break;
		case OOL_PORTS: /* one descriptor of 16 bytes: address, then disposition and type, then count */
			*(u64 *)(r.b + 1) = (u64)ool_names; r.b[3] = (u32)COPY_SEND << 16 | 2u << 24; r.b[4] = 1; size += 20; break;
		case FOR_REGISTER: port_desc(r.b + 1, p, COPY_SEND); size += 16; break;
		case TOO_LARGE:
			big.h = r.h; big.b[0] = 1; port_desc(big.b + 1, p, COPY_SEND);
			big.h.bits = COMPLEX | 18 /* MOVE_ONCE */; big.h.size = sizeof big; big.h.remote = req.h.remote;
			mach_msg(&big, O_SEND, sizeof big, 0, 0, 0, 0);
			continue;
		case CHECKIN_SEND_RIGHT: port_desc(r.b + 1, p, COPY_SEND); size += 16; break;
		case CHECKIN_GOOD: port_desc(r.b + 1, service, MOVE_RECV); size += 16; break;
		case NULL_NAME: port_desc(r.b + 1, 0, COPY_SEND); size += 16; break;
		case DEAD_NAME: port_desc(r.b + 1, ~0u, COPY_SEND); size += 16; break;
		case LATE: { /* later than the 3 s this wait once was: a receive on a port nobody sends to */
			msg_t idle;
			mach_msg(&idle, O_RCV | O_RCV_TIMEOUT, 0, sizeof idle, once, 3500, 0);
			port_desc(r.b + 1, p, COPY_SEND); size += 16; break;
		}
		case GOOD_AND_HEADER: port_desc(r.b + 1, p, COPY_SEND); local = p; size += 16; break;
		}
		r.h.bits = complex | 18 /* MOVE_ONCE */ | (local ? (u32)COPY_SEND << 8 : 0);
		r.h.size = size; r.h.remote = req.h.remote; r.h.local = local;
		mach_msg(&r, O_SEND, size, 0, 0, 0, 0);
	}
}

static long refs(u32 name, u32 right)
{
	mig_t m;
	u32 a[2] = { name, right };
	if (mig(self, 3207 /* mach_port_get_refs */, a, sizeof a, &m, MSG2_KOBJ) || m.body[2]) return 0;
	return m.body[3];
}
static u32 new_port(int send)
{
	u32 n = 0;
	if (mach_port_allocate(self, RECEIVE, &n)) _exit(8);
	if (send && mach_port_insert_right(self, n, n, MAKE_SEND)) _exit(8);
	return n;
}

int main(void)
{
	self = task_self();
	q = new_port(1); p = new_port(1); once = new_port(0); moved = new_port(1); service = new_port(1);
	ool_names[0] = p;
	void *th = 0;
	if (pthread_create(&th, 0, server, 0)) _exit(9);
	static const char *const kr_key[CASES] = { "wrong_id_kr", "plain_kr", "two_kr", "short_kr", "once_kr", "receive_kr", "ool_kr",
		"register_kr", "large_kr", "checkin_send_kr", "checkin_kr",
		"null_name_kr", "dead_name_kr", "good_kr", "late_kr" };
	static const char *const ref_key[CASES] = { "wrong_id_refs", "plain_refs", "two_refs", "short_refs", "once_refs", "receive_refs",
		"ool_refs", "register_refs", "large_refs", "checkin_send_refs", "checkin_refs",
		"null_name_refs", "dead_name_refs", "good_refs", "late_refs" };
	for (current = 0; current < CASES; current++) {
		u32 got = 0;
		int kr = current == FOR_REGISTER ? bootstrap_register(q, "x.y", p)
			: current == CHECKIN_SEND_RIGHT || current == CHECKIN_GOOD ? bootstrap_check_in(q, "x.y", &got)
			: bootstrap_look_up(q, "x.y", &got);
		outn(kr_key[current], kr);
		if (current == CHECKIN_GOOD) {
			outn("checkin_receive_right", got == service && refs(got, RECEIVE) == 1);
		} else if (current == GOOD_AND_HEADER || current == LATE) {
			outn(current == LATE ? "late_name" : "good_name", got == p);
			mach_port_deallocate(self, p); /* the looked-up right */
		} else
			outn("handed_out", got != 0);
		outn(ref_key[current], refs(p, 0 /* send */));
		if (current == SEND_ONCE_RIGHT) { /* an unused send-once right that is destroyed notifies its port */
			msg_t n = { { 0 }, { 0 } };
			outn("once_released", mach_msg(&n, O_RCV | O_RCV_TIMEOUT, 0, sizeof n, once, 500, 0) == 0 && n.h.id == 71);
		}
		if (current == RECEIVE_RIGHT) outn("receive_released", refs(moved, DEAD) != 0);
	}
	hdr_t stop = { COPY_SEND, 24, q, 0, 0, 0 };
	mach_msg(&stop, O_SEND, 24, 0, 0, 0, 0);
	pthread_join(th, 0);
	_exit(0);
	return 0;
}
