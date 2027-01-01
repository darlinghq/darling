// SPDX-License-Identifier: GPL-3.0-only
// machsrv's job calls (ids 402 to 404) in one process, so that a client can be made to die with its request queued and the table can
// be read: the rule "no usable reply right, no change", the contract's size and descriptor rows, and the layout of the replies.
// Requests are the structs mig made from the in-tree job.defs. Every FAIL line names the row.
#include "job.h"
#include "machsrv.h"
#include <mach/mach.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int bad;
#define ROW(c, ...) do { if (!(c)) { printf("FAIL %s: ", row); printf(__VA_ARGS__); putchar('\n'); bad = 1; } } while (0)
static const char *row = "";
static struct machsrv s;
enum { NONE, ONCE, PLAIN, DEAD_ONCE, DEAD_PLAIN };
union req { __Request__check_in2_t c; __Request__register2_t r; __Request__look_up2_t l; char b[512]; };
union rep { mach_msg_header_t h; char b[512]; };

static mach_port_t rcv(int send) { mach_port_t p, t = mach_task_self(); mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &p); if (send) mach_port_insert_right(t, p, p, MACH_MSG_TYPE_MAKE_SEND); return p; }
static unsigned nnames(void)
{
	mach_port_name_array_t n; mach_port_type_array_t ty; mach_msg_type_number_t a = 0, b = 0;
	mach_port_names(mach_task_self(), &n, &a, &ty, &b);
	vm_deallocate(mach_task_self(), (vm_address_t)n, a * sizeof *n); vm_deallocate(mach_task_self(), (vm_address_t)ty, b * sizeof *ty);
	return a;
}

// Sends r (size bytes, id) to machsrv with a reply right of that kind, lets machsrv handle it, and returns the reply's id (-1: none).
// The reply is left in *out; *got is its size.
static int call(union req *r, unsigned size, int id, int kind, union rep *out, unsigned *got)
{
	mach_port_t rp = rcv(kind == PLAIN || kind == DEAD_PLAIN), t = mach_task_self();
	mach_msg_header_t *h = &r->c.Head;
	h->msgh_bits = (h->msgh_bits & MACH_MSGH_BITS_COMPLEX) | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, kind == NONE ? 0 : kind == ONCE || kind == DEAD_ONCE ? MACH_MSG_TYPE_MAKE_SEND_ONCE : MACH_MSG_TYPE_COPY_SEND);
	h->msgh_remote_port = s.service; h->msgh_local_port = kind == NONE ? MACH_PORT_NULL : rp; h->msgh_id = id;
	if (mach_msg(h, MACH_SEND_MSG, size, 0, 0, 0, 0)) { printf("FAIL %s: send\n", row); bad = 1; return -1; }
	if (kind == DEAD_ONCE || kind == DEAD_PLAIN) mach_port_mod_refs(t, rp, MACH_PORT_RIGHT_RECEIVE, -1); // the client dies with the request queued
	machsrv_step(&s, 1000);
	int rid = -1;
	if ((kind == ONCE || kind == PLAIN) && !mach_msg(&out->h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof *out, rp, 200, 0)) { rid = out->h.msgh_id; if (got) *got = out->h.msgh_size; }
	if (kind == ONCE || kind == PLAIN || kind == NONE) mach_port_mod_refs(t, rp, MACH_PORT_RIGHT_RECEIVE, -1);
	if (kind == PLAIN || kind == DEAD_PLAIN) mach_port_deallocate(t, rp);
	return rid;
}
static int retcode(union rep *r) { return ((int *)r)[8]; }
static int look(const char *n) // 404 with a good right: 0 for found (the send right is released), or the error
{
	union req q; union rep r; unsigned got = 0;
	memset(&q, 0, sizeof q); strcpy(q.l.servicename, n);
	if (call(&q, sizeof q.l, 404, ONCE, &r, &got) != 504) return -1;
	if (got == 40) { mach_port_deallocate(mach_task_self(), ((mach_msg_port_descriptor_t *)(r.b + 28))->name); return 0; }
	return retcode(&r);
}
// what a change would show: the table's names, kinds and ports, and the names in the port space
static void snapshot(char *out, unsigned *names)
{
	int n = 0;
	for (int i = 0; i < s.ntable; i++) n += snprintf(out + n, 4096 - n, "%s/%d/%u;", s.table[i].name, s.table[i].kind, s.table[i].port);
	*names = nnames();
}

