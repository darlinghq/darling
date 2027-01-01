// SPDX-License-Identifier: GPL-3.0-only
// machsrv's job calls (ids 402 to 404) in one process, so that a client can be made to die with its request queued and the table can
// be read: the rule "no usable reply right, no change" for a missing, a plain and a dead reply right.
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

int main(void)
{
	if (machsrv_init(&s) || !machsrv_declare(&s, "u.declared")) return 2;
	mach_port_t a = rcv(1);
	machsrv_add(&s, "u.active", a);
	t_no_right();
	if (!bad) puts("ok: the job calls in one process");
	return bad;
}
