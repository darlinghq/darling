/* SPDX-License-Identifier: GPL-3.0-only */
/* The narrow interface between the control path (vdec_ctl.m) and the shared-memory rings (T5). Everything is borrowed: the
 * control path allocates the memory and the ports, keeps owning them, and destroys the rings first. The rings are reached by
 * the engine only through the vdec_io below; wake is vdec_io.wake. */
#ifndef VDEC_RINGS_H
#define VDEC_RINGS_H

#include "vdec_engine.h"

#include <mach/mach.h>

typedef struct vdec_rings vdec_rings;

typedef struct {
	uint8_t *ring_base;  /* read-write mapping of the ring entry, zero filled, ring_total bytes */
	uint64_t ring_total; /* exactly vdec_rings_total_bytes(ring_bytes, slots) */
	uint8_t *slots_base; /* slots x slot_bytes, the provider's read-write view of the slot entries */
	uint32_t ring_bytes, slots, slot_bytes;
	mach_port_t bitstream_rx, release_rx; /* receive rights, qlimit 1: the guest rings these */
	mach_port_t space_tx, desc_tx;        /* send rights to the guest's space and descriptor doorbells */
} vdec_rings_cfg;

/* Header, bitstream ring, descriptor ring and release ring, rounded up to the region granule. 0 for sizes the rings refuse. */
uint64_t vdec_rings_total_bytes(uint32_t ring_bytes, uint32_t slots);
/* Writes the ring header into cfg->ring_base. Non-zero (a DH_E_* status) leaves nothing behind. */
int32_t vdec_rings_create(const vdec_rings_cfg *cfg, vdec_rings **out);
/* The engine's view. Valid until vdec_rings_destroy. */
void vdec_rings_io(vdec_rings *r, vdec_io *io);
/* 1 when the first bitstream record is complete and is a FORMAT record. Never blocks. Reads guest-writable memory. */
int vdec_rings_has_record0(vdec_rings *r);
/* Only after the engine is closed. Does not release the memory or the ports. */
void vdec_rings_destroy(vdec_rings *r);

#endif
