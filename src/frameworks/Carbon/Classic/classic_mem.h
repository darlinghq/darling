/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Memory Manager over Darling's (plan task M3s; plan sections 3 and 4.9). Darling's heap is malloc'd handles
   that never move, so a classic zone is a name and a record here:

   - The partition cap. The memory the 68k asks for in the application zone (NewHandle, NewPtr, SetHandleSize) is held to
     the SIZE partition, moved by SetApplLimit. A request beyond what is left fails with memFullErr (-108) in MemErr and
     returns NIL (a failed SetHandleSize leaves the handle alone); Dispose gives the room back. IM lists memFullErr for a
     request that does not fit; Darling's MacMemory reports memSCErr (-116) for a negative size, and we answer -108 for it
     too: a negative size is a huge unsigned one. A handle Carbon made for itself (a resource) is charged when the 68k
     grows it, for the growth over its size at that time, and ReleaseResource credits it back.
   - TheZone. While it is SysZone, allocations are not charged (the system heap is not capped, GUESS C24), and FreeMem,
     MaxMem and CompactMem report the fixed system figure, as the Sys variants of the traps always do.
   - Two zone records, ApplZone and SysZone, in Carbon-allocated zeroed memory. The application record keeps bkLim (the
     zone address plus the cap), zcbFree (the room) and, as HeapEnd, bkLim current; moreMast is set in both; every other field stays zero (GUESS C25).
     The 68k reads ApplicationZone and SystemZone as the globals ApplZone and SysZone (inline code, no trap).

   - 24-bit addressing (classic_addressing.h). The 68K cannot reach a block above 16 MiB, nor read the flags that a master pointer's
     high byte carries from a Carbon handle, so the heap of a 24-bit application is a zone of the classic layer's own (classic_zone.h)
     in one region below 16 MiB, and the Memory Manager traps work on it (classic_mem_init_zone). The partition is then the size of that
     zone, and the Sys variants allocate in it too (GUESS Z5). The other classic layers allocate through classic_mem_seam, so what
     they make (shadow ports, MenuInfo records) is in the zone as well. The traps of a 24-bit application that take a handle of the
     zone and would otherwise reach Carbon's Memory Manager are classic24_* (trap-status.tsv fn24=); a 32-bit application has the zone too when a region below 2 GiB
     is free (classic_launch.c), with master pointers that carry no flag bytes (32-bit mode has none), and Carbon's heap otherwise.

   The functions the generated glue calls (trap-status.tsv fn= hints) have no context argument, so they work on one
   installed classic_mem: a host process runs one classic application. A call with none installed aborts with a message. */
#ifndef CLASSIC_MEM_H
#define CLASSIC_MEM_H

#include <stddef.h>
#include <stdint.h>

#include "classic_blocks.h"
#include "classic_carbon.h"
#include "classic_glue.h"
#include "classic_image.h"
#include "classic_lm.h"
#include "classic_reshandle.h"
#include "classic_zone.h"

#define CLASSIC_MEM_FULL (-108)  /* memFullErr */
#define CLASSIC_ZONE_SIZE 64u    /* a zone record is 52 bytes (IM: Memory, Zone); padded */
/* The Zone fields kept up to date (IM: Memory, Zone). */
#define CLASSIC_ZONE_BKLIM 0
#define CLASSIC_ZONE_ZCBFREE 12
/* moreMast, a word: the master pointers each MoreMasters adds. A program reads it from the record that ApplZone names to work out how often
   it has to call MoreMasters for the master pointers it wants. */
#define CLASSIC_ZONE_MOREMAST 20
/* What FreeMem, MaxMem and CompactMem report for the system zone, and the size its record's bkLim gives it (GUESS C24). */
#define CLASSIC_SYSHEAP_FREE (1024 * 1024)
/* The record heap's own room (classic_mem_record_region): at least this, plus this many displays of 1 bit (GUESS Z8: the windows and dialogs
   of a program that came from the screens of one display or two, as large as the display) */
#define CLASSIC_RECORD_REGION_MIN (1024u * 1024u)
#define CLASSIC_RECORD_REGION_DISPLAYS 3u

