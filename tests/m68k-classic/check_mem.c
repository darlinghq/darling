/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Memory Manager over a mock Carbon (plan task M3s): the SIZE partition caps NewHandle, NewPtr and
   SetHandleSize with memFullErr, Dispose gives the room back, the zone and report shims, and StripAddress, all through the
   generated glue on hand-built register blocks. */
#include "mem_test.h"

static struct thread trap(uint16_t word, uint32_t d0, uint32_t a0)
{
	struct thread t;

	thread_init(&t);
	cg_set_d(&t.r, 0, d0);
	cg_set_a(&t.r, 0, a0);
	thread_call(&t);
	CHECK("a glue serves the trap word", run_trap(&t, word) != NULL);
	CHECK("RTS", pc_of(&t) == RET_ADDR && cg_a(&t.r, 7) == t.sp + 4);
	return t;
}

#define ERR(t) ((int32_t)cg_d(&(t).r, 0))

int main(void)
{
	struct thread t;
	uint32_t h1, h2, h3, p1;
	uint32_t app, sys, hs, hf, used, many[300];
	int i;

	fixture();
	{
		struct classic_mem scratch;
		struct classic_error err;

		classic_LMSetApplLimit(&lm, 0);
		CHECK("a heap built before ApplLimit is set is refused", classic_mem_init(&scratch, &mock_carbon, &env, &lm, PARTITION, &err) == CLASSIC_ERR_ARG
			&& strstr(err.message, "classic_lowmem_init"));
		classic_LMSetApplLimit(&lm, APPL_LIMIT0);
		CHECK("a partition that overflows signed Size or 32-bit bkLim is refused",
			classic_mem_init(&scratch, &mock_carbon, &env, &lm, 0x80000000u, &err) == CLASSIC_ERR_ARG);
	}
	/* A request within the partition succeeds and is charged */
	t = trap(0xA122, PARTITION / 2, 0);
	h1 = cg_a(&t.r, 0);
	CHECK("NewHandle within the partition returns a handle", h1 != 0 && ERR(t) == 0);
	CHECK("NewHandle is charged", mem.used == PARTITION / 2);
	t = trap(0xA122, PARTITION / 2 + 1, 0);
	CHECK("NewHandle beyond the partition fails with memFullErr", ERR(t) == -108 && cg_a(&t.r, 0) == 0);
	CHECK("a refused request is not charged and Carbon was not asked", mem.used == PARTITION / 2 && carbon_state.new_calls == 1);
	t = trap(0xA122, 0x80000000u, 0);
	CHECK("a negative size is refused too", ERR(t) == -108 && cg_a(&t.r, 0) == 0);
	t = trap(0xA122, PARTITION / 2, 0);
	h2 = cg_a(&t.r, 0);
	CHECK("the exact remainder fits", h2 != 0 && mem.used == PARTITION);
	t = trap(0xA11E, 1, 0);
	CHECK("NewPtr on a full partition fails", ERR(t) == -108 && cg_a(&t.r, 0) == 0);
	t = trap(0xA023, 0, h1);
	CHECK("DisposeHandle reaches Carbon and returns the room", carbon_state.dispose_calls == 1 && mem.used == PARTITION / 2);
	t = trap(0xA11E, PARTITION / 4, 0);
	p1 = cg_a(&t.r, 0);
	CHECK("NewPtr fits in the room Dispose gave back", p1 != 0 && mem.used == PARTITION / 2 + PARTITION / 4);
	t = trap(0xA31E, PARTITION / 4 + 1, 0);
	CHECK("NewPtrClear is capped too", ERR(t) == -108 && cg_a(&t.r, 0) == 0);
	t = trap(0xA01F, 0, p1);
	CHECK("DisposePtr returns the room", mem.used == PARTITION / 2);

	/* SetHandleSize: growth is charged, shrinking is credited, a refused growth leaves the handle alone */
	t = trap(0xA024, PARTITION + 1, h2);
	CHECK("SetHandleSize beyond the partition fails", ERR(t) == -108 && carbon_state.set_size_calls == 0 && mem.used == PARTITION / 2);
	t = trap(0xA024, PARTITION / 4, h2);
	CHECK("SetHandleSize shrinking succeeds", carbon_state.set_size_calls == 1 && mem.used == PARTITION / 4);
	t = trap(0xA024, PARTITION, h2);
	CHECK("SetHandleSize growing to the whole partition succeeds", ERR(t) == 0 && mem.used == PARTITION);
	t = trap(0xA024, 0x80000000u, h2);
	CHECK("a negative SetHandleSize is refused", ERR(t) == -108 && carbon_state.set_size_calls == 2 && mem.used == PARTITION);
	carbon_state.mem_err = 0;
	trap(0xA023, 0, 0x77000);
	CHECK("a block Carbon made for itself is disposed uncharged", carbon_state.dispose_calls == 3 && mem.used == PARTITION);
	trap(0xA023, 0, h2);
	CHECK("a resized handle is credited at its new size", mem.used == 0);

	/* EmptyHandle gives the block's room back, ReallocateHandle charges the new one; a refused one leaves the handle as it was */
	t = trap(0xA122, PARTITION / 4, 0);
	h3 = cg_a(&t.r, 0);
	CHECK("a handle to empty is charged", h3 != 0 && mem.used == PARTITION / 4);
	t = trap(0xA02B, 0, h3);
	CHECK("EmptyHandle reaches Carbon and credits the block", ERR(t) == 0 && carbon_state.empty_calls == 1 && mem.used == 0);
	t = trap(0xA027, PARTITION + 1, h3);
	CHECK("ReallocateHandle beyond the partition fails", ERR(t) == -108 && carbon_state.realloc_calls == 0 && mem.used == 0);
	t = trap(0xA027, PARTITION / 2, h3);
	CHECK("ReallocateHandle charges the new block", ERR(t) == 0 && carbon_state.realloc_calls == 1 && mem.used == PARTITION / 2);
	carbon_state.fail_set_size = 1;
	t = trap(0xA02B, 0, h3);
	CHECK("an EmptyHandle that Carbon refuses keeps the charge", ERR(t) == -112 && mem.used == PARTITION / 2);
	carbon_state.fail_set_size = 0;
	trap(0xA023, 0, h3);
	CHECK("a disposed reallocated handle is credited", mem.used == 0);

	/* Carbon itself failing: nothing is charged and its error stands */
	carbon_state.fail_new = 1;
	t = trap(0xA122, 0x100, 0);
	CHECK("a NewHandle Carbon fails is not charged", cg_a(&t.r, 0) == 0 && ERR(t) == -108 && mem.used == 0);
	t = trap(0xA11E, 0x100, 0);
	CHECK("nor is a NewPtr", cg_a(&t.r, 0) == 0 && mem.used == 0);
	carbon_state.fail_new = 0;
	t = trap(0xA122, PARTITION, 0);
	CHECK("a failed request did not use up the room", cg_a(&t.r, 0) != 0 && mem.used == PARTITION);
	trap(0xA023, 0, cg_a(&t.r, 0));

	/* Reports against the partition */
	t = trap(0xA01C, 0, 0);
	CHECK("FreeMem is the partition", ERR(t) == PARTITION);
	trap(0xA122, 0x1000, 0);
	t = trap(0xA11D, 0, 0);
	CHECK("MaxMem is the room in the partition, with no growth in A0", ERR(t) == PARTITION - 0x1000 && cg_a(&t.r, 0) == 0);
	t = trap(0xA04C, PARTITION * 4, 0);
	CHECK("CompactMem reports what is there, however much was asked", ERR(t) == PARTITION - 0x1000);
	t = trap(0xA41C, 0, 0);
	CHECK("FreeMem of the system heap is the fixed figure", ERR(t) == CLASSIC_SYSHEAP_FREE);
	t = trap(0xA51D, 0, 0);
	CHECK("MaxMem of the system heap", ERR(t) == CLASSIC_SYSHEAP_FREE && cg_a(&t.r, 0) == 0);
	carbon_state.mem_err = -108;
	t = trap(0xA04D, 100, 0);
	CHECK("PurgeMem succeeds and clears MemError", ERR(t) == 0 && carbon_state.mem_err == 0);
	carbon_state.mem_err = -108;
	t = trap(0xA036, 0, 0);
	CHECK("MoreMasters is a no-op that succeeds", ERR(t) == 0 && carbon_state.mem_err == 0);

	/* Zones */
	app = classic_LMGetApplZone(&lm);
	sys = classic_LMGetSysZone(&lm);
	CHECK("ApplZone and SysZone are two distinct zone records", app && sys && app != sys && classic_LMGetTheZone(&lm) == app);
	/* a program divides the master pointers it wants by moreMast to know how often to call MoreMasters */
	CHECK("moreMast of both zone records is what MoreMasters adds", classic_get16(gm(app) + CLASSIC_ZONE_MOREMAST) == CLASSIC_ZONE_MASTERS
		&& classic_get16(gm(sys) + CLASSIC_ZONE_MOREMAST) == CLASSIC_ZONE_MASTERS);
	t = trap(0xA11A, 0, 0);
	CHECK("GetZone returns TheZone, the application zone to begin with", cg_a(&t.r, 0) == app && ERR(t) == 0);
	t = trap(0xA01B, 0, sys);
	CHECK("SetZone sets it", mem.the_zone == sys && ERR(t) == 0);
	t = trap(0xA11A, 0, 0);
	CHECK("GetZone returns the zone SetZone set", cg_a(&t.r, 0) == sys);

	/* The current zone decides: in the system zone nothing is charged, and the reports are the system figure */
	used = mem.used;
	t = trap(0xA122, PARTITION * 2, 0);
	hs = cg_a(&t.r, 0);
	CHECK("NewHandle in the system zone is not capped", hs != 0 && ERR(t) == 0 && mem.used == used);
	t = trap(0xA01C, 0, 0);
	CHECK("FreeMem in the system zone is the system figure", ERR(t) == CLASSIC_SYSHEAP_FREE);
	t = trap(0xA11D, 0, 0);
	CHECK("MaxMem in the system zone is the system figure", ERR(t) == CLASSIC_SYSHEAP_FREE);
	t = trap(0xA024, PARTITION * 4, hs);
	CHECK("a system block grows without a charge", ERR(t) == 0 && mem.used == used);
	trap(0xA01B, 0, app);
	trap(0xA023, 0, hs);
	t = trap(0xA01C, 0, 0);
	CHECK("back in the application zone FreeMem is the room", ERR(t) == (int32_t)(PARTITION - used));

	/* The Sys trap variants allocate in the system zone whatever TheZone is */
	t = trap(0xA522, PARTITION * 2, 0);
	CHECK("NewHandleSys is not capped or charged", cg_a(&t.r, 0) != 0 && mem.used == used);
	t = trap(0xA51E, PARTITION * 2, 0);
	CHECK("NewPtrSys too", cg_a(&t.r, 0) != 0 && mem.used == used);

	/* A handle Carbon made for itself is charged for what the 68k grows it by */
	carbon_state.foreign_size = 100;
	t = trap(0xA024, 100 + 0x500, 0x77000);
	CHECK("growing a Carbon handle charges the growth", ERR(t) == 0 && mem.used == used + 0x500);
	t = trap(0xA024, 100 + PARTITION, 0x77000);
	CHECK("growing it past the room is refused", ERR(t) == -108 && mem.used == used + 0x500);
	trap(0xA023, 0, 0x77000);
	CHECK("disposing it credits the growth", mem.used == used);
	carbon_state.foreign_size = 0;

	/* ReleaseResource frees the resource handle, so the growth charged to it goes back */
	carbon_state.foreign_size = 16;
	carbon_state.res_err = -192;  /* a stale error: Darling's ReleaseResource does not clear ResError */
	trap(0xA024, 16 + 0x300, 0x78000);
	CHECK("a grown resource handle is charged", mem.used == used + 0x300);
	{
		struct thread r;

		thread_init(&r);
		push32(&r, 0x78000);
		thread_call(&r);
		CHECK("ReleaseResource is served", run_trap(&r, 0xA9A3) != NULL);
		CHECK("ReleaseResource reaches Carbon and gives the growth back", carbon_state.release_calls == 1 && mem.used == used);
	}
	carbon_state.foreign_size = 0;
	/* a handle that is not a resource (NewHandle's): Carbon says resNotFound and the 68k still owns it, charge and all */
	t = trap(0xA122, 0x40, 0);
	hf = cg_a(&t.r, 0);
	carbon_state.release_err = -192;
	{
		struct thread r;

		thread_init(&r);
		push32(&r, hf);
		thread_call(&r);
		run_trap(&r, 0xA9A3);
	}
	CHECK("ReleaseResource of a NewHandle handle keeps its charge", mem.used == used + 0x40);
	carbon_state.release_err = 0;
	trap(0xA023, 0, hf);
	CHECK("which its Dispose credits", mem.used == used);

	/* Carbon frees a block without telling us and hands the same address out again: the old charge goes */
	t = trap(0xA11E, 0x200, 0);
	hf = cg_a(&t.r, 0);
	CHECK("a block is charged", mem.used == used + 0x200);
	carbon_state.reuse = hf;
	t = trap(0xA11E, 0x100, 0);
	carbon_state.reuse = 0;
	CHECK("the same address again replaces the stale entry", cg_a(&t.r, 0) == hf && mem.used == used + 0x100);
	trap(0xA01F, 0, hf);
	CHECK("and its Dispose leaves nothing charged", mem.used == used);

	/* SetHandleSize when Carbon fails: the charge stands as it was */
	t = trap(0xA122, 0x100, 0);
	hf = cg_a(&t.r, 0);
	used = mem.used;
	carbon_state.fail_set_size = 1;
	t = trap(0xA024, 0x800, hf);
	CHECK("a SetHandleSize Carbon fails is not charged", ERR(t) == -108 && mem.used == used);
	carbon_state.fail_set_size = 0;
	trap(0xA023, 0, hf);
	CHECK("and the handle is still credited at its old size", mem.used == used - 0x100);

	/* Many blocks: the table grows, and every Dispose finds its block */
	used = mem.used;
	for (i = 0; i < 300; i++) {
		t = trap(0xA122, 16, 0);
		many[i] = cg_a(&t.r, 0);
	}
	CHECK("300 handles are charged", mem.used == used + 300 * 16 && mem.blocks.count >= 300);
	for (i = 0; i < 300; i += 2)
		trap(0xA023, 0, many[i]);
	for (i = 1; i < 300; i += 2)
		trap(0xA023, 0, many[i]);
	CHECK("every one is credited back", mem.used == used);

	/* The zone records follow the cap and the room */
	used = mem.used;
	CHECK("bkLim is the zone address plus the cap", classic_get32(gm(app) + CLASSIC_ZONE_BKLIM) == app + PARTITION);
	CHECK("HeapEnd is bkLim", classic_LMGetHeapEnd(&lm) == app + PARTITION);
	CHECK("zcbFree is the room", classic_get32(gm(app) + CLASSIC_ZONE_ZCBFREE) == PARTITION - used);
	t = trap(0xA122, 0x1000, 0);
	hf = cg_a(&t.r, 0);
	CHECK("zcbFree follows an allocation", classic_get32(gm(app) + CLASSIC_ZONE_ZCBFREE) == PARTITION - used - 0x1000);
	trap(0xA023, 0, hf);
	CHECK("and its Dispose", classic_get32(gm(app) + CLASSIC_ZONE_ZCBFREE) == PARTITION - used);
	CHECK("the system record has its figures", classic_get32(gm(sys) + CLASSIC_ZONE_ZCBFREE) == CLASSIC_SYSHEAP_FREE
		&& classic_get32(gm(sys) + CLASSIC_ZONE_BKLIM) == sys + CLASSIC_SYSHEAP_FREE);

	/* SetApplLimit moves the cap by the distance it moves ApplLimit: MaxApplZone; SetApplLimit(GetApplLimit() - n) */
	t = trap(0xA063, 0, 0);
	t = trap(0xA02D, 0, classic_LMGetApplLimit(&lm) - 0x1000);
	CHECK("SetApplLimit lowering ApplLimit sets it", ERR(t) == 0 && classic_LMGetApplLimit(&lm) == APPL_LIMIT0 - 0x1000);
	CHECK("and lowers the cap", mem.limit == PARTITION - 0x1000 && classic_LMGetHeapEnd(&lm) == app + PARTITION - 0x1000
		&& classic_get32(gm(app) + CLASSIC_ZONE_BKLIM) == app + PARTITION - 0x1000);
	t = trap(0xA01C, 0, 0);
	CHECK("FreeMem reports against the lowered cap", ERR(t) == (int32_t)(PARTITION - 0x1000 - used));
	t = trap(0xA122, PARTITION - 0x1000 - used + 1, 0);
	CHECK("a request past the lowered cap fails", ERR(t) == -108 && cg_a(&t.r, 0) == 0);
	t = trap(0xA122, PARTITION - 0x1000 - used, 0);
	hf = cg_a(&t.r, 0);
	CHECK("one that fits the lowered cap succeeds", hf != 0);
	t = trap(0xA02D, 0, APPL_LIMIT0 - 0x2000);
	CHECK("a limit below what is in use is refused", ERR(t) == -108 && classic_LMGetApplLimit(&lm) == APPL_LIMIT0 - 0x1000
		&& mem.limit == PARTITION - 0x1000);
	t = trap(0xA02D, 0, APPL_LIMIT0 + 0x1000);
	CHECK("raising ApplLimit raises the cap", ERR(t) == 0 && mem.limit == PARTITION + 0x1000);
	t = trap(0xA122, 0x2000, 0);
	CHECK("and the room", cg_a(&t.r, 0) != 0);

	/* the purgeable bit of a handle (GUESS MM1): HPurge and HNoPurge keep it, HGetState reports it with CarbonCore's lock and resource
	   bits, HSetState sets all three, a NIL master pointer is nilHandleErr, and disposing of the handle forgets it */
	hs = 0x36000;  /* two handles of our own: a master pointer cell each, outside the mock heap */
	hf = 0x36010;
	classic_put32(gm(hf), 0);  /* the master pointer of a purged block is NIL */
	classic_put32(gm(hs), HEAP_AT + 0x8000);  /* a handle has a master pointer that points at its block */
	t = trap(0xA069, 0, hs);
	CHECK("a new handle has no flags", (int8_t)cg_d(&t.r, 0) == 0);
	t = trap(0xA049, 0, hs);
	CHECK("HPurge succeeds", carbon_state.mem_err == 0);
	t = trap(0xA069, 0, hs);
	CHECK("HGetState reports the purgeable bit after HPurge", ((uint8_t)cg_d(&t.r, 0) & 0x40) != 0 && carbon_state.mem_err == 0);
	t = trap(0xA04A, 0, hs);
	t = trap(0xA069, 0, hs);
	CHECK("HNoPurge clears it", ((uint8_t)cg_d(&t.r, 0) & 0x40) == 0);
	t = trap(0xA06A, 0xC0, hs);  /* HSetState: locked and purgeable */
	t = trap(0xA069, 0, hs);
	CHECK("HSetState sets the lock bit (CarbonCore's) and the purgeable bit", ((uint8_t)cg_d(&t.r, 0) & 0xC0) == 0xC0
		&& c_h_state_value == (int8_t)0x80);
	t = trap(0xA06A, 0x20, hs);
	t = trap(0xA069, 0, hs);
	CHECK("HSetState with the resource bit alone clears the purgeable bit and the lock", ((uint8_t)cg_d(&t.r, 0) & 0xE0) == 0x20);
	t = trap(0xA049, 0, 0);
	CHECK("HPurge of a nil handle is nilHandleErr", carbon_state.mem_err == -109);
	t = trap(0xA049, 0, hf);
	CHECK("HPurge of a handle whose master pointer is NIL is nilHandleErr", carbon_state.mem_err == -109);
	t = trap(0xA069, 0, 0);
	CHECK("HGetState of a nil handle gives 0 and nilHandleErr", (int8_t)cg_d(&t.r, 0) == 0 && carbon_state.mem_err == -109);
	t = trap(0xA049, 0, hs);
	t = trap(0xA023, 0, hs);  /* DisposeHandle */
	CHECK("disposing of a purgeable handle forgets the bit", mem.npurgeable == 0);

	/* StripAddress is the identity */
	t = trap(0xA055, 0x80123456u, 0);
	CHECK("StripAddress is the identity, high byte and all", cg_d(&t.r, 0) == 0x80123456u);

	i = (int)carbon_state.dispose_calls;
	classic_mem_free(&mem);
	CHECK("freeing the heap frees the two zone records", (int)carbon_state.dispose_calls == i + 2 && mem.blocks.table == NULL);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
