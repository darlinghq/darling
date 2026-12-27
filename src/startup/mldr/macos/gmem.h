/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest memory with 4K page semantics over 16K host pages; rules and hook points in GMEM.md. */
#ifndef MACMLDR_GMEM_H
#define MACMLDR_GMEM_H

#include <stdint.h>
#include "host/ha_page.h"

#define GMEM_PAGE 4096UL
#define GMEM_HOST_PAGE HA_PAGE_SIZE

#define GMEM_PROT_READ  1
#define GMEM_PROT_WRITE 2
#define GMEM_PROT_EXEC  4
#define GMEM_MAP_SHARED  0x0001
#define GMEM_MAP_PRIVATE 0x0002
#define GMEM_MAP_ANON    0x1000

/* negative returns: Darwin errno numbers, GMEM_EWXUNION is outside that space.
 * A call that changes pages (map, unmap, protect, set_strict, host_sync) returns GMEM_EIO when the host failed it after
 * gmem had changed something that it did not put back: the range is then not as before and the caller must not assume so.
 * Every other error means the table and the pages are as before. An unmap that returns GMEM_EIO is done in the table. */
#define GMEM_EIO        (-5)
#define GMEM_ENOMEM     (-12) /* range not mapped (protect, query) */
#define GMEM_EACCES     (-13) /* gmem_check: page denies the access */
#define GMEM_EFAULT     (-14) /* gmem_check: page not mapped */
#define GMEM_EBUSY      (-16) /* gmem_init twice */
#define GMEM_EEXIST     (-17) /* map overlaps a mapped page */
#define GMEM_EINVAL     (-22) /* bad prot/flags/alignment/length/offset */
#define GMEM_ERANGE     (-34) /* outside the window */
#define GMEM_EADDRNOTAVAIL (-49) /* host would not give the window at its base */
#define GMEM_EOVERFLOW  (-84) /* addr+len wraps */
#define GMEM_EWXUNION   (-1000) /* union of 4K pages would make a host page W+X */

long gmem_init(uint64_t base, uint64_t size);  /* 16K-aligned; 0 or -errno */
long gmem_fini(void);                          /* releases the window; for tests and teardown */
long gmem_map(uint64_t addr, uint64_t len, unsigned prot, unsigned flags, long fd, long off); /* addr or -errno */
long gmem_unmap(uint64_t addr, uint64_t len);  /* holes are fine */
long gmem_protect(uint64_t addr, uint64_t len, unsigned prot);
long gmem_query(uint64_t addr);                /* prot of the 4K page containing addr, or -errno */
long gmem_check(uint64_t addr, uint64_t len, unsigned access); /* 0 if every byte allows `access` */
long gmem_set_strict(int on);                  /* intersection host prot when mixed 4K pages exist; 0 or -errno */
long gmem_host_prot(uint64_t addr, unsigned *u_out, unsigned *i_out); /* union and intersection of containing 16K page */
/* Threads: every call below takes one async-signal-safe lock. A thread that faults inside gmem and re-enters exits 70. */
/* Raise (1) or lower (0) the host pages of a range. Raises count per host page: the first sets the union, the last lower
 * the intersection, and a raised page stays host-accessible across an unmap. A failed raise counts nothing. */
long gmem_host_sync(uint64_t addr, uint64_t len, int use_union);
long gmem_pin(uint64_t addr, uint64_t len, unsigned access); /* gmem_check plus raise; 0 or GMEM_EFAULT */
void gmem_unpin(uint64_t addr, uint64_t len);                /* only after a successful pin */
/* A count of the changes to the table or the protection of addr's host page, 0 outside the window. It is 32 bits wide and
 * wraps: a reader that compares two values is wrong only after exactly a multiple of 2^32 changes to that one page. */
uint64_t gmem_changes(uint64_t addr);

#endif
