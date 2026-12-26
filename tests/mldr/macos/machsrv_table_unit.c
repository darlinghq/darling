/* SPDX-License-Identifier: GPL-3.0-only */
/* In-process test of machsrv's register, check_in and lookup table: machsrv_table_unit REGISTER.hex CHECK_IN.hex LOOK_UP.hex. The
 * captured requests are re-addressed to a server in this process; replies are ours, so this proves self-consistency only. */
#include "machsrv.h"
#include "xpc_lookup.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int bad;
static void expect(const char *what, long got, long want)
{
	if (got != want) { printf("FAIL %s: got %ld want %ld\n", what, got, want); bad = 1; } else printf("ok %s=%ld\n", what, got);
}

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

static struct machsrv s;
static unsigned force_id; // when set, replaces the fixture's message id
static mach_port_t rp, X; // reply port; a port of ours that guests register
enum { REG, CHK, LOOK };
struct rep { int got; unsigned complex, port, disp; long err; };

// sends fixture KIND re-addressed to the server under NAME16 (16 bytes, as in the fixture) with `type` patched when type != 0
static struct rep call(int kind, const char *name16, unsigned port, unsigned type)
{
	unsigned char m[4096];
	memcpy(m, fx[kind], fn[kind]);
	unsigned w[6] = { 0x80000000u | 19u | (21u << 8), fn[kind], s.service, rp, 0, 0 };
	memcpy(&w[5], m + 20, 4);
	memcpy(m, w, sizeof w);
	if (force_id) memcpy(m + 20, &force_id, 4);
	for (unsigned k = 0; k < (kind == REG ? 2u : 1u); k++) { // descriptor 0: the port to register (register) or the domain port; the last is the domain port
		unsigned name = kind == REG && k == 0 ? port : s.service;
		memcpy(m + 28 + 12 * k, &name, 4);
		m[28 + 12 * k + 10] = 19; m[28 + 12 * k + 11] = 0;
	}
	unsigned char *n = memmem(m, fn[kind], "darling.test.reg", 16);
	memcpy(n, name16, 16);
	if (type) { unsigned char *t = memmem(m, fn[kind], "type\0\0\0\0", 8); memcpy(t + 12, &type, 4); }
	struct rep r = { 0, 0, 0, 0, -1 };
	mach_msg_header_t *h = (void *)m;
	if (mach_msg(h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, fn[kind], 0, 0, 1000, 0)) return r;
	machsrv_step(&s, 1000);
	union { mach_msg_header_t h; char b[1024]; } in;
	if (mach_msg(&in.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof in, rp, 1000, 0)) return r;
	r.got = 1;
	r.complex = (in.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) != 0;
	if (r.complex) { memcpy(&r.port, in.b + sizeof in.h + 4, 4); r.disp = (unsigned char)in.b[sizeof in.h + 4 + 10]; }
	const char *e = memmem(in.b, in.h.msgh_size, "error", 6);
	if (e) memcpy(&r.err, e + 12, 8);
	return r;
}
static char *nm(char *b, int i) { snprintf(b, 17, "darling.test.%03d", i); return b; }

// a message sent to `to` must arrive on X
static int reaches_x(mach_port_t to)
{
	mach_msg_header_t h = { MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), sizeof h, to, 0, 0, 99 };
	union { mach_msg_header_t h; char b[256]; } in;
	if (mach_msg(&h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof h, 0, 0, 1000, 0)) return 0;
	return !mach_msg(&in.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof in, X, 1000, 0) && in.h.msgh_id == 99;
}