/* a region of the record heap, and the one given before it */
struct classic_records {
	struct classic_zone zone;
	struct classic_records *next;
};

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
	struct classic_zone *zone;  /* 24-bit addressing: the zone the 68k's heap is, else NULL (the fields above are for 32-bit addressing) */
	struct classic_zone zone_store;
	uint32_t zone_headroom;  /* the part of the zone's reserve above the partition: SetApplLimit may take it */
	struct classic_reshandles rh;  /* the resource handles of the zone (classic_reshandle.c) */
	struct classic_records *records;  /* the room of the record heap's pointer blocks, outside the partition (classic_mem_record_region); NULL
	                                     until a region is given: the pointer records then come out of the zone */
	int (*more_records)(void *ctx, uint32_t length, uint32_t *address, uint32_t *got);  /* classic_mem_record_source; NULL: there is no more */
	void *more_records_ctx;
};

/* The same, for an application with 24-bit addressing: the heap is the zone at guest address zone_at, of which reserve bytes are mapped
   and the partition's size is the zone (the rest of the reserve is what SetApplLimit can add). The two zone records are blocks of the
   zone. */
enum classic_status classic_mem_init_zone(struct classic_mem *m, const struct classic_carbon *carbon, const struct classic_glue_env *env,
	struct classic_lm *lm, uint32_t partition, uint32_t zone_at, uint32_t reserve, struct classic_error *err);
/* What the other classic layers allocate through: the Carbon seam of the heap, which is carbon itself for a 32-bit application, and for
   a 24-bit one carbon with the allocation entries (new_handle, new_ptr, dispose, set_handle_size, handle_size, h_get_state, h_set_state)
   replaced by the zone's. *out must live as long as the heap. */
void classic_mem_seam(struct classic_mem *m, struct classic_carbon *out);
/* The heap of the records that Darling's frameworks make for a program that dereferences them (windows, ports, pixels, region handles),
   for a 24-bit application: the same memory as its zone. The layout is that of CarbonCore's MemoryRecordHeap (MacRecordHeap.h), which the
   launcher installs with _MemorySetRecordHeap. The zone is not thread safe: the adapter serialises its own calls. Fills *out; a 32-bit
   application has no such heap (returns 0). */
struct classic_record_heap {
	void *ctx;
	void *(*new_ptr)(void *ctx, long size);
	void (*dispose_ptr)(void *ctx, void *p);
	void **(*new_handle)(void *ctx, long size);
	long (*set_handle_size)(void *ctx, void **h, long size);
	void (*dispose_handle)(void *ctx, void **h);
	int (*owns_ptr)(void *ctx, const void *p);
	int (*owns_handle)(void *ctx, void **h);
	long (*handle_size)(void *ctx, void **h);
};
int classic_mem_record_heap(struct classic_mem *m, struct classic_record_heap *out);
/* Gives the record heap room of its own for the blocks it makes with new_ptr (windows, ports, the pixels of window ports), the length bytes at
   guest address at (mapped, below 16 MiB for a 24-bit program). The records are the system's memory, not the application's: on a Mac a window
   is drawn in the screen, which is no part of the application's partition, so they must not use it up. It may be called again with another
   region. Without a region new_ptr takes from the zone. Returns 0 if the region is not usable or the heap is not a zone. */
int classic_mem_record_region(struct classic_mem *m, uint32_t at, uint32_t length);
/* Where the record heap gets another region when its regions are full: more maps at least length bytes that the program can address and returns
   1 with their guest address and their size, or 0 when there are none; only then new_ptr takes from the zone. It is called with the record
   heap's lock held and must not call back into the heap. */
void classic_mem_record_source(struct classic_mem *m, int (*more)(void *ctx, uint32_t length, uint32_t *address, uint32_t *got), void *ctx);
/* The heap the generated glue works on (aborts if none is installed) */
struct classic_mem *classic_mem_installed(void);
/* The same, or NULL where no heap is installed (a PowerPC program's process, whose memory is Carbon's), where the one above aborts */
struct classic_mem *classic_mem_peek(void);
/* Whether the code of a definition procedure ('WDEF', 'CDEF', 'LDEF') must come as a handle of the zone (classic_reshandle.h): 24-bit addressing, or guest
   memory over a base, where a Carbon handle has an 8-byte master pointer that the program cannot read. Without a base a 32-bit program keeps Darling's
   handle. */
