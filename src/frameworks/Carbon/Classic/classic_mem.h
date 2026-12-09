/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Memory Manager over Darling's (plan task M3s; plan sections 3 and 4.9). Darling's heap is malloc'd handles
   that never move, so a classic zone is a name and a record here:

   - The partition cap. The memory the 68k asks for in the application zone (NewHandle, NewPtr, SetHandleSize) is held to
     the SIZE partition, moved by SetApplLimit. A request beyond what is left fails with memFullErr (-108) in MemErr and
     returns NIL (a failed SetHandleSize leaves the handle alone); Dispose gives the room back. IM lists memFullErr for a
     request that does not fit; Darling's MacMemory reports memSCErr (-117) for a negative size, and we answer -108 for it
     too: a negative size is a huge unsigned one. A handle Carbon made for itself (a resource) is charged when the 68k
     grows it, for the growth over its size at that time, and ReleaseResource credits it back.
   - TheZone. While it is SysZone, allocations are not charged (the system heap is not capped, GUESS C24), and FreeMem,
     MaxMem and CompactMem report the fixed system figure, as the Sys variants of the traps always do.
   - Two zone records, ApplZone and SysZone, in Carbon-allocated zeroed memory. The application record keeps bkLim (the
     zone address plus the cap), zcbFree (the room) and, as HeapEnd, bkLim current; every other field stays zero (GUESS C25).
     The 68k reads ApplicationZone and SystemZone as the globals ApplZone and SysZone (inline code, no trap).

   The functions the generated glue calls (trap-status.tsv fn= hints) have no context argument, so they work on one
   installed classic_mem: a host process runs one classic application. A call with none installed aborts with a message. */
#ifndef CLASSIC_MEM_H
#define CLASSIC_MEM_H

#include <stddef.h>
#include <stdint.h>

#include "classic_blocks.h"
#include "classic_carbon.h"
#include "classic_glue.h"
#include "classic_lm.h"

#define CLASSIC_MEM_FULL (-108)  /* memFullErr */
#define CLASSIC_ZONE_SIZE 64u    /* a zone record is 52 bytes (IM: Memory, Zone); padded */
/* The Zone fields kept up to date (IM: Memory, Zone). */
#define CLASSIC_ZONE_BKLIM 0
#define CLASSIC_ZONE_ZCBFREE 12
/* What FreeMem, MaxMem and CompactMem report for the system zone, and the size its record's bkLim gives it (GUESS C24). */
#define CLASSIC_SYSHEAP_FREE (1024 * 1024)

struct classic_mem {
	const struct classic_carbon *carbon;
	const struct classic_glue_env *env;
	struct classic_lm *lm;
	uint32_t partition;    /* the SIZE partition */
	uint32_t appl_limit0;  /* ApplLimit when the heap was built: SetApplLimit moves the cap by the difference */
	uint32_t limit, used;  /* the cap, and what the application zone holds against it */
	uint32_t the_zone;     /* a guest address */
	uint8_t *app_zone, *sys_zone;  /* the zone records */
	struct classic_blocks blocks;
	void **purgeable;  /* the handles the 68k marked purgeable with HPurge (the purgeable bit of a handle), a set kept in a plain array */
	size_t npurgeable, cappurgeable;
};

/* Allocates the two zone records, points ApplZone, SysZone and TheZone at them, takes ApplLimit as it stands in low memory
   as the one the partition belongs to. */
enum classic_status classic_mem_init(struct classic_mem *m, const struct classic_carbon *carbon, const struct classic_glue_env *env,
	struct classic_lm *lm, uint32_t partition, struct classic_error *err);
/* Makes m the heap the functions below work on (NULL uninstalls). */
void classic_mem_install(struct classic_mem *m);
/* Frees the zone records and the table (the blocks the 68k still holds stay Carbon's). A zeroed m is fine. */
void classic_mem_free(struct classic_mem *m);

/* The functions the generated glue calls. Host pointers and host-endian results, as Darling's own functions take them. */
void *classic_NewHandle(int32_t size);
void *classic_NewHandleClear(int32_t size);
void *classic_NewHandleSys(int32_t size);
void *classic_NewHandleSysClear(int32_t size);
void *classic_NewPtr(int32_t size);
void *classic_NewPtrClear(int32_t size);
void *classic_NewPtrSys(int32_t size);
void *classic_NewPtrSysClear(int32_t size);
void classic_DisposeHandle(void *h);
void classic_DisposePtr(void *p);
void classic_SetHandleSize(void *h, int32_t size);
void classic_ReleaseResource(void *h);
/* The handle's attribute flags of the 68k's Memory Manager (Inside Macintosh: Memory, Memory Manager, "Setting the Properties of Relocatable
   Blocks"): bit 7 locked, bit 6 purgeable, bit 5 resource. HPurge and HNoPurge keep the purgeable bit here whatever the addressing mode (the
   Carbon Memory Manager of this system does not keep it); the lock and resource bits are CarbonCore's. A nil handle or one with a NIL master
   pointer gives nilHandleErr. GUESS MM1. */
void classic_HPurge(void *h);
void classic_HNoPurge(void *h);
int8_t classic_HGetState(void *h);
void classic_HSetState(void *h, int8_t state);
void *classic_GetZone(void);
void classic_SetZone(void *zone);
void classic_MaxApplZone(void);
void classic_SetApplLimit(void *limit);
void classic_MoreMasters(void);
int32_t classic_FreeMem(void);
int32_t classic_FreeMemSys(void);
int32_t classic_MaxMem(void *grow);  /* grow is the Size the trap returns in A0 */
int32_t classic_MaxMemSys(void *grow);
int32_t classic_CompactMem(int32_t needed);
int32_t classic_CompactMemSys(int32_t needed);
void classic_PurgeMem(int32_t needed);
void classic_PurgeMemSys(int32_t needed);
uint32_t classic_StripAddress(uint32_t address);

#endif
