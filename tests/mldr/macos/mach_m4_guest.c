/* SPDX-License-Identifier: GPL-3.0-only */
/* Private-libSystem guest for Mach M4: sibling server/client rendezvous and isolated negative check.
 * Usage:
 *   mach_m4_guest server <svc> <count>
 *   mach_m4_guest client <svc> <hex_tag>
 *   mach_m4_guest isolated <svc> */
#include "mach_guest.h"

extern u32 bootstrap_port;
extern i32 bootstrap_register(u32 bp, const char *name, u32 sp);
extern int nanosleep(const void *req, void *rem);

enum { MOVE_SEND_ONCE = 18, ERR_UNKNOWN_SVC = 0x44e, PING_ID = 0x4d34, REPLY_ID = 0x4d35, XOR_KEY = 0x55aa55aa };
struct m4_ts { long sec, nsec; };
struct m4_msg { hdr_t h; u32 v, pad[16]; };

static int streq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

static int parse_dec(const char *s, u32 *out)
{
	if (!*s) return -1;
	u64 v = 0;
	for (; *s; s++) {
		if (*s < '0' || *s > '9') return -1;
		v = v * 10u + (u64)(*s - '0');
		if (v > 0xffffffffu) return -1;
	}
	*out = (u32)v;
	return 0;
}

static int parse_hex(const char *s, u32 *out)
{
	if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
	if (!*s) return -1;
	u64 v = 0;
	for (; *s; s++) {
		u32 d;
		if (*s >= '0' && *s <= '9') d = (u32)(*s - '0');
		else if (*s >= 'a' && *s <= 'f') d = (u32)(*s - 'a' + 10);
		else if (*s >= 'A' && *s <= 'F') d = (u32)(*s - 'A' + 10);
		else return -1;
		v = (v << 4) | d;
		if (v > 0xffffffffu) return -1;
	}
	*out = (u32)v;
	return 0;
}

static int run_server(const char *name, u32 count)
{
	u32 task = mach_task_self(), svc = 0;
	if (!count || !bootstrap_port || mach_port_allocate(task, RIGHT_RECEIVE, &svc)) return 10;
	if (mach_port_insert_right(task, svc, svc, MAKE_SEND)) return 11;
	i32 kr = bootstrap_register(bootstrap_port, name, svc);
	outn("server_reg_kr", kr);
	if (kr) return 12;
	for (u32 i = 0; i < count; i++) {
		struct m4_msg req = {0};
		// longer than the isolated client's two look-ups, which each wait 10 s for a silent port
		kr = mach_msg(&req, RCV | RCV_TIMEOUT, 0, sizeof req, svc, 30000, 0);
		if (kr || !req.h.remote || req.h.id != PING_ID || req.h.size < 28) { outn("server_rcv_kr", kr); return 13; }
		struct m4_msg rep = { { BITS(MOVE_SEND_ONCE, 0), 28, req.h.remote, 0, 0, REPLY_ID }, req.v ^ XOR_KEY, {0} };
		kr = mach_msg(&rep, SEND | SEND_TIMEOUT, 28, 0, 0, 2000, 0);
		if (kr) { outn("server_snd_kr", kr); return 14; }
	}
	outn("server_served", count);
	return 0;
}

static int run_client(const char *name, u32 tag)
{
	u32 task = mach_task_self(), dst = 0, none = 0;
	i32 lkr = ERR_UNKNOWN_SVC;
	struct m4_ts delay = { 0, 20000000 };
	for (int i = 0; i < 100 && lkr == ERR_UNKNOWN_SVC; i++) {
		lkr = bootstrap_look_up(bootstrap_port, name, &dst);
		if (lkr == ERR_UNKNOWN_SVC) nanosleep(&delay, 0);
	}
	outn("lookup_kr", lkr);
	if (lkr || !dst) return 20;
	u32 rp = mach_reply_port();
	struct m4_msg msg = { { BITS(COPY_SEND, MAKE_ONCE), 28, dst, rp, 0, PING_ID }, tag, {0} };
	i32 skr = mach_msg(&msg, SEND | SEND_TIMEOUT, 28, 0, 0, 2000, 0);
	struct m4_msg rep = {0};
	i32 rkr = skr ? skr : mach_msg(&rep, RCV | RCV_TIMEOUT, 0, sizeof rep, rp, 5000, 0);
	mach_port_mod_refs(task, rp, RIGHT_RECEIVE, -1);
	mach_port_deallocate(task, dst);
	int match = (!skr && !rkr && rep.h.size == 28 && rep.h.id == REPLY_ID && rep.v == (tag ^ XOR_KEY));
	outn("reply_match", match);
	i32 dkr = bootstrap_look_up(bootstrap_port, "com.apple.system.opendirectoryd.api", &none);
	outn("denied_kr", dkr);
	outn("denied_untouched", none == 0);
	return (match && dkr == ERR_UNKNOWN_SVC && none == 0) ? 0 : 21;
}

static int run_isolated(const char *name)
{
	u32 dst = 0, none = 0;
	outn("iso_bs_nz", bootstrap_port != 0);
	i32 kr1 = bootstrap_look_up(bootstrap_port, name, &dst);
	i32 kr2 = bootstrap_look_up(bootstrap_port, "com.apple.system.opendirectoryd.api", &none);
	outn("iso_svc_nonzero", dst != 0);
	outn("iso_svc_kr", kr1);
	outn("iso_denied_nonzero", none != 0);
	outn("iso_denied_kr", kr2);
	return (bootstrap_port != 0 && dst == 0 && none == 0 && kr1 != 0 && kr2 != 0) ? 0 : 30;
}

int main(int argc, char **argv)
{
	int rc = 2;
	u32 val = 0;
	if (argc >= 4 && streq(argv[1], "server") && !parse_dec(argv[3], &val)) rc = run_server(argv[2], val);
	else if (argc >= 4 && streq(argv[1], "client") && !parse_hex(argv[3], &val)) rc = run_client(argv[2], val);
	else if (argc >= 3 && streq(argv[1], "isolated")) rc = run_isolated(argv[2]);
	_exit(rc);
	return rc;
}
