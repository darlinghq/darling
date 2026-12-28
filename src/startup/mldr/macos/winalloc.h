/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest window allocator for the macOS hosts: an owner-tagged interval set over one guest address area, first fit.
 * Unit is GMEM_PAGE; each call has its own alignment (GMEM_HOST_PAGE for shared maps). No malloc after init, so the
 * hosts may call it on the guest mmap path.
 *
 * Locking (rule A3): every win_* call except win_capacity must be made with win_lock held by the calling thread, and
 * a call that is paired with a gmem_map/gmem_unmap or a rollback win_free is one unit: take the lock before the
 * win_alloc and release it after the gmem result is known, so no other thread sees the half-done state. A call
 * without the lock prints a message and aborts, in release builds too.
 * Lock order: win_lock, then gmem's lock (a leaf, also taken under FEX's invalidation mutex, which FEX holds while it
 * compiles). So never call into the emulator (guest_sys_invalidate included) with win_lock or gmem's lock held, and
 * never take win_lock in a callback FEX makes while compiling (QueryGuestExecutableRange, NeedsCodeValidation,
 * CanReadGuestCode, GuardedCodeViews): those use only gmem_query, gmem_check, gmem_host_prot and gmem_host_sync. gmem
 * calls under win_lock are fine: none of them calls back into guest_sys or waits for another guest thread.
 *
 * Owners: any nonzero uint32 tag. WIN_OWNER_GUEST is the guest's mmap; the bridge gives every record its own tag
 * (WIN_OWNER_BRIDGE_BASE + record id), so a stale win_free by a record that lost its range to the guest and whose
 * address was since reused cannot take the new owner's pages. The bridge learns of losses lazily via win_owner_at. */
#ifndef MACMLDR_HOSTLIB_WINALLOC_H
#define MACMLDR_HOSTLIB_WINALLOC_H

#include <stddef.h>
#include <stdint.h>

/* Used ranges are stored, free space is their complement. 4096 entries is far above what a guest keeps live (a
 * process with a few hundred mappings, adjacent same-owner ranges merge into one entry) and costs 96 KiB of static
 * storage (24 bytes per range) plus the same again for the edit scratch. */
#ifndef WIN_MAX_RANGES
#define WIN_MAX_RANGES 4096
#endif

#define WIN_OWNER_ANY   0u /* win_free filter only; never a valid tag */
#define WIN_OWNER_GUEST 1u /* guest mmap */
#define WIN_OWNER_BRIDGE_BASE 0x10000u /* bridge copy buffers (dh_map): base plus a per-record id */

/* negative returns, Darwin errno numbers except the table error, which has no errno so it is never mistaken for one */
#define WIN_ENOMEM (-12)
#define WIN_EINVAL (-22)
#define WIN_ETABLE (-1000) /* the range table is full; nothing was changed */

void win_lock(void);
void win_unlock(void);

/* area_lo and area_hi must be multiples of GMEM_PAGE with lo < hi. Forgets every range. */
int win_init(uint64_t area_lo, uint64_t area_hi);

/* First fit of len bytes (rounded up to GMEM_PAGE) at a multiple of align (power of two, 0 means GMEM_PAGE). */
int win_alloc(uint64_t len, uint64_t align, uint32_t owner, uint64_t *out);

/* MAP_FIXED: the part of [addr, addr+len) inside the area becomes owner's, whoever held it before (clamped like
 * win_free, so a range straddling the area edge is not an error). addr must be page aligned. */
int win_reserve(uint64_t addr, uint64_t len, uint32_t owner);

/* Idempotent: frees the parts of [addr, addr+len) clamped to the area that are tagged owner (any tag for
 * WIN_OWNER_ANY), splitting ranges as needed; free space and other owners are left alone. addr must be page aligned. */
int win_free(uint64_t addr, uint64_t len, uint32_t owner_or_any);

/* Owner of the page containing addr, 0 if it is free or outside the area. */
uint32_t win_owner_at(uint64_t addr);

/* 1 only if one range tagged tag covers all of [addr, addr+len): the bridge's lazy check that a record's range is
 * still wholly its own (a guest MAP_FIXED over part of it makes this 0). */
int win_owned(uint64_t addr, uint64_t len, uint32_t tag);

/* Introspection for tests: used-range count after coalescing (needs the lock), and the capacity. */
size_t win_nranges(void);
size_t win_capacity(void);

#endif
