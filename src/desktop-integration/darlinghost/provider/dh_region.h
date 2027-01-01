// SPDX-License-Identifier: GPL-3.0-only
// dh_region: shared memory regions of the provider (darlinghost.h, dh_map). Internal. A region is a named memory entry made as such
// (mach_make_memory_entry_64 with MAP_MEM_NAMED_CREATE, read and write), then mapped. Never make an entry over memory from mach_vm_allocate:
// above 128 MiB the kernel returns it SHORT. The returned size is always compared with the requested one. The memory is zero.
//
// Guest-writable memory. A region is ONE memory object, and a guest that holds a writable entry of it can change the cache mode of the WHOLE
// object, also of the part a read-only entry shows (tests/region.sh, hostile-guest/slices.c). So a read-only entry protects only if the guest gets
// no writable entry of the SAME region: keep what a guest may read and what it may write in separate regions. Nothing in dh_region enforces it.
// Every provider access to memory a guest can write: dh_shared.h only (no memcpy, no atomic read-modify-write, no Apple framework on it).
//
// Threads. Create, readonly and sub_readonly: the control queue, from open() or control(). Destroy: any thread. Byte accounting stays
// with the kind: it calls dh_chan_reserve(ch, dh_region_round(bytes)) first, and creates the region only if that was DH_OK.
#ifndef DH_REGION_H
#define DH_REGION_H
#include <mach/mach.h>
#include "darlinghost.h"

#define DH_REGION_UNIT (16u << 10)       /* the protocol's unit, the same on every host */
#define DH_REGION_MAX 0xFFFFC000u        /* largest region: dh_map reports its length as uint32 */

typedef struct dh_region {
	mach_port_t entry; /* a send right to the memory entry; the reply may carry it with COPY_SEND (the client maps it with the expected size) */
	void *addr;        /* the provider's own read/write mapping */
	uint32_t size;     /* rounded */
} dh_region;

// bytes rounded up to a multiple of DH_REGION_UNIT; 0 if bytes is 0 or the result would exceed DH_REGION_MAX (no wrap).
uint32_t dh_region_round(uint64_t bytes);

// Creates and maps a region of dh_region_round(bytes) bytes. DH_E_INVAL: round gives 0. DH_E_PROVIDER: the kernel refused, returned a
// different size, or the mapping failed; then no right and no mapping survive and *r is all zero.
int32_t dh_region_create(dh_region *r, uint64_t bytes);

// A NEW read-only entry for [off, off + n) of the region, for a client that may only read: a send right the caller owns (send it with MOVE_SEND
// or release it with mach_port_deallocate). off and n are multiples of DH_REGION_UNIT, n not 0, inside the region: DH_E_INVAL otherwise. The granted
// size must equal n, else DH_E_PROVIDER. *ro is MACH_PORT_NULL after an error. The client cannot map it writable, and cannot map memory outside
// the slice: a map of more than n bytes fails. off 0 and n == r->size gives the whole region.
int32_t dh_region_sub_readonly(const dh_region *r, uint32_t off, uint32_t n, mach_port_t *ro);

// Unmaps, releases the entry right. Accepts a region that is all zero or already destroyed (so one failure path can call it). The client's
// mappings stay valid: they keep the memory alive.
void dh_region_destroy(dh_region *r);
#endif
