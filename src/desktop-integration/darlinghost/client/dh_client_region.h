// SPDX-License-Identifier: GPL-3.0-only
// dh_client_region: the client's side of a shared region. Internal, hidden. Builds in the native guest library (private libSystem:
// mach_vm_map, mach_vm_deallocate) and in the host archive.
#ifndef DH_CLIENT_REGION_H
#define DH_CLIENT_REGION_H
#include "dh_client_call.h"

// Maps the first `size` bytes of a memory entry received from the provider (a send right, which stays the caller's). size: what the kind
// promised, a multiple of 16 KiB, not 0. prot: DH_MAP_READ or DH_MAP_READ | DH_MAP_WRITE; it is both the current and the maximum protection,
// so a read-only mapping can neither be written nor made writable later. DH_OK: *addr is the mapping. DH_E_INVAL: a bad argument.
// DH_E_PROVIDER: the entry is shorter than size, is no memory entry, or cannot be mapped with prot (a read-only entry asked for write).
DH_HIDDEN int32_t dh_cregion_map(mach_port_t entry, uint32_t size, uint32_t prot, uint64_t *addr);
// Unmaps a mapping made by dh_cregion_map. The entry is not needed for that.
DH_HIDDEN void dh_cregion_unmap(uint64_t addr, uint32_t size);
// Releases the entry right. Mappings stay.
DH_HIDDEN void dh_cregion_release(mach_port_t entry);
#endif