static void t_no_right(void)
{
	static const char *kinds[] = { "none", "once", "plain", "dead send-once", "dead plain" };
	static const char *names[] = { "u.declared", "u.unknown", "u.active" };
	for (int id = 402; id <= 403; id++) for (int nm = 0; nm < 3; nm++) for (int kind = NONE; kind <= DEAD_PLAIN; kind++) {
		char before[4096], after[4096], what[128];
		unsigned nb, na, got = 0;
		union req q; union rep r;
		if (kind == ONCE) continue; // the good case: other rows
		snprintf(what, sizeof what, "%d on %s with a %s reply right", id, names[nm], kinds[kind]); row = what;
		memset(&q, 0, sizeof q);
		if (id == 402) strcpy(q.c.servicename, names[nm]);
		else { q.r.Head.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.r.msgh_body.msgh_descriptor_count = 1; q.r.serviceport.name = rcv(1); q.r.serviceport.disposition = MACH_MSG_TYPE_COPY_SEND; q.r.serviceport.type = MACH_MSG_PORT_DESCRIPTOR; strcpy(q.r.servicename, names[nm]); }
		mach_port_t sent = id == 403 ? q.r.serviceport.name : 0;
		snapshot(before, &nb);
		int rid = call(&q, id == 402 ? sizeof q.c : sizeof q.r, id, kind, &r, &got);
		snapshot(after, &na);
		ROW(rid == -1, "a reply %d was sent", rid);
		ROW(!strcmp(before, after), "the table changed: %s -> %s", before, after);
		ROW(na == nb, "the port space changed: %u names before, %u after", nb, na);
		if (sent) { mach_port_mod_refs(mach_task_self(), sent, MACH_PORT_RIGHT_RECEIVE, -1); mach_port_deallocate(mach_task_self(), sent); }
		ROW(look("u.declared") == 0 && look("u.active") == 0 && look("u.unknown") == MACHSRV_BAD_NAME, "look-ups afterwards");
	}
}

