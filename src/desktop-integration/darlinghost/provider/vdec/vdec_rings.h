/* SPDX-License-Identifier: GPL-3.0-only */
/* The narrow interface between the control path (vdec_ctl.m) and the shared-memory rings (T5). Everything is borrowed: the
 * control path allocates the memory and the ports, keeps owning them, and destroys the rings first. The rings are reached by
 * the engine only through the vdec_io below; wake is vdec_io.wake. */
#ifndef VDEC_RINGS_H
#define VDEC_RINGS_H

#include "dh_pbell.h"
#include "vdec_engine.h"

#include <mach/mach.h>

typedef struct vdec_rings vdec_rings;

typedef struct {
	uint8_t *ring_base;  /* read-write mapping of the ring entry, zero filled, ring_total bytes */
	uint64_t ring_total; /* exactly vdec_rings_total_bytes(ring_bytes, slots) */
	uint8_t *slots_base; /* slots x slot_bytes, the provider's read-write view of the slot entries */
	uint32_t ring_bytes, slots, slot_bytes;
	dh_pbell bitstream, release; /* the doorbells the guest rings (copies: the control path keeps them open until the rings are gone) */
	mach_port_t space_tx, desc_tx; /* send rights to the guest's space and descriptor doorbells; may be the same name. Borrowed */
} vdec_rings_cfg;

/* Where everything lies in the ring entry. The 16 KiB header holds the six index words, each on its own 128-byte line; the three data
 * areas follow it, each starting on a line. Bitstream: a byte ring of ring_bytes with 40 extra bytes per record (a dh_vdec_record
 * without its length). Descriptors: records of 128 bytes holding a dh_vdec_frame, zero padded. Release: records of 8 bytes, {slot,
 * generation}; the generation is the count of times the provider has handed the slot out, which the guest can count too. */
typedef struct {
	uint32_t bs_head, bs_tail, desc_head, desc_tail, rel_head, rel_tail; /* byte offsets of the index words */
	uint32_t bs_off, desc_off, rel_off;                                  /* byte offsets of the data areas */
	uint32_t desc_cap, rel_cap;                                          /* records, powers of two */
	uint64_t total;                                                      /* header and areas, rounded to the region granule */
} vdec_ring_layout;
/* 0, or DH_E_INVAL for sizes the rings refuse (ring_bytes not a power of two in 64 KiB to 128 MiB, slots not in 2 to 16). */
int32_t vdec_rings_layout(uint32_t ring_bytes, uint32_t slots, vdec_ring_layout *l);
/* l->total, or 0 for sizes the rings refuse. */
uint64_t vdec_rings_total_bytes(uint32_t ring_bytes, uint32_t slots);
/* Bytes of private memory the rings hold for the guest's largest record: charge them with dh_chan_reserve. */
uint64_t vdec_rings_private_bytes(uint32_t ring_bytes);
/* Sets up the three rings over cfg's memory, which is zero; nothing is written into it. Allocates the private payload buffer.
 * Non-zero (a DH_E_* status) leaves nothing behind. */
int32_t vdec_rings_create(const vdec_rings_cfg *cfg, vdec_rings **out);
/* The engine's view. Valid until vdec_rings_destroy. The engine has no frame durations, so the descriptors carry 0 in dur_lo and dur_hi,
 * which means unknown; the duration of a record is not passed on. A record with a flag the engine does not know is answered with a
 * DROPPED descriptor of its own (DH_E_INVAL) and the stream goes on. */
void vdec_rings_io(vdec_rings *r, vdec_io *io);
/* Starts the thread that waits on the release doorbell and pokes the engine (a doorbell tells the engine that the guest consumed a
 * descriptor or released a slot). DH_E_PROVIDER if the thread cannot be made. Call once after vdec_engine_create succeeded. */
int32_t vdec_rings_bind(vdec_rings *r, vdec_engine *e);
/* Bell threads that are running (the engine counts its own): for the statistics, so that a thread left behind shows. */
int vdec_rings_live_threads(void);
/* Stops and joins that thread. Call before vdec_engine_close, which frees what the thread pokes. Safe without a bind. */
void vdec_rings_unbind(vdec_rings *r);
/* 1 when the first bitstream record is complete and is a FORMAT record. Never blocks. Reads guest-writable memory. */
int vdec_rings_has_record0(vdec_rings *r);
/* Only after the engine is closed and the rings are unbound. Does not release the memory or the ports: the doorbells are closed
 * after this returns, the memory after that. */
void vdec_rings_destroy(vdec_rings *r);

#ifdef DH_TEST_HOOKS
/* Runs fn(arg) inside pop, between the peek of a record and the read of its payload: the moment a guest can change the ring. */
void vdec_rings_test_after_peek(void (*fn)(void *), void *arg);
/* Wait slices of pop that ended by timeout while time was left (a slice that ends a wait is not one). The rings the guest broke, as
 * bits 1 (bitstream), 2 (descriptors) and 4 (release). For the wake-up and validator tests. */
unsigned vdec_rings_test_expired(vdec_rings *r);
int vdec_rings_test_poisoned(vdec_rings *r);
#endif

#endif