int main(int argc, char **argv)
{
	if (argc != 4) return 2;
	for (int i = 0; i < 3; i++) load(argv[i + 1], i);
	mach_port_t t = mach_task_self();
	if (machsrv_init(&s) || mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &rp) || mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &X)) return 2;
	mach_port_insert_right(t, X, X, MACH_MSG_TYPE_MAKE_SEND);
	char b[17];
	struct rep r = call(REG, nm(b, 1), X, 0);
	expect("register_ok_is_not_a_lookup_reply", r.got && !r.complex && r.err == 0, 1); // a register answered as a lookup would be error 1102
	r = call(LOOK, nm(b, 1), 0, 0);
	expect("lookup_after_register_complex", r.got && r.complex && r.port != 0, 1);
	expect("lookup_returns_the_registered_port", reaches_x(r.port), 1);
	expect("duplicate_register", call(REG, nm(b, 1), X, 0).err, MACHSRV_NAME_IN_USE);
	expect("register_wrong_type", call(REG, nm(b, 2), X, 8).err, MACHSRV_BAD_NAME);
	expect("wrong_type_not_stored", call(LOOK, nm(b, 2), 0, 0).err, MACHSRV_BAD_NAME);
	force_id = 0x400000cd; // an id between register and check_in that nothing handles
	expect("unknown_id_not_handled", call(REG, nm(b, 4), X, 0).err, -1); // a handled request would carry an error code
	force_id = 0;
	expect("unknown_id_not_stored", call(LOOK, nm(b, 4), 0, 0).err, MACHSRV_BAD_NAME);
	mach_port_t D = machsrv_declare(&s, nm(b, 50));
	expect("declare", D != MACH_PORT_NULL && machsrv_declare(&s, nm(b, 50)) == MACH_PORT_NULL, 1);
	r = call(LOOK, nm(b, 50), 0, 0);
	expect("lookup_of_a_declared_name", r.complex && r.port != 0, 1);
	r = call(CHK, nm(b, 50), 0, 0);
	expect("check_in_hands_out_the_receive_right", r.complex && r.port == D && r.disp == MACH_MSG_TYPE_PORT_RECEIVE, 1);
	expect("check_in_twice", call(CHK, nm(b, 50), 0, 0).err, MACHSRV_ACTIVE);
	r = call(LOOK, nm(b, 50), 0, 0);
	expect("lookup_after_check_in", r.complex && r.port == D, 1);
	expect("check_in_unknown_name", call(CHK, nm(b, 51), 0, 0).err, MACHSRV_BAD_NAME);
	expect("check_in_of_a_registered_name", call(CHK, nm(b, 1), 0, 0).err, MACHSRV_BAD_NAME);
	expect("check_in_wrong_type", call(CHK, nm(b, 50), 0, 8).err, MACHSRV_BAD_NAME);
	for (int i = 100; i < 100 + MACHSRV_NAMES - 3; i++) call(REG, nm(b, i), X, 0); // with names 1 and 50 the table is one short of full
	expect("last_slot_register", call(REG, nm(b, 900), X, 0).err, 0);
	expect("table_full_register", call(REG, nm(b, 901), X, 0).err, MACHSRV_NO_ROOM);
	r = call(LOOK, nm(b, 1), 0, 0);
	expect("lookup_still_served_when_full", r.complex && r.port != 0, 1);
	expect("full_name_not_stored", call(LOOK, nm(b, 901), 0, 0).err, MACHSRV_BAD_NAME);
	// dead names: a fresh server; an entry whose receive right is destroyed is purged on the next access and its right released
	if (machsrv_init(&s)) return 2;
	mach_port_t Y, Z;
	mach_port_urefs_t refs = 0;
	mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &Y);
	mach_port_insert_right(t, Y, Y, MACH_MSG_TYPE_MAKE_SEND);
	call(REG, nm(b, 1), Y, 0);
	mach_port_get_refs(t, Y, MACH_PORT_RIGHT_SEND, &refs);
	expect("registered_right_held", refs, 2); // ours and the table's
	mach_port_mod_refs(t, Y, MACH_PORT_RIGHT_RECEIVE, -1);
	expect("dead_name_not_handed_out", call(LOOK, nm(b, 1), 0, 0).err, MACHSRV_BAD_NAME);
	mach_port_get_refs(t, Y, MACH_PORT_RIGHT_DEAD_NAME, &refs);
	expect("dead_entry_released", refs, 1);
	mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &Z);
	mach_port_insert_right(t, Z, Z, MACH_MSG_TYPE_MAKE_SEND);
	for (int i = 0; i < MACHSRV_NAMES; i++) call(REG, nm(b, 100 + i), Z, 0);
	expect("table_full_of_live_entries", call(REG, nm(b, 900), Z, 0).err, MACHSRV_NO_ROOM);
	mach_port_mod_refs(t, Z, MACH_PORT_RIGHT_RECEIVE, -1);
	expect("full_table_of_dead_entries_accepts", call(REG, nm(b, 901), X, 0).err, 0);
	mach_port_get_refs(t, Z, MACH_PORT_RIGHT_DEAD_NAME, &refs);
	expect("all_dead_entries_released", refs, 1);
	expect("live_entry_kept", call(LOOK, nm(b, 901), 0, 0).complex, 1);
	{ // an entry the table does not own (machsrv_add): purged when dead, but its right is the caller's and must not be released
		mach_port_t Q;
		mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &Q);
		mach_port_insert_right(t, Q, Q, MACH_MSG_TYPE_MAKE_SEND);
		expect("add_unowned", machsrv_add(&s, nm(b, 950), Q), 0);
		mach_port_mod_refs(t, Q, MACH_PORT_RIGHT_RECEIVE, -1);
		expect("unowned_dead_entry_purged", call(LOOK, nm(b, 950), 0, 0).err, MACHSRV_BAD_NAME);
		refs = 99;
		mach_port_get_refs(t, Q, MACH_PORT_RIGHT_DEAD_NAME, &refs);
		expect("unowned_right_not_released", refs, 1);
	}
	return bad;
}
