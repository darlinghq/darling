/* SPDX-License-Identifier: GPL-3.0-only */
/* The rings of vdec_rings.h in process, fed by the test through rings_push() and read through rings_consume(). Included after
 * vdec_ctl_fake.h, which has the lock they share. */
#ifndef VDEC_RINGS_FAKE_H
#define VDEC_RINGS_FAKE_H

struct vdec_rings {
	vdec_rings_cfg cfg;
	dh_chan *owner;
	vdec_rec recs[128];
	vdec_desc ring[128];
	uint32_t rel[2];       /* the guest's one pending release: slot, generation */
	unsigned nrecs, head, tail_seen, rel_pending, rel_on_stop, slot_waits; /* rel_on_stop: the release shows up when close() wakes the engine */
	atomic_uint popped, published, consumed; /* records the engine took; descriptors it published, and the guest took */
};

uint64_t vdec_rings_total_bytes(uint32_t ring_bytes, uint32_t slots)
{
	uint64_t n = VDEC_REGION_GRANULE + ring_bytes + 128u * 64u + 8u * 64u + slots;
	return (n + (VDEC_REGION_GRANULE - 1)) & ~(uint64_t)(VDEC_REGION_GRANULE - 1);
}

uint64_t vdec_rings_private_bytes(uint32_t ring_bytes)
{
	return ring_bytes / 2;
}

int32_t vdec_rings_bind(vdec_rings *r, vdec_engine *e)
{
	(void)r, (void)e; /* the fake's engine is poked by the test */
	return DH_OK;
}

void vdec_rings_unbind(vdec_rings *r)
{
	(void)r;
}

int vdec_rings_live_threads(void)
{
	return 0;
}

int32_t vdec_rings_create(const vdec_rings_cfg *cfg, vdec_rings **out)
{
	vdec_rings *r = calloc(1, sizeof *r);
	uint8_t *slots_end = cfg->slots_base + (uint64_t)cfg->slots * cfg->slot_bytes;
	r->cfg = *cfg;
	r->owner = atomic_load(&g_open_ch);
	r->owner->tag[0] = 0xA5;
	memcpy(r->owner->tag + 1, &r->owner, sizeof r->owner);
	memcpy(cfg->ring_base, r->owner->tag, 16);
	memcpy(slots_end - 16, r->owner->tag, 16);
	r->owner->canary[0] = cfg->ring_base;
	r->owner->canary[1] = slots_end - 16;
	LOCKED r->owner->rings = r;
	atomic_fetch_add(&g_rings_live, 1);
	*out = r;
	return DH_OK;
}

void vdec_rings_destroy(vdec_rings *r)
{
	CHECK(!memcmp(r->cfg.ring_base, r->owner->tag, 16), @"the rings are destroyed after their memory is freed"); /* reads it */
	LOCKED r->owner->rings = NULL;
	atomic_fetch_sub(&g_rings_live, 1);
	free(r);
}

int vdec_rings_has_record0(vdec_rings *r) /* stays true once popped: only the session state refuses a second START */
{
	int ok = 0;
	LOCKED ok = r->nrecs && (r->recs[0].flags & VDEC_REC_FORMAT);
	return ok;
}

static void rings_push(vdec_rings *r, uint32_t flags, uint64_t token, CMTime pts, CMTime dts, const void *data, size_t len)
{
	LOCKED {
		CHECK(r->nrecs < 128, @"the fake ring is full");
		r->recs[r->nrecs++] = (vdec_rec){ flags, token, pts, dts, data, len };
		pthread_cond_broadcast(&g_cv);
	}
}

static int io_pop(void *ctx, vdec_rec *rec, int ms)
{
	vdec_rings *r = ctx;
	int ok = 0;
	LOCKED {
		if (r->head == r->nrecs && ms)
			pthread_cond_timedwait_relative_np(&g_cv, &g_m,
			    &(struct timespec){ ms / 1000, ms % 1000 * 1000000L }); /* wake() ends it */
		if ((ok = r->head < r->nrecs)) {
			*rec = r->recs[r->head++];
			atomic_fetch_add(&r->popped, 1);
			pthread_cond_broadcast(&g_cv);
		}
	}
	return ok;
}

/* The deliver thread is about to wait for a free slot: it has read the releases and there are none. */
static void fake_slot_wait(void *ctx)
{
	vdec_rings *r = ctx;
	LOCKED r->slot_waits++;
	wake();
}

static void io_wake(void *ctx)
{
	vdec_rings *r = ctx;
	LOCKED if (r->rel_on_stop)
		r->rel_on_stop = 0, r->rel_pending = 1;
	wake();
}

static int io_publish(void *ctx, const vdec_desc *d)
{
	vdec_rings *r = ctx;
	LOCKED r->ring[atomic_load(&r->published) % 128] = *d;
	atomic_fetch_add(&r->published, 1);
	wake();
	return 1;
}

static uint32_t io_tail(void *ctx) /* descriptors the guest consumed since the last call */
{
	vdec_rings *r = ctx;
	uint32_t t = atomic_load(&r->consumed) - r->tail_seen;
	r->tail_seen += t;
	return t;
}

static int io_pop_release(void *ctx, uint32_t *slot, uint32_t *gen)
{
	vdec_rings *r = ctx;
	int ok = 0;
	LOCKED if ((ok = r->rel_pending)) {
		*slot = r->rel[0];
		*gen = r->rel[1];
		r->rel_pending = 0;
	}
	return ok;
}

static uint8_t *io_slot(void *ctx, uint32_t slot)
{
	vdec_rings *r = ctx;
	return r->cfg.slots_base + (uint64_t)slot * r->cfg.slot_bytes;
}

void vdec_rings_io(vdec_rings *r, vdec_io *io)
{
	*io = (vdec_io){ r, io_pop, io_wake, io_publish, io_tail, io_pop_release, io_slot };
}

/* A release that the guest sends at the very moment the provider starts to close: it is there only from the engine's wake-up on. */
static void rings_release_on_stop(vdec_rings *r, uint32_t slot, uint32_t gen)
{
	LOCKED r->rel[0] = slot, r->rel[1] = gen, r->rel_on_stop = 1;
}

static void rings_release(vdec_rings *r, uint32_t slot, uint32_t gen)
{
	LOCKED r->rel[0] = slot, r->rel[1] = gen, r->rel_pending = 1;
}

/* The guest's side: the next descriptor, which returns its credit. 0 after the timeout. */
static int rings_consume(vdec_rings *r, vdec_desc *d)
{
	if (!wait_for(^int { return atomic_load(&r->published) > atomic_load(&r->consumed); }, WAIT_MS))
		return 0;
	LOCKED *d = r->ring[atomic_load(&r->consumed) % 128];
	atomic_fetch_add(&r->consumed, 1);
	return 1;
}

#endif
