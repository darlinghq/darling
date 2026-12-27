/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest: lists every right in its IPC space (mach_port_names), classifies each with mach_port_kobject, and tries a denied lookup through each queue send right. */
#include "mach_guest.h"

typedef struct { hdr_t h; u32 body[60]; } mig_t;
static u32 rp; /* one reply port for the whole scan, so a transient port of ours never shows up as a right */
/* nargs: 0 or 1 */
static long mig(u32 port, i32 id, int nargs, i32 arg, mig_t *rep)
{
	mig_t rq = { { 0 } };
	rq.body[1] = 1; rq.body[2] = (u32)arg;
	rq.h.bits = BITS(COPY_SEND, MAKE_ONCE); rq.h.remote = port; rq.h.local = rp; rq.h.id = id; rq.h.size = nargs ? sizeof(hdr_t) + 12 : sizeof(hdr_t); /* a routine without arguments has no NDR record */
	long kr = mach_msg(&rq, SEND | RCV | RCV_TIMEOUT, rq.h.size, sizeof rq, rp, 2000, 0);
	if (kr == 0) { u32 *s = (u32 *)&rq, *d = (u32 *)rep; for (u32 i = 0; i < sizeof *rep / 4; i++) d[i] = s[i]; }
	return kr;
}
static void hex(const char *k, u32 v)
{
	char b[8]; int n = 0;
	out(k);
	for (int s = 28; s >= 0; s -= 4) b[n++] = "0123456789abcdef"[(v >> s) & 15];
	write(1, b, 8);
}

int main(void)
{
	u32 task = mach_task_self(), bs = 0, nrights = 0;
	mig_t r = { { 0 } };
	task_get_special_port(task, 4, &bs);
	rp = mach_reply_port();
	hex("bootstrap=0x", bs); out("\n");
	/* reply: two out-of-line arrays (names, types), each a 16-byte descriptor {address, flags, size}, then NDR and two counts */
	if (mig(task, 3200, 0, 0, &r) || !(r.h.bits & 0x80000000u) || r.body[0] != 2) { out("names_failed\n"); _exit(1); }
	const u32 *names = (const u32 *)(((u64)r.body[2] << 32) | r.body[1]), *types = (const u32 *)(((u64)r.body[6] << 32) | r.body[5]);
	u32 count = r.body[11];
	outn("names_count_matches", count == r.body[12] && r.body[4] == count * 4 && r.body[8] == count * 4);
	for (u32 i = 0; i < count; i++) {
		u32 name = names[i], type = types[i], kobj = 0xdead;
		mig_t k = { { 0 } };
		if (name == rp) continue;
		if (!mig(task, 3230, 1, (i32)name, &k) && !k.body[2]) kobj = k.body[3];
		nrights++;
		hex("right name=0x", name); hex(" type=0x", type); hex(" kobject=0x", kobj);
		if ((type & 0x10000) && kobj == 0xffffffffu) { /* a send right to a message queue: ask it for a denied name */
			u32 p = 0;
			long kr = bootstrap_look_up(name, "com.apple.system.logger", &p);
			hex(" denied_kr=0x", (u32)kr); hex(" denied_port=0x", p);
			if (p) { out("\n"); break; } /* a right that answers: stop, the port it gave is another queue right we must not probe */
		}
		out("\n");
	}
	outn("rights", nrights);
	_exit(0);
	return 0;
}
