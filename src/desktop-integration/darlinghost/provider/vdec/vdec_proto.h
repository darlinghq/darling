/* SPDX-License-Identifier: GPL-3.0-only */
/* Wire messages of the vdec control channel (ids 1600-1699 requests, replies +100) and the limits the provider enforces on
 * CREATE. Included by vdec_ctl.m and by the host tests; the client has its own copy of the layouts, checked against these sizes. */
#ifndef VDEC_PROTO_H
#define VDEC_PROTO_H

#include "dh_proto.h"
#include "vdec_engine.h"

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

/* The engine reports its frame flags in its own names; the wire carries them unchanged. */
DH_STATIC_ASSERT(VDEC_FF_DROPPED == DH_VFF_DROPPED && VDEC_FF_KEYFRAME == DH_VFF_KEYFRAME && VDEC_FF_TERMINAL == DH_VFF_TERMINAL, vdec_ff);

static const dh_msg_schema vdec_schema[] = {
	{ DH_MSG_VDEC_CREATE, DH_PORT_CONNECTION, sizeof(dh_msg_vdec_create), 1, 2 },
	{ DH_MSG_VDEC_START, DH_PORT_CONNECTION, sizeof(dh_msg_vdec_start), 0, 0 },
	{ DH_MSG_VDEC_DESTROY, DH_PORT_CONNECTION, sizeof(dh_msg_vdec_destroy), 0, 0 },
	{ DH_MSG_VDEC_CREATE_REPLY, DH_PORT_REPLY, sizeof(dh_msg_vdec_create_reply), 1, VDEC_REPLY_PORTS },
	{ DH_MSG_VDEC_START_REPLY, DH_PORT_REPLY, sizeof(dh_msg_vdec_start_reply), 0, 0 },
	{ DH_MSG_VDEC_DESTROY_REPLY, DH_PORT_REPLY, sizeof(dh_msg_vdec_destroy_reply), 0, 0 },
};

#endif
