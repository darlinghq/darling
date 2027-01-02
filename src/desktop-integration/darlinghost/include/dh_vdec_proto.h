/* SPDX-License-Identifier: GPL-3.0-only */
/* Wire messages and shared-ring layout of the vdec control channel (ids 1600-1699 requests, replies +100).
 * Included by both the provider (provider/vdec/vdec_proto.h) and the client (client/dh_client_vdec.c). */
#ifndef DH_VDEC_PROTO_H
#define DH_VDEC_PROTO_H

#include "dh_proto.h"

#define DH_MSG_VDEC_CREATE 1600
#define DH_MSG_VDEC_START 1601
#define DH_MSG_VDEC_DESTROY 1602
#define DH_MSG_VDEC_CREATE_REPLY 1700
#define DH_MSG_VDEC_START_REPLY 1701
#define DH_MSG_VDEC_DESTROY_REPLY 1702

/* CREATE_REPLY descriptors, always all present (unused slots are MACH_PORT_NULL): no OOL arrays, so the shape is fixed. */
#define VDEC_RP_BITSTREAM 0 /* send right to the bitstream doorbell */
#define VDEC_RP_RELEASE 1   /* send right to the release doorbell */
#define VDEC_RP_RING 2      /* ring memory entry, read-write */
#define VDEC_RP_SLOT0 3     /* slot memory entries, read-only, one per slot */
#define VDEC_MAX_SLOTS 16u
#define VDEC_REPLY_PORTS (VDEC_RP_SLOT0 + VDEC_MAX_SLOTS)

/* Memory entries and sizes are multiples of the guest's page (arm64 guests use 16 KiB); this is a wire fact, not the host page. */
#define VDEC_REGION_GRANULE (4u * 4096u)
#define VDEC_RING_MIN (64u * 1024u)
#define VDEC_RING_MAX (128u * 1024u * 1024u)
#define VDEC_RING_DEFAULT (8u * 1024u * 1024u)
#define VDEC_SLOTS_MIN 2u
#define VDEC_SLOTS_DEFAULT 8u
#define VDEC_SLOT_MAX (64u * 1024u * 1024u)
#define VDEC_DIM_MAX 8192u

#define VDEC_RING_LINE 128u
#define VDEC_RECORD_EXTRA 40u /* sizeof(dh_vdec_record) - sizeof(uint32_t len) */
#define VDEC_DESC_SIZE 128u
#define VDEC_REL_SIZE 8u

typedef struct {
	uint32_t bs_head, bs_tail, desc_head, desc_tail, rel_head, rel_tail; /* byte offsets of the index words */
	uint32_t bs_off, desc_off, rel_off;                                  /* byte offsets of the data areas */
	uint32_t desc_cap, rel_cap;                                          /* records, powers of two */
	uint64_t total;                                                      /* header and areas, rounded to the region granule */
} dh_vdec_ring_layout_t;

static inline uint32_t dh_vdec_pow2_from(uint32_t n)
{
	uint32_t p = 1;
	while (p < n)
		p <<= 1;
	return p;
}

static inline uint64_t dh_vdec_align_up(uint64_t v, uint64_t a)
{
	return (v + a - 1) / a * a;
}

static inline int32_t dh_vdec_ring_layout(uint32_t ring_bytes, uint32_t slots, dh_vdec_ring_layout_t *l)
{
	if (!l || ring_bytes < VDEC_RING_MIN || ring_bytes > VDEC_RING_MAX || (ring_bytes & (ring_bytes - 1)) ||
	    slots < VDEC_SLOTS_MIN || slots > VDEC_MAX_SLOTS)
		return DH_E_INVAL;
	uint32_t dcap = dh_vdec_pow2_from(4 * slots + 16), rcap = dh_vdec_pow2_from(2 * slots);
	l->bs_head = 0 * VDEC_RING_LINE;
	l->bs_tail = 1 * VDEC_RING_LINE;
	l->desc_head = 2 * VDEC_RING_LINE;
	l->desc_tail = 3 * VDEC_RING_LINE;
	l->rel_head = 4 * VDEC_RING_LINE;
	l->rel_tail = 5 * VDEC_RING_LINE;
	l->bs_off = VDEC_REGION_GRANULE;
	l->desc_off = l->bs_off + ring_bytes;
	l->rel_off = l->desc_off + dcap * VDEC_DESC_SIZE;
	l->desc_cap = dcap;
	l->rel_cap = rcap;
	l->total = dh_vdec_align_up((uint64_t)l->rel_off + (uint64_t)rcap * VDEC_REL_SIZE, VDEC_REGION_GRANULE);
	return DH_OK;
}

#pragma pack(push, 4)
typedef struct {
	mach_msg_header_t h;
	mach_msg_body_t b;
	mach_msg_port_descriptor_t space, desc; /* the guest's space and descriptor doorbells: MAKE_SEND of its receive rights */
	dh_vdec_desc body;
} dh_msg_vdec_create;
typedef struct {
	int32_t status;
	uint32_t handle, ring_bytes, slots, slot_bytes, ring_total_bytes;
} dh_vdec_create_reply_body;
typedef struct {
	mach_msg_header_t h;
	mach_msg_body_t b;
	mach_msg_port_descriptor_t ports[VDEC_REPLY_PORTS];
	dh_vdec_create_reply_body body;
} dh_msg_vdec_create_reply;
typedef struct { mach_msg_header_t h; uint32_t handle; } dh_msg_vdec_start;
typedef struct { mach_msg_header_t h; int32_t status, host_status; } dh_msg_vdec_start_reply;
typedef struct { mach_msg_header_t h; uint32_t handle; } dh_msg_vdec_destroy;
typedef struct { mach_msg_header_t h; int32_t status; } dh_msg_vdec_destroy_reply;
#pragma pack(pop)

/* Sizes exclude the receive trailer. */
DH_STATIC_ASSERT(sizeof(dh_msg_vdec_create) == 80, vdec_create);
DH_STATIC_ASSERT(sizeof(dh_msg_vdec_create_reply) == 280, vdec_create_reply);
DH_STATIC_ASSERT(sizeof(dh_msg_vdec_start) == 28 && sizeof(dh_msg_vdec_destroy) == 28, vdec_handle_msgs);
DH_STATIC_ASSERT(sizeof(dh_msg_vdec_start_reply) == 32 && sizeof(dh_msg_vdec_destroy_reply) == 28, vdec_reply_msgs);
DH_STATIC_ASSERT(sizeof(dh_vdec_record) == 4 + VDEC_RECORD_EXTRA, vdec_rec_extra);
DH_STATIC_ASSERT(sizeof(dh_vdec_frame) <= VDEC_DESC_SIZE, vdec_frame_record);

#endif
