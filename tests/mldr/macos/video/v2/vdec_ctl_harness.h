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

/* The next message on the guest's reply port, checked against the schema row of reply id: size and descriptor count. */
static void get_reply(Sess *s, int32_t id, msg_buf *m)
{
	const dh_msg_schema *row = row_of(id);
	kern_return_t kr = mach_msg(&m->h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof *m, s->rr, WAIT_MS, MACH_PORT_NULL);
	CHECK(!kr, @"no reply %d: %x", id, kr);
	uint32_t nd = (m->h.msgh_bits & MACH_MSGH_BITS_COMPLEX) ? ((mach_msg_body_t *)(&m->h + 1))->msgh_descriptor_count : 0;
	CHECK(m->h.msgh_id == id && m->h.msgh_size == row->size && nd == row->n_desc, @"reply %d: id %d, size %u, %u descriptors", id,
	    m->h.msgh_id, m->h.msgh_size, nd);
}

/* The status of the reply to request id, and its host_status, once it comes: from the core at once, or later from the engine. */
static int32_t reply_status(Sess *s, int32_t id, int32_t *host)
{
	msg_buf m;
	get_reply(s, id + 100, &m);
	if (host)
		*host = ((int32_t *)(&m.h + 1))[1];
	return ((int32_t *)(&m.h + 1))[0];
}

/* A control request through the core, and its reply. */
static int32_t call(Sess *s, int32_t id, int32_t *host)
{
	core_control(s, id, once_of(s->rr));
	return reply_status(s, id, host);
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
	if (s->quirk == Q_NULL_RIGHT || s->quirk == Q_DEAD_RIGHT) {
		mach_port_deallocate(mach_task_self(), s->space);
		ports[0] = s->quirk == Q_NULL_RIGHT ? MACH_PORT_NULL : MACH_PORT_DEAD;
	}
	if (s->quirk == Q_DEAD_REPLY) { /* the guest died: the send-once right is a dead name (the kernel sees it when the name is used) */
		mach_port_type_t ty;
		mach_port_destruct(mach_task_self(), s->rr, 0, 0), s->rr = MACH_PORT_NULL;
		mach_port_type(mach_task_self(), so, &ty);
	}
	if (s->quirk == Q_SAME_PORT) { /* one right as both doorbells: the request then holds two user references to one name */
		mach_port_deallocate(mach_task_self(), s->desc);
		CHECK(!mach_port_mod_refs(mach_task_self(), s->space, MACH_PORT_RIGHT_SEND, 1), @"second reference");
		ports[1] = ports[0];
	}
	if (s->quirk >= Q_KOBJECT_MEMORY && s->quirk <= Q_KOBJECT_HOST) { /* a send right to a kernel object, as a hostile guest supplies it */
		mach_port_deallocate(mach_task_self(), ports[0]);
		if (s->quirk == Q_KOBJECT_MEMORY) {
			memory_object_size_t n = 16384;
			CHECK(!mach_make_memory_entry_64(mach_task_self(), &n, 0, VM_PROT_READ | VM_PROT_WRITE | MAP_MEM_NAMED_CREATE, &ports[0],
			    MACH_PORT_NULL), @"memory entry");
		} else if (s->quirk == Q_KOBJECT_TASK) {
			ports[0] = mach_task_self();
			CHECK(!mach_port_mod_refs(mach_task_self(), ports[0], MACH_PORT_RIGHT_SEND, 1), @"task port reference");
		} else
			ports[0] = mach_host_self();
	}
	int32_t st = core_create(s, d, ports, so);
	if (st == DH_E_PROVIDER_GONE)
		return st;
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
	vdec_rings_cfg c = s->rings->cfg;
	CHECK(s->p[VDEC_RP_BITSTREAM] == c.bitstream.tx && s->p[VDEC_RP_RELEASE] == c.release.tx, @"doorbells swapped in the reply");
	CHECK(c.space_tx == ports[0] && c.desc_tx == ports[1], @"the guest's doorbells are wired the wrong way round");
	for (int i = 0; i < 2; i++) {
		mach_port_limits_t lim;
		mach_msg_type_number_t n = MACH_PORT_LIMITS_INFO_COUNT;
		CHECK(!mach_port_get_attributes(mach_task_self(), s->p[i], MACH_PORT_LIMITS_INFO, (mach_port_info_t)&lim, &n) &&
		    lim.mpl_qlimit == 1,
		    @"doorbell %d: queue limit %u", i, lim.mpl_qlimit);
	}
	CHECK(s->b.ring_total_bytes == vdec_rings_total_bytes(s->b.ring_bytes, s->b.slots) && s->b.slot_bytes == c.slot_bytes &&
	    s->ch->reserved == s->b.ring_total_bytes + (uint64_t)s->b.slots * s->b.slot_bytes + vdec_rings_private_bytes(s->b.ring_bytes), @"reply fields or reserved bytes");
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
	msg_buf m;
	if (s->ch && !s->closing)
		core_close(s);
	if (s->ch)
		WAIT(atomic_load(&s->ch->closed) > 0);
	if (!s->gone && s->rr)
		CHECK(mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, s->rr, 0, MACH_PORT_NULL) == MACH_RCV_TIMED_OUT,
		    @"a stray message");
	if (!s->gone && s->got)
		CHECK(!refs(s->space, 1) && !refs(s->desc, 1), @"the provider kept send references to the guest's doorbells");
	if (!s->gone)
		guest_die(s);
	for (int i = 0; i < 3 + (int)VDEC_REPLY_PORTS; i++) {
		mach_port_t n = i == 0 ? s->space : i == 1 ? s->desc : i == 2 ? s->rr : s->p[i - 3];
		CHECK(!n || !refs(n, 0), @"name %u (%d) is still there", n, i);
	}
}

