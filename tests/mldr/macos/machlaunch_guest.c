/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest of machlaunch_run.sh. Modes (argv[1]): lookup (allowed and denied name, exit 7), sleep (pid, 4 s, lookup, exit 0),
 * plain and reply (send a message to the proxied port with a plain or a strict reply port). */
#include "mach_guest.h"

extern long getpid(void);
struct ts { long sec, nsec; };
extern int nanosleep(const struct ts *, struct ts *);

int main(int argc, char **argv)
{
	u32 bs = 0, p = 0;
	outn("pid", getpid());
	if (argc > 1 && argv[1][0] == 's') { struct ts t = { 4, 0 }; nanosleep(&t, 0); }
	task_get_special_port(mach_task_self(), 4, &bs);
	outn("lookup_allowed_kr", bootstrap_look_up(bs, "com.apple.system.notification_center", &p));
	outn("allowed_port_nonzero", p != 0);
	if (argc > 1 && argv[1][0] == 's') _exit(0);
	if (argc > 1 && (argv[1][0] == 'p' || argv[1][0] == 'r')) { /* the proxied port belongs to a system service: it enforces what its reply port is */
		u32 reply = 0, opts[6] = { 0x1000, 0, 0, 0, 0, 0 }; /* 0x1000 = MPO_REPLY_PORT, the only kind such a port accepts */
		if (argv[1][0] == 'r') mach_port_construct(mach_task_self(), opts, 0, &reply); else mach_port_allocate(mach_task_self(), RIGHT_RECEIVE, &reply);
		hdr_t m = { BITS(COPY_SEND, MAKE_ONCE), sizeof(hdr_t), p, reply, 0, 0x1234 };
		outn("send_kr", mach_msg(&m, SEND | SEND_TIMEOUT, m.size, 0, 0, 0, 0));
		_exit(0);
	}
	p = 0;
	outn("lookup_denied_kr", bootstrap_look_up(bs, "com.apple.system.logger", &p));
	outn("denied_port_nonzero", p != 0);
	_exit(7);
	return 0;
}
