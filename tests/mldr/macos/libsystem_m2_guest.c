/* SPDX-License-Identifier: GPL-3.0-only */
/* Private-libSystem guest exercising bootstrap_register, bootstrap_check_in, bootstrap_look_up, and Mach startup globals.
 * Usage: libsystem_m2_guest [seed|dyld] */
#include "mach_guest.h"

extern u32 mach_task_self_, bootstrap_port;
extern int bootstrap_register(u32 bp, const char *name, u32 sp);
extern int bootstrap_check_in(u32 bp, const char *name, u32 *sp);

static int streq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

int main(int argc, char **argv)
{
	int dyld_mode = argc > 1 && streq(argv[1], "dyld");
	u32 task = mach_task_self(), bs = 0;

	if (dyld_mode) {
		outn("init_task_eq", mach_task_self_ != 0 && mach_task_self_ == task);
		outn("init_bs_nz", bootstrap_port != 0);
		bs = bootstrap_port;
	} else {
		task_get_special_port(task, 4, &bs);
		outn("bootstrap_nz", bs != 0);
	}

	u32 svc = 0, looked = 0, none = 0;
	mach_port_allocate(task, RIGHT_RECEIVE, &svc);
	mach_port_insert_right(task, svc, svc, MAKE_SEND);
	const char *rname = dyld_mode ? "darling.m2.dyldsvc" : "darling.m2.svc";
	outn("reg_kr", bootstrap_register(bs, rname, svc));
	outn("reg_dup_kr", bootstrap_register(bs, rname, svc));
	outn("lookup_reg_kr", bootstrap_look_up(bs, rname, &looked));
	outn("lookup_reg_nz", looked != 0);

	struct { hdr_t h; u32 v, pad[16]; } pm = { { COPY_SEND, 28, looked, 0, 0, 0x41 }, 0x4d325049 };
	outn("ping_send_kr", mach_msg(&pm, SEND, 28, 0, 0, 0, 0));
	pm.v = 0; pm.h.id = 0;
	outn("ping_rcv_kr", mach_msg(&pm, RCV | RCV_TIMEOUT, 0, sizeof pm, svc, 2000, 0));
	outn("ping_payload", pm.v);

	outn("denied_kr", bootstrap_look_up(bs, "com.apple.system.opendirectoryd.api", &none));
	outn("denied_untouched", none == 0);

	if (dyld_mode) { /* the allowlisted host name, proxied from the real launchd */
		u32 host = 0;
		outn("allowed_kr", bootstrap_look_up(bs, "com.apple.system.notification_center", &host));
		outn("allowed_nz", host != 0 && host != bs && host != looked); // not a port of the server or of ours
	}

	if (!dyld_mode) {
		u32 ci = 0, ci2 = 0;
		outn("checkin_kr", bootstrap_check_in(bs, "darling.m2.seed", &ci));
		outn("checkin_nz", ci != 0);
		mach_port_insert_right(task, ci, ci, 20 /* MAKE_SEND */);
		struct { hdr_t h; u32 v, pad[16]; } cm = { { COPY_SEND, 28, ci, 0, 0, 0x42 }, 0x53454544 };
		outn("ci_send_kr", mach_msg(&cm, SEND, 28, 0, 0, 0, 0));
		cm.v = 0; cm.h.id = 0;
		outn("ci_rcv_kr", mach_msg(&cm, RCV | RCV_TIMEOUT, 0, sizeof cm, ci, 2000, 0));
		outn("ci_payload", cm.v);
		outn("checkin_dup_kr", bootstrap_check_in(bs, "darling.m2.seed", &ci2));
		outn("checkin_dup_untouched", ci2 == 0);
		outn("checkin_unk_kr", bootstrap_check_in(bs, "darling.m2.unknown", &ci2));

		static char big[5001];
		for (int i = 0; i < 5000; i++) big[i] = 'a';
		outn("long_reg_kr", bootstrap_register(bs, big, svc));
		outn("empty_reg_kr", bootstrap_register(bs, "", svc));
		outn("null_out_kr", bootstrap_look_up(bs, "darling.m2.svc", 0));
		outn("zero_reg_kr", bootstrap_register(bs, "darling.m2.zero", 0));
	}
	_exit(0);
	return 0;
}
