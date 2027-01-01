/* SPDX-License-Identifier: GPL-3.0-only */
/* The rings of vdec_rings.h in process. Included after vdec_ctl_fake.h, which has the lock they share. */
#ifndef VDEC_RINGS_FAKE_H
#define VDEC_RINGS_FAKE_H

struct vdec_rings {
	vdec_rings_cfg cfg;
	dh_chan *owner;
	vdec_rec recs[128];
	vdec_desc ring[128];
	uint32_t rel[2];       /* the guest's one pending release: slot, generation */
	unsigned nrecs, head, tail_seen, rel_pending;
	atomic_uint popped, published, consumed; /* records the engine took; descriptors it published, and the guest took */
};

uint64_t vdec_rings_total_bytes(uint32_t ring_bytes, uint32_t slots)
{
	uint64_t n = VDEC_REGION_GRANULE + ring_bytes + 128u * 64u + 8u * 64u + slots;
	return (n + (VDEC_REGION_GRANULE - 1)) & ~(uint64_t)(VDEC_REGION_GRANULE - 1);
}

int32_t vdec_rings_create(const vdec_rings_cfg *cfg, vdec_rings **out)
{
	vdec_rings *r = calloc(1, sizeof *r);
	r->cfg = *cfg;
	r->owner = atomic_load(&g_open_ch);
	LOCKED r->owner->rings = r;
	atomic_fetch_add(&g_rings_live, 1);
	*out = r;
	return DH_OK;
}

void vdec_rings_destroy(vdec_rings *r)
{
	LOCKED r->owner->rings = NULL;
	atomic_fetch_sub(&g_rings_live, 1);
	free(r);
}

int vdec_rings_has_record0(vdec_rings *r) /* stays true once popped: only the session state refuses a second START */
{
	(void)r;
	return 0;
}

void vdec_rings_io(vdec_rings *r, vdec_io *io)
{
	(void)r;
	memset(io, 0, sizeof *io); /* no engine runs before START */
}

#endif
