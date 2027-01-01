/* SPDX-License-Identifier: GPL-3.0-only */
/* The deliver thread: queue nodes become slot copies and descriptors. It owns the slot table. */

#include "vdec_engine_priv.h"

#include <string.h>

void vdec_deliver_service(vdec_engine *e)
{
	uint32_t t = e->io.tail_advanced(e->io.ctx);
	if (t) {
		atomic_fetch_sub(&e->inflight, t);
		dispatch_semaphore_signal(e->credit_sem);
	}
	uint32_t slot, gen;
	while (e->io.pop_release(e->io.ctx, &slot, &gen)) {
		if (slot < e->cfg.slots && e->held[slot] && e->gen[slot] == gen)
			e->held[slot] = 0;
		else
			atomic_fetch_add(&e->bad_release, 1);
	}
}

static void idle(vdec_engine *e, int ms)
{
	dispatch_semaphore_wait(e->deliver_sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)ms * NSEC_PER_MSEC));
}

static int publish_wait(vdec_engine *e, const vdec_desc *d)
{
	while (!e->io.publish(e->io.ctx, d)) {
		if (atomic_load(&e->stop))
			return 0;
		vdec_deliver_service(e);
		idle(e, 100);
	}
	atomic_fetch_add(&e->published, 1);
	return 1;
}

static size_t align64(size_t v)
{
	return (v + 63) & ~(size_t)63;
}

/* Copies the planes row by row at a 64-byte bytesPerRow; 0 when they do not fit. */
static int fill_frame(vdec_engine *e, node *n, uint8_t *slot, vdec_desc *d)
{
	CVPixelBufferRef pb = n->pb;
	int bgra = e->cfg.fmt == VDEC_OUT_BGRA;
	size_t w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb), off = 0;
	d->w = (uint32_t)w;
	d->h = (uint32_t)h;
	d->pixel_format = vdec_fmt_pixel_type(e->cfg.fmt);
	d->full_range = e->cfg.fmt == VDEC_OUT_420F;
	d->n_planes = bgra ? 1 : 2;
	uint8_t c[3];
	vdec_fmt_cicp(pb, c);
	for (int i = 0; i < 3; i++)
		d->cicp[i] = c[i];
	if (CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
		return 0;
	int ok = 1;
	for (uint32_t p = 0; ok && p < d->n_planes; p++) {
		size_t row = bgra ? w * 4 : p ? ((w + 1) / 2) * 2 : w, rows = bgra || !p ? h : (h + 1) / 2;
		size_t sbpr = bgra ? CVPixelBufferGetBytesPerRow(pb) : CVPixelBufferGetBytesPerRowOfPlane(pb, p);
		const uint8_t *src = bgra ? CVPixelBufferGetBaseAddress(pb) : CVPixelBufferGetBaseAddressOfPlane(pb, p);
		size_t bpr = align64(row);
		if (sbpr < row || off + bpr * rows > e->cfg.slot_bytes) {
			ok = 0;
			break;
		}
		for (size_t y = 0; y < rows; y++)
#if __has_feature(thread_sanitizer)
			/* TSan (this Xcode) misses memcpy, memset and struct assignment, so a slot reused too early would go unreported:
			 * copy bytewise. */
			for (size_t x = 0; x < row; x++)
				((volatile uint8_t *)slot)[off + y * bpr + x] = src[y * sbpr + x];
#else
			memcpy(slot + off + y * bpr, src + y * sbpr, row);
#endif
		d->plane_offset[p] = (uint32_t)off;
		d->plane_bpr[p] = (uint32_t)bpr;
		d->plane_height[p] = (uint32_t)rows;
		off += bpr * rows;
	}
	CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
	return ok;
}

#ifdef DH_TEST_HOOKS
void (*vdec_engine_test_slot_wait)(void *ctx);
#endif

static int take_slot(vdec_engine *e, uint32_t *slot)
{
	for (;;) {
		vdec_deliver_service(e);
		for (uint32_t i = 0; i < e->cfg.slots; i++)
			if (!e->held[i]) {
				*slot = i;
				return 1;
			}
		if (atomic_load(&e->stop))
			return 0;
#ifdef DH_TEST_HOOKS
		if (vdec_engine_test_slot_wait)
			vdec_engine_test_slot_wait(e->io.ctx);
#endif
		idle(e, 100);
	}
}

static void deliver_node(vdec_engine *e, node *n)
{
	vdec_desc d;
	memset(&d, 0, sizeof d);
	d.kind = n->kind;
	d.flags = n->flags & VDEC_REC_KEYFRAME ? VDEC_FF_KEYFRAME : 0;
	d.status = n->status;
	d.host_status = n->host_status;
	d.token = n->token;
	d.pts = n->pts;
	if (n->flags & VDEC_NODE_TERMINAL)
		d.flags |= VDEC_FF_TERMINAL;
	if (n->kind == VDEC_FRAME_DROPPED)
		d.flags |= VDEC_FF_DROPPED;
	uint32_t slot = 0;
	int framed = n->pb != NULL;
	if (framed) {
		if (!take_slot(e, &slot))
			return;
		if (fill_frame(e, n, e->io.slot_base(e->io.ctx, slot), &d)) {
			d.slot = slot;
			d.gen = e->gen[slot] + 1;
		} else {
			d.kind = VDEC_FRAME_DROPPED;
			d.flags |= VDEC_FF_DROPPED;
			d.status = VDEC_E_UNSUPPORTED;
			framed = 0;
		}
		CFRelease(n->pb);
		n->pb = NULL;
	}
	if (publish_wait(e, &d) && framed) {
		e->gen[slot] = d.gen;
		e->held[slot] = 1;
	}
}

void *vdec_deliver_main(void *arg)
{
	vdec_engine *e = arg;
	node n;
	while (!atomic_load(&e->stop)) {
		vdec_deliver_service(e);
		if (!vdec_pop_node(e, &n)) {
			idle(e, 20);
			continue;
		}
		deliver_node(e, &n);
		if (n.pb)
			CFRelease(n.pb);
	}
	atomic_fetch_sub(&vdec_g_threads, 1);
	return NULL;
}