static inline int classic_code_from_zone(const struct classic_glue_env *env)
{
	const struct classic_mem *m = env->base != NULL ? classic_mem_peek() : NULL;

	return env->addr_mask != 0 || (m != NULL && m->zone != NULL);
}
/* The bytes of a handle or pointer that the program may dereference: does a guest address belong to the heap (24-bit only) */
int classic_mem_in_zone(const struct classic_mem *m, uint32_t address);
/* The 24-bit application's traps on handles of its zone (classic_zone.h), which would otherwise reach Carbon's Memory Manager. */
void classic24_HLock(void *h);
void classic24_HUnlock(void *h);
int32_t classic24_GetHandleSize(void *h);
int32_t classic24_GetPtrSize(void *p);
void classic24_HSetRBit(void *h);
void classic24_HClrRBit(void *h);
void *classic24_RecoverHandle(void *p);
void classic24_MoveHHi(void *h);
void classic24_ReserveMem(int32_t bytes);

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
/* A function that classic_DisposeHandle tells of the handle before it goes, for a manager that keeps something for a handle of the
   application (the Menu Manager's menus); NULL for none */
void classic_mem_set_dispose_notify(void (*notify)(void *handle));
void classic_DisposePtr(void *p);
void classic_SetHandleSize(void *h, int32_t size);
void classic_ReallocateHandle(void *h, int32_t size);
void classic_EmptyHandle(void *h);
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
/* InitApplZone and SetApplBase (Inside Macintosh volume II, "The Memory Manager") would discard every block of the application zone,
   the running program's among them, so the zone is left as it is. InitApplZone reports noErr; SetApplBase reports noErr for the zone's
   present start and memFullErr for any other (GUESS RM1). */
void classic_InitApplZone(void);
void classic_SetApplBase(void *start);
int32_t classic_FreeMem(void);
int32_t classic_FreeMemSys(void);
int32_t classic_MaxMem(void *grow);  /* grow is the Size the trap returns in A0 */
int32_t classic_MaxMemSys(void *grow);
int32_t classic_CompactMem(int32_t needed);
int32_t classic_CompactMemSys(int32_t needed);
void classic_PurgeMem(int32_t needed);
void classic_PurgeMemSys(int32_t needed);
/* Inside Macintosh: Memory, "Memory Manager": MaxBlock is the largest block that could be allocated without compacting or purging, PurgeSpace
   gives the total free space and the largest contiguous block after a general purge without doing one (D0 total, A0 contig in the traps), HandleZone
   and PtrZone the zone a block is in (NIL with MemError set for a NIL or invalid one), SetPtrSize resizes a nonrelocatable block in place and
   NewEmptyHandle makes a handle with no block. */
int32_t classic_MaxBlock(void);
int32_t classic_MaxBlockSys(void);
void classic_PurgeSpace(int32_t *total, int32_t *contig);
void classic_PurgeSpaceSys(int32_t *total, int32_t *contig);
void *classic_HandleZone(void *h);
void *classic_PtrZone(void *p);
void classic_SetPtrSize(void *p, int32_t size);
void *classic_NewEmptyHandle(void);
/* Temporary memory (Inside Macintosh: Memory, "Temporary Memory"): outside the partition on a Mac. Here the blocks are the system heap's, which
   no partition cap is charged for (in the zone of a 24-bit application they are in the zone, as the Sys allocations are, GUESS TM1). The OSErr of
   each call is in *err as well as in MemError. */
void *classic_TempNewHandle(int32_t size, int16_t *err);
void classic_TempDisposeHandle(void *h, int16_t *err);
void classic_TempHLock(void *h, int16_t *err);
void classic_TempHUnlock(void *h, int16_t *err);
int32_t classic_TempFreeMem(void);
int32_t classic_TempMaxMem(int32_t *grow);
void *classic_TempTopMem(void);
uint32_t classic_StripAddress(uint32_t address);
uint32_t classic_mem_addr_mask(void);
const struct classic_glue_env *classic_mem_env(void);
/* The traps of the Memory Manager Utilities, which have their arguments in registers (Inside Macintosh: Memory, "Memory Manager Utilities"):
   HandToHand (A0 the handle; on return A0 is a new handle with a copy of its bytes), PtrToHand (A0 the pointer, D0 the size; A0 the new
   handle), PtrToXHand (A0 the pointer, A1 a handle that is resized to D0 bytes and receives them), HandAndHand (A0 a handle whose bytes are
   appended to the handle in A1) and PtrAndHand (A0 the pointer, A1 the handle, D0 the size). D0 is the result, which MemError holds too.
   Returns 1 when the name is one of them, 0 when not (the registers are left alone). The heap is the one installed. */
int classic_memutil(const char *name, struct classic_regs *regs);

#endif
