// SPDX-License-Identifier: GPL-3.0-only
// test_kind: wire format of the two channel kinds that exist only in the test build of the provider (-DDH_TEST_KIND). Both behave the same.
// Their ids are at the end of the 2000+ range, so a test build can hold the real kinds too.
#ifndef DH_TEST_KIND_H
#define DH_TEST_KIND_H
#include "dh_proto.h"

enum { TK_BASE = 9800, TK_BASE2 = 9600, TK_OPEN = 0, TK_CTL = 1, TK_DESTROY = 2, TK_PORTS = 3 }; // request id = base + TK_*
enum { TK_OPEN_REP_DESC = 19, TK_PORTS_REP_DESC = DH_REPLY_MAX_DESC }; // vdec's 280-byte create reply, and the largest reply there is
enum { TK_INLINE = 1, TK_GATED = 2, TK_DISC_OPEN = 4, TK_DISC_CLOSE = 8, TK_TWICE = 16 }; // open flags (TK_TWICE: open() reserves its bytes twice): close at once inside close(); or stay closing until the provider gets SIGUSR2; disconnect by policy inside open(), inside close()
enum { TK_REASON_OPEN = 4101, TK_REASON_CLOSE = 4103 }; // the reasons those two give
enum { TK_F_TIMED_OUT = 1, TK_F_INTERRUPTED = 2 }; // fault: this request's reply is refused by the kernel (a full queue), rights handed back
enum { TK_BAD = 1, TK_TAKE = 100 }; // bad: TK_BAD + i makes reply right i one that does not exist; TK_TAKE (control): call dh_take_reply first
enum { TK_ECHO, TK_FAIL, TK_LATE, TK_LATE_BAD, TK_TAKE_TWICE, TK_RESERVE, TK_EARLY_CLOSED,
       TK_DISC, TK_DISC_LATER, TK_LATE_MUTE, TK_FIND, TK_RELABEL }; // TK_RELABEL: a_lo = the pidversion, a_hi = the pid (0: unchanged) the connection counts as from now on. TK_DISC: a_lo = reason, a_hi = calls (0: one). TK_DISC_LATER: from a worker thread after a_hi us. TK_LATE_MUTE: TK_LATE, but close() drops the held reply unanswered. TK_FIND: dh_chan_find_test(pidversion a_lo, handle a_hi); the reply's value is the handle found, 0 for none // TK_CTL ops

#pragma pack(push, 4)
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t d[2]; struct { uint32_t flags; int32_t fail; uint32_t close_ms, reserve_lo, reserve_hi, stall_ms, fault, bad; } body; } tk_open;
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t d[TK_OPEN_REP_DESC]; struct { int32_t status; uint32_t handle, conn_id, conn_flags, provider_mode, seen; } body; } tk_open_rep; // seen: dh_chan_handle() as open() saw it
typedef struct { mach_msg_header_t h; struct { uint32_t handle, op, a_lo, a_hi; } body; } tk_ctl;
typedef struct { mach_msg_header_t h; struct { int32_t status; uint32_t value; } body; } tk_ctl_rep;
typedef struct { mach_msg_header_t h; uint32_t handle; } tk_destroy;
typedef struct { mach_msg_header_t h; int32_t status; } tk_destroy_rep;
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t d[2]; struct { uint32_t handle; int32_t status; uint32_t bad, fault; } body; } tk_ports;
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t d[TK_PORTS_REP_DESC]; struct { int32_t status; uint32_t w[DH_REPLY_MAX_BODY / 4 - 1]; } body; } tk_ports_rep;
#pragma pack(pop)
DH_STATIC_ASSERT(sizeof(tk_open_rep) == 280 && sizeof(tk_ports_rep) == DH_REPLY_MAX, tk_sizes);

#define TK_ROWS(B) { \
	{ (B) + TK_OPEN, DH_PORT_CONNECTION, sizeof(tk_open), 1, 2 }, { (B) + TK_OPEN + 100, DH_PORT_REPLY, sizeof(tk_open_rep), 1, TK_OPEN_REP_DESC }, \
	{ (B) + TK_CTL, DH_PORT_CONNECTION, sizeof(tk_ctl), 0, 0 }, { (B) + TK_CTL + 100, DH_PORT_REPLY, sizeof(tk_ctl_rep), 0, 0 }, \
	{ (B) + TK_DESTROY, DH_PORT_CONNECTION, sizeof(tk_destroy), 0, 0 }, { (B) + TK_DESTROY + 100, DH_PORT_REPLY, sizeof(tk_destroy_rep), 0, 0 }, \
	{ (B) + TK_PORTS, DH_PORT_CONNECTION, sizeof(tk_ports), 1, 2 }, { (B) + TK_PORTS + 100, DH_PORT_REPLY, sizeof(tk_ports_rep), 1, TK_PORTS_REP_DESC } }

#endif
