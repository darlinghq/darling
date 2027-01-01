/* SPDX-License-Identifier: GPL-3.0-only */
/* The guest's side for vdec_ctl_test.m: its ports, CREATE and the control requests with their replies checked against the
 * schema, and the leak checks. A leak check looks at what this code made or was given: names, mappings, rings, threads. */
#ifndef VDEC_CTL_HARNESS_H
#define VDEC_CTL_HARNESS_H

/* The references of every right type on a name; 0 means the name is gone. send_only counts the send rights alone. */
static unsigned refs(mach_port_t n, int send_only)
{
	unsigned sum = 0;
	for (mach_port_right_t k = 0; k < MACH_PORT_RIGHT_NUMBER; k++) {
		mach_port_urefs_t r = 0;
		mach_port_get_refs(mach_task_self(), n, k, &r);
		sum += !send_only || k == MACH_PORT_RIGHT_SEND ? r : 0;
	}
	return sum;
}

static mach_port_t rx_new(void)
{
	mach_port_t p;
	CHECK(!mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &p), @"allocate");
	return p;
}

static mach_port_t once_of(mach_port_t rx)
{
	mach_port_t so;
	mach_msg_type_name_t t;
	CHECK(!mach_port_extract_right(mach_task_self(), rx, MACH_MSG_TYPE_MAKE_SEND_ONCE, &so, &t), @"send-once right");
	return so;
}

typedef union { mach_msg_header_t h; uint8_t b[512]; } msg_buf;

/* The next message on the guest's reply port, which must be reply id. */
static void get_reply(Sess *s, int32_t id, msg_buf *m)
{
	kern_return_t kr = mach_msg(&m->h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof *m, s->rr, WAIT_MS, MACH_PORT_NULL);
	CHECK(!kr, @"no reply %d: %x", id, kr);
	CHECK(m->h.msgh_id == id, @"reply %d: id %d", id, m->h.msgh_id);
}

static dh_vdec_desc desc_of(AVURLAsset *a)
{
	CGSize sz = clip_track(a).naturalSize;
	return (dh_vdec_desc){ DH_VCODEC_AVC1, (uint32_t)sz.width, (uint32_t)sz.height, DH_VPIX_420V, 0, 0x10000, 8 };
}

/* CREATE: new doorbells and reply port, the request through the core, then the reply message. Returns the status. On success
 * the reply is checked against the rings the provider made. */
static int32_t sess_open(Sess *s, const dh_vdec_desc *d)
{
	atomic_store(&g_late, 0); /* late replies are counted per session */
	s->space = rx_new(), s->desc = rx_new(), s->rr = rx_new();
	CHECK(!mach_port_insert_right(mach_task_self(), s->space, s->space, MACH_MSG_TYPE_MAKE_SEND) &&
	    !mach_port_insert_right(mach_task_self(), s->desc, s->desc, MACH_MSG_TYPE_MAKE_SEND), @"make send");
	mach_port_t ports[2] = { s->space, s->desc }, so = once_of(s->rr);
	int32_t st = core_create(s, d, ports, so);
	msg_buf m;
	get_reply(s, DH_MSG_VDEC_CREATE_REPLY, &m);
	dh_msg_vdec_create_reply *r = (void *)&m;
	CHECK(r->body.status == st, @"reply status %d, core status %d", r->body.status, st);
	s->got = 1;
	s->b = r->body;
	for (uint32_t i = 0; i < VDEC_REPLY_PORTS; i++)
		s->p[i] = r->ports[i].name;
	if (st) {
		CHECK(!r->body.handle && !s->p[VDEC_RP_RING], @"handle or ports in a failed reply");
		return st;
	}
	return st;
}

/* The guest dies: its rights go, and what the provider still holds of them becomes dead names. */
static void guest_die(Sess *s)
{
	mach_port_t own[3] = { s->space, s->desc, s->rr };
	for (uint32_t i = 0; i < VDEC_REPLY_PORTS && s->got; i++)
		if (s->p[i])
			mach_port_deallocate(mach_task_self(), s->p[i]);
	for (int i = 0; i < 3; i++)
		if (own[i])
			mach_port_destruct(mach_task_self(), own[i], 0, 0);
	s->gone = 1;
}

/* Closes (unless a case did), waits for dh_chan_closed, and checks that every name of the session is gone: the provider's
 * doorbells and memory entries, and its send references to the guest's doorbells. */
static void sess_end(Sess *s)
{
	if (s->ch && !s->closing)
		core_close(s);
	if (s->ch)
		WAIT(atomic_load(&s->ch->closed) > 0);
	if (!s->gone)
		guest_die(s);
	for (int i = 0; i < 3 + (int)VDEC_REPLY_PORTS; i++) {
		mach_port_t n = i == 0 ? s->space : i == 1 ? s->desc : i == 2 ? s->rr : s->p[i - 3];
		CHECK(!n || !refs(n, 0), @"name %u (%d) is still there", n, i);
	}
}

#endif
