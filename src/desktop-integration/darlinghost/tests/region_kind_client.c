// SPDX-License-Identifier: GPL-3.0-only
// region_kind_client: the client side of region_kind.c, written like a kind's client file (dh_call, then dh_cchan_add). Linked into region_test, and
// into the native guest library of h0.sh as an extra source (tools/build_client.sh guest OUT FILE), so a guest program can call these three.
#include "region_kind.h"
#include "../client/dh_client_chan.h"
#include <string.h>

// Opens a channel: size bytes of region (flags RK_*), an echo thread over two rings at ring_off if that is not 0. The client's two bells go into the
// request, the region, a read-only entry of all of it and the provider's two bells come back. Region 1 is read-write, region 2 read-only. On an error nothing is left
// here, and the provider's channel is destroyed again if it was made (an entry that is refused by dh_cchan_add).
int32_t dh_test_rk_open(uint32_t conn, uint32_t flags, uint32_t size, uint32_t ring_off, uint32_t cap, uint32_t *ch)
{
	mach_port_t rx[2], tx[2], ptx[2] = { MACH_PORT_NULL, MACH_PORT_NULL };
	rk_open q;
	dh_reply_buf m;
	int32_t r = dh_cchan_bell_new(&rx[0], &tx[0]);
	if (!r && (r = dh_cchan_bell_new(&rx[1], &tx[1]))) dh_cchan_bell_free(&rx[0], &tx[0]);
	if (r) return r;
	memset(&q, 0, sizeof q);
	q.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.h.msgh_size = sizeof q; q.h.msgh_id = RK_BASE + RK_OPEN; q.b.msgh_descriptor_count = 2;
	for (int i = 0; i < 2; i++) q.d[i] = (mach_msg_port_descriptor_t){ .name = tx[i], .disposition = MACH_MSG_TYPE_MOVE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	q.body.size_lo = size; q.body.flags = flags; q.body.ring_off = ring_off; q.body.ring_cap = cap;
	r = dh_call(conn, &q.h, sizeof(rk_open_rep), 4, &m); // the request's MOVE_SEND rights are used up, whatever happens
	if (r) { dh_cchan_bell_free(&rx[0], &(mach_port_t){ MACH_PORT_NULL }); dh_cchan_bell_free(&rx[1], &(mach_port_t){ MACH_PORT_NULL }); return r; }
	uint32_t body[3], handle, sz; // read once; status, handle, size
	memcpy(body, dh_reply_body(&m, 4), sizeof body);
	handle = body[1]; sz = body[2];
	dh_cregion_desc reg[2] = { { 1, dh_reply_port(&m, 0), sz, DH_MAP_READ | DH_MAP_WRITE, 0 }, { 2, dh_reply_port(&m, 1), sz, DH_MAP_READ, 0 } };
	ptx[0] = dh_reply_port(&m, 2); ptx[1] = dh_reply_port(&m, 3);
	r = dh_cchan_add(conn, handle, DH_CK_TEST, reg, flags & RK_PROBE ? 0 : 2, rx, ptx, NULL, NULL); // takes every right, also when it fails
	if (r) {
		rk_destroy d = { .h = { .msgh_size = sizeof d, .msgh_id = RK_BASE + RK_DESTROY }, .handle = handle };
		dh_call(conn, &d.h, sizeof(rk_destroy_rep), 0, &m);
		return r;
	}
	*ch = handle;
	return DH_OK;
}

// One control request. w receives the four reply words, or may be NULL.
int32_t dh_test_rk_ctl(uint32_t conn, uint32_t ch, uint32_t op, uint32_t a, uint32_t b, uint32_t *w)
{
	rk_ctl q; dh_reply_buf m;
	memset(&q, 0, sizeof q);
	q.h.msgh_size = sizeof q; q.h.msgh_id = RK_BASE + RK_CTL; q.body.handle = ch; q.body.op = op; q.body.a = a; q.body.b = b;
	int32_t r = dh_call(conn, &q.h, sizeof(rk_ctl_rep), 0, &m);
	if (!r && w) memcpy(w, (const char *)dh_reply_body(&m, 0) + 4, 16);
	return r;
}

// Closes the client's record first (waiters wake), then the provider's channel.
int32_t dh_test_rk_close(uint32_t conn, uint32_t ch)
{
	rk_destroy d; dh_reply_buf m;
	memset(&d, 0, sizeof d);
	dh_cchan_remove(conn, ch);
	d.h.msgh_size = sizeof d; d.h.msgh_id = RK_BASE + RK_DESTROY; d.handle = ch;
	return dh_call(conn, &d.h, sizeof(rk_destroy_rep), 0, &m);
}
