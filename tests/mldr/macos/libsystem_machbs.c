/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest on the private libSystem: the generic mach_msg to queue ports and kernel objects, the special-port calls, the self-test.
 * argv[1] = "selftest" runs only the self-test (a broken build must exit 70 there). */
#include "mach_guest.h"

typedef struct { hdr_t h; u32 body[60]; } mig_t;

/* One MIG call by generic mach_msg: header, NDR, n argument bytes. Returns the mach_msg result; the reply lands in *rep. */
static long mig(u32 port, i32 id, const void *args, u32 n, mig_t *rep)
{
	mig_t rq = { { 0 } };
	u32 rp = mach_reply_port();
	rq.body[1] = 1; /* NDR: little endian */
	for (u32 i = 0; i < n; i++) ((char *)&rq.body[2])[i] = ((const char *)args)[i];
	rq.h.bits = BITS(COPY_SEND, MAKE_ONCE); rq.h.remote = port; rq.h.local = rp; rq.h.id = id; rq.h.size = sizeof(hdr_t) + 8 + n;
	long kr = mach_msg(&rq, SEND | RCV | RCV_TIMEOUT, rq.h.size, sizeof rq, rp, 2000, 0);
	if (kr == 0) { u32 *s = (u32 *)&rq, *d = (u32 *)rep; for (u32 i = 0; i < sizeof *rep / 4; i++) d[i] = s[i]; }
	mach_port_mod_refs(mach_task_self(), rp, RIGHT_RECEIVE, -1);
	return kr;
}
static i32 rc_of(const mig_t *r) { return (r->h.bits & 0x80000000u) ? 0 : (i32)r->body[2]; }

int main(int argc, char **argv)
{
	mach_msg_selftest();
	outn("selftest_returned", 1);
	if (argc > 1 && argv[1][0] == 's') _exit(0);
	u32 task = mach_task_self();
	mig_t r = { { 0 } };
	i32 which = 4;
	outn("special_kr", mig(task, 3409, &which, 4, &r));
	outn("special_reply_id", r.h.id);
	outn("special_reply_complex", (r.h.bits & 0x80000000u) != 0);
	u32 bs = 0, nb = 0, again = 0;
	outn("get_kr", task_get_special_port(task, 4, &bs));
	outn("get_nonzero", bs != 0);
	outn("get_matches_raw", bs == r.body[1]);
	mach_port_allocate(task, RIGHT_RECEIVE, &nb);
	mach_port_insert_right(task, nb, nb, MAKE_SEND);
	outn("set_kr", task_set_special_port(task, 4, nb));
	outn("get_after_set_is_new", (task_get_special_port(task, 4, &again), again == nb));
	outn("restore_kr", task_set_special_port(task, 4, bs));
	again = 0;
	task_get_special_port(task, 4, &again);
	outn("bootstrap_restored", again == bs);
	i32 args2[2] = { 0, 0 };
	outn("bad_args_rc", (mig(task, 3410, &which, 4, &r), rc_of(&r))); /* needs a descriptor: -304 */
	outn("bad_id_rc", (mig(task, 3999, &which, 4, &r), rc_of(&r)));
	/* a kernel object that is neither task, thread nor host: a semaphore (the type is not 1, 2 or 3) */
	u32 sem = 0;
	outn("sem_create_kr", mig(task, 3418, args2, 8, &r));
	if (r.h.bits & 0x80000000u) sem = r.body[1];
	outn("sem_nonzero", sem != 0);
	outn("sem_msg_kr", mig(sem, 3999, &which, 4, &r));
	outn("sem_msg_rc", rc_of(&r));
	/* a send-only message to a kernel object has nowhere to receive the reply: refused, not killed */
	hdr_t g = { BITS(COPY_SEND, 0), 24, task, 0, 0, 3409 };
	outn("kobject_send_only_kr", mach_msg(&g, SEND, 24, 0, 0, 0, 0));
	_exit(0);
	return 0;
}