static void t_sizes_and_layout(void)
{
	union req q; union rep r;
	unsigned got;
	int rid;
	memset(&q, 0, sizeof q);
	row = "402 longer than its layout"; rid = call(&q, sizeof q.c + 8, 402, ONCE, &r, &got); ROW(rid == 502 && retcode(&r) == MIG_BAD_ARGUMENTS, "id %d code %d", rid, retcode(&r));
	row = "404 longer than its layout"; memset(&q, 0, sizeof q); rid = call(&q, sizeof q.l + 8, 404, ONCE, &r, &got); ROW(rid == 504 && retcode(&r) == MIG_BAD_ARGUMENTS, "id %d code %d", rid, retcode(&r));
	row = "403 longer than its layout"; memset(&q, 0, sizeof q); q.r.Head.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.r.msgh_body.msgh_descriptor_count = 1;
	q.r.serviceport.disposition = MACH_MSG_TYPE_COPY_SEND; q.r.serviceport.type = MACH_MSG_PORT_DESCRIPTOR;
	rid = call(&q, sizeof q.r + 8, 403, ONCE, &r, &got); ROW(rid == 503 && retcode(&r) == MIG_BAD_ARGUMENTS, "id %d code %d", rid, retcode(&r));
	row = "404 with the complex bit"; memset(&q, 0, sizeof q); q.l.Head.msgh_bits = MACH_MSGH_BITS_COMPLEX; rid = call(&q, sizeof q.l, 404, ONCE, &r, &got); ROW(rid == 504 && retcode(&r) == MIG_BAD_ARGUMENTS, "id %d code %d", rid, retcode(&r));
	row = "402 with the complex bit"; memset(&q, 0, sizeof q); q.c.Head.msgh_bits = MACH_MSGH_BITS_COMPLEX; rid = call(&q, sizeof q.c, 402, ONCE, &r, &got); ROW(rid == 502 && retcode(&r) == MIG_BAD_ARGUMENTS, "id %d code %d", rid, retcode(&r));
	row = "403 name without a NUL"; memset(&q, 0, sizeof q); q.r.Head.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.r.msgh_body.msgh_descriptor_count = 1; q.r.serviceport.disposition = MACH_MSG_TYPE_COPY_SEND; q.r.serviceport.type = MACH_MSG_PORT_DESCRIPTOR;
	memset(q.r.servicename, 'a', sizeof q.r.servicename); rid = call(&q, sizeof q.r, 403, ONCE, &r, &got); ROW(rid == 503 && retcode(&r) == MIG_BAD_ARGUMENTS, "id %d code %d", rid, retcode(&r));
	row = "403 descriptor of another type, size 184"; memset(&q, 0, sizeof q); q.r.Head.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.r.msgh_body.msgh_descriptor_count = 1;
	q.r.serviceport.disposition = MACH_MSG_TYPE_PORT_SEND /* the byte the kernel leaves alone in an out-of-line descriptor */; q.r.serviceport.type = MACH_MSG_OOL_DESCRIPTOR; strcpy(q.r.servicename, "u.ool");
	rid = call(&q, sizeof q.r, 403, ONCE, &r, &got); ROW(rid == 503 && retcode(&r) == MIG_BAD_ARGUMENTS && look("u.ool") == MACHSRV_BAD_NAME, "id %d code %d", rid, retcode(&r));
	// an out-of-line ports descriptor is the one that a server without the type check answers differently: it takes the descriptor's
	// address for a port name, and the address of this empty descriptor is 0, so that server answers 0 (the real one answers -304).
	// Sent with COPY_SEND it arrives with disposition 17 and type 2, in a message of 184 bytes
	row = "403 out-of-line ports descriptor, size 184"; memset(&q, 0, sizeof q); q.r.Head.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.r.msgh_body.msgh_descriptor_count = 1;
	q.r.serviceport.disposition = MACH_MSG_TYPE_COPY_SEND; q.r.serviceport.type = MACH_MSG_OOL_PORTS_DESCRIPTOR; strcpy(q.r.servicename, "u.oolp");
	rid = call(&q, sizeof q.r, 403, ONCE, &r, &got); ROW(rid == 503 && retcode(&r) == MIG_BAD_ARGUMENTS && look("u.oolp") == MACHSRV_BAD_NAME, "id %d code %d", rid, retcode(&r));
	// replies: the 36-byte error and the 403 success carry NDR_record, the 402 reply has it at 40 and an instance id of zeros, 404 has none
	row = "error reply layout"; memset(&q, 0, sizeof q); strcpy(q.l.servicename, "u.none"); rid = call(&q, sizeof q.l, 404, ONCE, &r, &got);
	ROW(got == 36 && !memcmp(r.b + 24, &NDR_record, sizeof NDR_record) && retcode(&r) == MACHSRV_BAD_NAME, "size %u code %d", got, retcode(&r));
	row = "403 success reply layout"; memset(&q, 0, sizeof q); q.r.Head.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.r.msgh_body.msgh_descriptor_count = 1; q.r.serviceport.name = rcv(1);
	q.r.serviceport.disposition = MACH_MSG_TYPE_COPY_SEND; q.r.serviceport.type = MACH_MSG_PORT_DESCRIPTOR; strcpy(q.r.servicename, "u.reg");
	rid = call(&q, sizeof q.r, 403, ONCE, &r, &got); ROW(rid == 503 && got == 36 && retcode(&r) == 0 && !memcmp(r.b + 24, &NDR_record, sizeof NDR_record), "size %u code %d", got, retcode(&r));
	row = "402 reply layout"; memset(&q, 0, sizeof q); strcpy(q.c.servicename, "u.declared"); memset(r.b, 0xaa, sizeof r.b);
	rid = call(&q, sizeof q.c, 402, ONCE, &r, &got);
	static const unsigned char zero[16];
	ROW(rid == 502 && got == 64 && (r.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) && !memcmp(r.b + 40, &NDR_record, sizeof NDR_record) && !memcmp(r.b + 48, zero, 16), "size %u", got);
	row = "404 reply layout"; memset(&q, 0, sizeof q); strcpy(q.l.servicename, "u.active"); memset(r.b, 0xaa, sizeof r.b);
	rid = call(&q, sizeof q.l, 404, ONCE, &r, &got); ROW(rid == 504 && got == 40 && ((mach_msg_port_descriptor_t *)(r.b + 28))->disposition == MACH_MSG_TYPE_PORT_SEND, "size %u disposition %u", got, ((mach_msg_port_descriptor_t *)(r.b + 28))->disposition);
}

static void t_full_table(void)
{
	union req q; union rep r; unsigned got;
	char n[32];
	for (int i = 0; s.ntable < MACHSRV_NAMES; i++) { snprintf(n, sizeof n, "u.fill%d", i); machsrv_add(&s, n, rcv(1)); }
	row = "402 on an unknown name with a full table"; memset(&q, 0, sizeof q); strcpy(q.c.servicename, "u.overflow");
	int rid = call(&q, sizeof q.c, 402, ONCE, &r, &got); ROW(rid == 502 && retcode(&r) == MACHSRV_NO_ROOM && look("u.overflow") == MACHSRV_BAD_NAME, "id %d code %d", rid, retcode(&r));
}