/* ---- feeding the rings ---- */
static NSData *g_avcc; /* the clip's avcC, record 0 of every session */

static void push_format(vdec_rings *r)
{
	rings_push(r, VDEC_REC_FORMAT, 0, kCMTimeInvalid, kCMTimeInvalid, g_avcc.bytes, g_avcc.length);
}

/* The first n samples, then a barrier. */
static void push_clip(vdec_rings *r, NSArray<ClipSample *> *smp, NSUInteger n)
{
	for (NSUInteger i = 0; i < n; i++)
		rings_push(r, smp[i].sync ? VDEC_REC_KEYFRAME : 0, i, smp[i].pts, smp[i].dts, smp[i].data.bytes, smp[i].data.length);
	rings_push(r, VDEC_REC_BARRIER, 1000, kCMTimeInvalid, kCMTimeInvalid, NULL, 0);
}

/* An open session with record 0 in its ring, started if asked. */
static void open_fmt(Sess *s, const dh_vdec_desc *d, int start)
{
	CHECK(!sess_open(s, d), @"open");
	push_format(s->rings);
	CHECK(!start || !call(s, DH_MSG_VDEC_START, NULL), @"start");
}

static unsigned stat_of(const char *key) /* "key=" from the stats line */
{
	char buf[256], *b = buf;
	dispatch_sync(g_ctlq, ^{ vdec_channel_ops.stats(b, sizeof buf); });
	const char *p = strstr(b, key);
	CHECK(p, @"no %s in %s", key, b);
	return (unsigned)atoi(p + strlen(key));
}

static kern_return_t map_entry(mach_port_t e, uint64_t size, vm_prot_t cur, vm_prot_t max, uint8_t **out)
{
	mach_vm_address_t a = 0;
	kern_return_t kr = mach_vm_map(mach_task_self(), &a, size, 0, VM_FLAGS_ANYWHERE, e, 0, FALSE, cur, max, VM_INHERIT_NONE);
	*out = (uint8_t *)(uintptr_t)a;
	return kr;
}

static void unmap(uint8_t *p, uint64_t n)
{
	mach_vm_deallocate(mach_task_self(), (mach_vm_address_t)(uintptr_t)p, n);
}

/* What the process holds, for the leak loop: its live port names (Rosetta keeps a dead name per exited thread, and frees them in
 * batches) and its virtual size. */
static unsigned n_names(void)
{
	mach_port_name_array_t a;
	mach_port_type_array_t t;
	mach_msg_type_number_t na, nt;
	unsigned n = 0;
	CHECK(!mach_port_names(mach_task_self(), &a, &na, &t, &nt), @"mach_port_names");
	for (mach_msg_type_number_t i = 0; i < na; i++)
		n += !(t[i] & MACH_PORT_TYPE_DEAD_NAME);
	vm_deallocate(mach_task_self(), (vm_address_t)a, na * sizeof *a);
	vm_deallocate(mach_task_self(), (vm_address_t)t, nt * sizeof *t);
	return n;
}

static uint64_t vm_size(void)
{
	task_vm_info_data_t i;
	mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
	CHECK(!task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&i, &n), @"task_info");
	return i.virtual_size;
}

#endif
