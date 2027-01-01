// SPDX-License-Identifier: GPL-3.0-only
// region_kind: wire format of the test channel kind of region.sh: regions, two doorbells each way and an echo thread over two rings. Only in the test build
// of the provider (-DDH_TEST_KIND), never in a shipped one.
#ifndef DH_REGION_KIND_H
#define DH_REGION_KIND_H
#include "dh_proto.h"

enum { RK_BASE = 9400, RK_OPEN = 0, RK_CTL = 1, RK_DESTROY = 2 }; // request id = base + RK_*
enum { RK_SHORT = 1, RK_PROBE = 2 };     // open flags: the entry is one unit shorter than promised; no region, no threads (only RK_STATS is of use)
enum { RK_WRITE = 1, RK_READ, RK_RING, RK_STATS, RK_DISC }; // RK_CTL ops. DISC: dh_chan_disconnect(ch, a). WRITE: byte b at offset a. READ: byte at a in w[0]. RING: client bell a. STATS: w[0..3] = memory entries, user references, live region channels, virtual MiB of the provider
enum { RK_REC = 8 };                      // ring record: one uint64

#pragma pack(push, 4)
// Request rights: the client's two doorbells (send rights). Reply rights: the region's entry (read-write), a read-only entry of all of it, the provider's two doorbells.
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t d[2]; struct { uint32_t size_lo, size_hi, flags, ring_off, ring_cap; } body; } rk_open;
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t d[4]; struct { int32_t status; uint32_t handle, size; } body; } rk_open_rep;
typedef struct { mach_msg_header_t h; struct { uint32_t handle, op, a, b; } body; } rk_ctl;
typedef struct { mach_msg_header_t h; struct { int32_t status; uint32_t w[4]; } body; } rk_ctl_rep;
typedef struct { mach_msg_header_t h; uint32_t handle; } rk_destroy;
typedef struct { mach_msg_header_t h; int32_t status; } rk_destroy_rep;
#pragma pack(pop)

#define RK_ROWS { \
	{ RK_BASE + RK_OPEN, DH_PORT_CONNECTION, sizeof(rk_open), 1, 2 }, { RK_BASE + RK_OPEN + 100, DH_PORT_REPLY, sizeof(rk_open_rep), 1, 4 }, \
	{ RK_BASE + RK_CTL, DH_PORT_CONNECTION, sizeof(rk_ctl), 0, 0 }, { RK_BASE + RK_CTL + 100, DH_PORT_REPLY, sizeof(rk_ctl_rep), 0, 0 }, \
	{ RK_BASE + RK_DESTROY, DH_PORT_CONNECTION, sizeof(rk_destroy), 0, 0 }, { RK_BASE + RK_DESTROY + 100, DH_PORT_REPLY, sizeof(rk_destroy_rep), 0, 0 } }

// The two rings of an echo channel inside the region, for the client and the provider alike. From ring_off: client to provider, then provider to
// client, each with a head line, a tail line and cap records. The second starts 128 bytes behind the first one's end, so neither is aligned to a line.
static inline uint32_t rk_ring_bytes(uint32_t cap) { return 256 + cap * RK_REC; }
static inline uint32_t rk_ring2_off(uint32_t off, uint32_t cap) { return off + rk_ring_bytes(cap) + 128; }
static inline uint32_t rk_rings_end(uint32_t off, uint32_t cap) { return rk_ring2_off(off, cap) + rk_ring_bytes(cap); }
#endif