// The XPC form, from the captured requests (the same files as machsrv_table_unit): a request whose reply right is dead, or absent, must
// get no reply and change nothing, for a look-up, a register and a check-in. What a reply would leave is a "reply kr" line in the log.
static unsigned char fx[3][4096];
static unsigned fn[3];
static void load(const char *path, int i)
{
	FILE *f = fopen(path, "r");
	char line[256];
	if (!f) { perror(path); exit(2); }
	while (fgets(line, sizeof line, f))
		if (strncmp(line, "bits=", 5)) for (const char *p = line; p[0] && p[1] && p[1] != '\n'; p += 3) fx[i][fn[i]++] = (unsigned char)strtoul((char[]){ p[0], p[1], 0 }, 0, 16);
	fclose(f);
}
enum { XREG, XCHK, XLOOK };
static void xpc_call(int kind, const char *name16, mach_port_t port, int rkind) // the request re-addressed to this server
{
	unsigned char m[4096];
	mach_port_t rp = rcv(0), t = mach_task_self();
	memcpy(m, fx[kind], fn[kind]);
	unsigned w[6] = { 0x80000000u | 19u | ((rkind == NONE ? 0u : 21u) << 8), fn[kind], s.service, rkind == NONE ? 0 : rp, 0, 0 };
	memcpy(&w[5], m + 20, 4);
	memcpy(m, w, sizeof w);
	for (unsigned k = 0; k < (kind == XREG ? 2u : 1u); k++) { // the port to register, then the domain port
		unsigned name = kind == XREG && k == 0 ? port : s.service;
		memcpy(m + 28 + 12 * k, &name, 4); m[28 + 12 * k + 10] = 19; m[28 + 12 * k + 11] = 0;
	}
	memcpy(memmem(m, fn[kind], "darling.test.reg", 16), name16, 16);
	if (mach_msg((mach_msg_header_t *)m, MACH_SEND_MSG | MACH_SEND_TIMEOUT, fn[kind], 0, 0, 1000, 0)) { printf("FAIL %s: send\n", row); bad = 1; }
	if (rkind == DEAD_ONCE) mach_port_mod_refs(t, rp, MACH_PORT_RIGHT_RECEIVE, -1);
	machsrv_step(&s, 1000);
	if (rkind != DEAD_ONCE) mach_port_mod_refs(t, rp, MACH_PORT_RIGHT_RECEIVE, -1);
}
static void t_xpc_dead(void)
{
	static const char *kinds[] = { "register", "check_in", "look-up" };
	for (int kind = XREG; kind <= XLOOK; kind++) for (int rk = NONE; rk <= DEAD_ONCE; rk += DEAD_ONCE - NONE) {
		char before[4096], after[4096], what[96], logbuf[4096] = "";
		unsigned nb, na;
		FILE *log = tmpfile();
		snprintf(what, sizeof what, "XPC %s with a %s reply right", kinds[kind], rk == NONE ? "missing" : "dead"); row = what;
		mach_port_t reg = kind == XREG ? rcv(1) : 0;
		snapshot(before, &nb);
		s.log = log;
		xpc_call(kind, kind == XCHK ? "darling.test.dcl" : kind == XREG ? "darling.test.new" : "darling.test.dcl", reg, rk);
		s.log = 0;
		rewind(log); fread(logbuf, 1, sizeof logbuf - 1, log); fclose(log);
		snapshot(after, &na);
		ROW(!strstr(logbuf, "reply kr="), "a reply was sent: %s", logbuf);
		ROW(!strcmp(before, after), "the table changed: %s -> %s", before, after);
		ROW(na == nb, "the port space changed: %u names before, %u after", nb, na);
		if (reg) { mach_port_mod_refs(mach_task_self(), reg, MACH_PORT_RIGHT_RECEIVE, -1); mach_port_deallocate(mach_task_self(), reg); }
	}
}

int main(int argc, char **argv)
{
	if (argc != 4) return 2; // the captured requests: register, check_in, look_up
	load(argv[1], XREG); load(argv[2], XCHK); load(argv[3], XLOOK);
	if (machsrv_init(&s) || !machsrv_declare(&s, "u.declared") || !machsrv_declare(&s, "darling.test.dcl")) return 2;
	mach_port_t a = rcv(1);
	machsrv_add(&s, "u.active", a);
	t_no_right();
	t_xpc_dead();
	t_sizes_and_layout();
	t_full_table();
	if (!bad) puts("ok: the job calls in one process");
	return bad;
}
