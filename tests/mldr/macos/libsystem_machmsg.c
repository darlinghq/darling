/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest on the private libSystem: mach_msg to a message-queue port (loopback, timeout, dead destination). */
#include "mach_guest.h"

int main(void)
{
	u32 task = mach_task_self(), name = 0, dead = 0;
	mach_port_allocate(task, RIGHT_RECEIVE, &name);
	outn("insert_right_kr", mach_port_insert_right(task, name, name, MAKE_SEND));
	struct { hdr_t h; u32 payload; u32 pad[16]; } m = { { BITS(COPY_SEND, 0), sizeof(hdr_t) + 4, name, 0, 0, 4242 }, 0xfeedbeef };
	outn("send_kr", mach_msg(&m, SEND, m.h.size, 0, 0, 0, 0));
	struct { hdr_t h; u32 payload; u32 pad[16]; } q = { { 0 } };
	outn("recv_kr", mach_msg(&q, RCV | RCV_TIMEOUT, 0, sizeof q, name, 1000, 0));
	outn("recv_id", q.h.id);
	outn("recv_payload", q.payload);
	outn("recv_size", q.h.size);
	outn("recv_timeout_kr", mach_msg(&q, RCV | RCV_TIMEOUT, 0, sizeof q, name, 10, 0));
	/* send + receive in one call: the message goes to ourselves and comes back */
	m.h.id = 7; m.payload = 0x1234;
	outn("sendrcv_kr", mach_msg(&m, SEND | RCV | RCV_TIMEOUT, m.h.size, sizeof q, name, 1000, 0));
	outn("sendrcv_id", m.h.id); outn("sendrcv_payload", m.payload);
	/* a destination whose receive right is gone */
	mach_port_allocate(task, RIGHT_RECEIVE, &dead);
	mach_port_insert_right(task, dead, dead, MAKE_SEND);
	mach_port_mod_refs(task, dead, RIGHT_RECEIVE, -1);
	m.h.remote = dead; m.h.id = 9;
	outn("dead_dest_kr", mach_msg(&m, SEND | SEND_TIMEOUT, m.h.size, 0, 0, 10, 0));
	_exit(0);
	return 0;
}
