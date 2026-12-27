/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest on the private libSystem, started by machsrv (echo_service): looks up the private echo service, sends it a message and
 * reads the echo, then asks for an unknown name and for a name too long to send. */
#include "mach_guest.h"

int main(void)
{
	u32 task = mach_task_self(), bs = 0, svc = 0, none = 0;
	static char big[5001];
	task_get_special_port(task, 4, &bs);
	outn("bootstrap_nonzero", bs != 0);
	outn("lookup_kr", bootstrap_look_up(bs, "darling.test.echo", &svc));
	outn("service_nonzero", svc != 0);
	u32 rp = mach_reply_port();
	struct { hdr_t h; u32 v; u32 pad[16]; } e = { { BITS(COPY_SEND, MAKE_ONCE), 28, svc, rp, 0, 7 }, 0xabcd };
	outn("echo_kr", mach_msg(&e, SEND | RCV | RCV_TIMEOUT, 28, sizeof e, rp, 3000, 0));
	outn("echo_id", e.h.id);
	outn("echo_payload", e.v);
	outn("lookup_unknown_kr", bootstrap_look_up(bs, "no.such.service", &none));
	outn("unknown_port_untouched", none == 0);
	for (int i = 0; i < 5000; i++) big[i] = 'a';
	outn("long_name_kr", bootstrap_look_up(bs, big, &none));
	/* nobody answers on q: the call times out and must still destroy its reply port. This launch runs no initialiser. */
	static struct { hdr_t h; u32 b[2000]; } m;
	u32 q = 0;
	mach_port_allocate(task, RIGHT_RECEIVE, &q);
	mach_port_insert_right(task, q, q, MAKE_SEND);
	outn("silent_kr", bootstrap_look_up(q, "x.y", &none));
	mach_msg(&m, RCV | RCV_TIMEOUT, 0, sizeof m, q, 100, 0);
	hdr_t r = { BITS(18, 0), 24, m.h.remote, 0, 0, 5 };
	outn("reply_port_destroyed", m.h.remote && mach_msg(&r, SEND, 24, 0, 0, 0, 0) != 0);
	_exit(0);
	return 0;
}
