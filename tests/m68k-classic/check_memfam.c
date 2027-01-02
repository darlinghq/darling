/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Memory Manager calls added to the classic heap (classic_mem.h): MaxBlock, PurgeSpace, HandleZone, PtrZone, SetPtrSize, NewEmptyHandle and
   the temporary memory calls, on a mock Carbon, for 32-bit addressing (Carbon's heap behind the SIZE partition) and for the zone of a 24-bit
   application. Inside Macintosh: Memory, "Memory Manager": MaxBlock is the largest block that could be allocated without compacting or purging,
   PurgeSpace the total and the largest contiguous free space after a general purge, HandleZone and PtrZone the zone of a block (nilHandleErr for a
   NIL handle, memWZErr for a block that is none), SetPtrSize and NewEmptyHandle as named; "Temporary Memory" for the Temp calls. The traps are
   served through the generated glue (D0 and A0 in and out) for the calls that have registers. */
#include "mem_test.h"

#define ZONE_AT 0xA0000u
#define ZONE_RESERVE 0x20000u
#define MASK24 0x00FFFFFFu

static struct classic_carbon carbon2;
static unsigned ptr_size_calls, empty_handle_calls;
static int32_t last_ptr_size;
static uint8_t empty_block[16];

static void c_set_ptr_size(void *ctx, void *p, int32_t n)
{
	(void)ctx; (void)p;
	last_ptr_size = n;
	ptr_size_calls++;
	carbon_state.mem_err = carbon_state.fail_set_size ? -108 : 0;
}

static void *c_new_empty_handle(void *ctx)
{
	(void)ctx;
	empty_handle_calls++;
	carbon_state.mem_err = 0;
	return empty_block;
}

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

#define D0(t) ((int32_t)cg_d(&(t).r, 0))
#define A0(t) cg_a(&(t).r, 0)

static void fixture32(void)
{
	struct classic_error err;

	carbon2 = mock_carbon;
	carbon2.set_ptr_size = c_set_ptr_size;
	carbon2.new_empty_handle = c_new_empty_handle;
	ptr_size_calls = empty_handle_calls = 0;
	memset(&carbon_state, 0, sizeof carbon_state);
	carbon_state.res_load = 1;
	memset(arena + LOWMEM_AT, 0, 0x10000);
	classic_mem_free(&mem);
	CHECK("the accessors bind", classic_lm_bind(&lm, arena + LOWMEM_AT, &err) == CLASSIC_OK);
	CHECK("the events globals bind", classic_events_init(arena + LOWMEM_AT, &err) == CLASSIC_OK);
	classic_LMSetApplLimit(&lm, APPL_LIMIT0);
	CHECK("the heap initialises", classic_mem_init(&mem, &carbon2, &env, &lm, PARTITION, &err) == CLASSIC_OK);
	classic_mem_install(&mem);
}

static const struct classic_glue_env env24 = { arena, LOWMEM_AT, MASK24 };

static void fixture24(void)
{
	struct classic_error err;

	carbon2 = mock_carbon;
	memset(&carbon_state, 0, sizeof carbon_state);
	carbon_state.res_load = 1;
	memset(arena + LOWMEM_AT, 0, 0x10000);
	memset(arena + ZONE_AT, 0, ZONE_RESERVE);
	classic_mem_free(&mem);
	CHECK("the accessors bind", classic_lm_bind(&lm, arena + LOWMEM_AT, &err) == CLASSIC_OK);
	CHECK("the events globals bind", classic_events_init(arena + LOWMEM_AT, &err) == CLASSIC_OK);
	classic_LMSetApplLimit(&lm, APPL_LIMIT0);
	CHECK("the zone heap initialises", classic_mem_init_zone(&mem, &carbon2, &env24, &lm, PARTITION, ZONE_AT, ZONE_RESERVE, &err) == CLASSIC_OK);
	classic_mem_install(&mem);
}

int main(void)
{
	struct thread t;
	uint32_t h, h2, p, app, sys, e;
	int32_t total, contig;
	int16_t err;

	/* ---- 32-bit addressing ---- */
	fixture32();
	app = classic_LMGetApplZone(&lm);
	sys = classic_LMGetSysZone(&lm);
	t = trap(0xA061, 0, 0);
	CHECK("MaxBlock is the room of the partition", D0(t) == (int32_t)PARTITION);
	t = trap(0xA461, 0, 0);
	CHECK("MaxBlockSys is the system heap's figure", D0(t) == CLASSIC_SYSHEAP_FREE);
	CHECK("the 24-bit zone records say how many master pointers MoreMasters adds",
		classic_get16(gm(app) + CLASSIC_ZONE_MOREMAST) == CLASSIC_ZONE_MASTERS
		&& classic_get16(gm(sys) + CLASSIC_ZONE_MOREMAST) == CLASSIC_ZONE_MASTERS);
	t = trap(0xA122, 0x1000, 0);
	h = A0(t);
	classic_put32(gm(h), 0x50000);  // the mock's handle has no block address: give it one, as Carbon's handles have
	t = trap(0xA061, 0, 0);
	CHECK("MaxBlock follows what was allocated", D0(t) == (int32_t)PARTITION - 0x1000);
	t = trap(0xA062, 0, 0);
	CHECK("PurgeSpace: total in D0 and contiguous in A0, nothing here is purgeable", D0(t) == (int32_t)PARTITION - 0x1000 && A0(t) == PARTITION - 0x1000);
	t = trap(0xA462, 0, 0);
	CHECK("PurgeSpaceSys: the system figure", D0(t) == CLASSIC_SYSHEAP_FREE && A0(t) == CLASSIC_SYSHEAP_FREE);

	t = trap(0xA126, 0, h);
	CHECK("HandleZone of an application handle is ApplicationZone", A0(t) == app && D0(t) == 0);
	t = trap(0xA522, 0x100, 0);
	h2 = A0(t);
	classic_put32(gm(h2), 0x50010);
	t = trap(0xA126, 0, h2);
	CHECK("HandleZone of a system handle is SystemZone", A0(t) == sys);
	t = trap(0xA126, 0, 0);
	CHECK("HandleZone of NIL is NIL with nilHandleErr", A0(t) == 0 && D0(t) == -109);
	t = trap(0xA11E, 0x100, 0);
	p = A0(t);
	t = trap(0xA148, 0, p);
	CHECK("PtrZone of an application pointer is ApplicationZone", A0(t) == app && D0(t) == 0);
	t = trap(0xA148, 0, 0);
	CHECK("PtrZone of NIL is NIL with nilHandleErr", A0(t) == 0 && D0(t) == -109);

	t = trap(0xA020, 0x300, p);
	CHECK("SetPtrSize reaches Carbon and charges the growth", D0(t) == 0 && ptr_size_calls == 1 && last_ptr_size == 0x300 && mem.used == 0x1000 + 0x300);
	t = trap(0xA020, 0x80, p);
	CHECK("SetPtrSize shrinking credits the difference", D0(t) == 0 && mem.used == 0x1000 + 0x80);
	t = trap(0xA020, PARTITION, p);
	CHECK("SetPtrSize beyond the partition is memFullErr and Carbon is not asked", D0(t) == -108 && ptr_size_calls == 2 && mem.used == 0x1000 + 0x80);
	carbon_state.fail_set_size = 1;
	t = trap(0xA020, 0x200, p);
	CHECK("a SetPtrSize that Carbon refuses keeps the charge", D0(t) == -108 && mem.used == 0x1000 + 0x80);
	carbon_state.fail_set_size = 0;

	t = trap(0xA166, 0, 0);
	CHECK("NewEmptyHandle returns Carbon's empty handle", A0(t) == (uint32_t)(empty_block - arena) && D0(t) == 0 && empty_handle_calls == 1);

	/* Temporary memory: the system heap's blocks, not charged to the partition */
	{
		uint32_t used = mem.used;
		void *th = classic_TempNewHandle(0x2000, &err);

		CHECK("TempNewHandle gives a handle and noErr", th != NULL && err == 0);
		classic_put32(th, 0x50020);  // the mock's handle has no block address
		CHECK("the partition is not charged for temporary memory", mem.used == used);
		classic_TempHLock(th, &err);
		CHECK("TempHLock locks it", err == 0 && (classic_HGetState(th) & 0x80));
		classic_TempHUnlock(th, &err);
		CHECK("TempHUnlock unlocks it", err == 0 && !(classic_HGetState(th) & 0x80));
		classic_TempDisposeHandle(th, &err);
		CHECK("TempDisposeHandle", err == 0 && carbon_state.dispose_calls == 1);
		CHECK("TempFreeMem is the system figure", classic_TempFreeMem() == CLASSIC_SYSHEAP_FREE);
		CHECK("TempMaxMem is the system figure with no growth", classic_TempMaxMem(&total) == CLASSIC_SYSHEAP_FREE && total == 0);
		carbon_state.fail_new = 1;
		th = classic_TempNewHandle(0x2000, &err);
		CHECK("a TempNewHandle that cannot be made is NIL with the error", th == NULL && err == -108);
		carbon_state.fail_new = 0;
	}

	/* Carbon without SetPtrSize or NewEmptyHandle: unimpErr */
	carbon2.set_ptr_size = NULL;
	carbon2.new_empty_handle = NULL;
	t = trap(0xA020, 0x10, p);
	CHECK("SetPtrSize without Carbon's: unimpErr", D0(t) == -4);
	t = trap(0xA166, 0, 0);
	CHECK("NewEmptyHandle without Carbon's: unimpErr and NIL", D0(t) == -4 && A0(t) == 0);

	/* ---- 24-bit addressing: the zone ---- */
	fixture24();
	app = classic_LMGetApplZone(&lm);
	t = trap(0xA061, 0, 0);
	CHECK("MaxBlock of the zone is its largest free block", D0(t) > 0 && D0(t) <= (int32_t)PARTITION && D0(t) == classic_zone_max_block(mem.zone));
	total = D0(t);
	t = trap(0xA122, 0x4000, 0);
	h = A0(t);
	p = classic_zone_new_ptr(mem.zone, 0x800, 0);
	CHECK("the zone allocates", h != 0 && p != 0);
	t = trap(0xA061, 0, 0);
	CHECK("MaxBlock shrinks by what was allocated", D0(t) <= total - 0x4000 - 0x800 + 0x100 && D0(t) > 0);
	trap(0xA049, 0, h);  /* HPurge */
	t = trap(0xA062, 0, 0);
	CHECK("PurgeSpace counts the purgeable handle: total is more than MaxBlock and contiguous is at least the block", (uint32_t)D0(t) > (uint32_t)classic_zone_max_block(mem.zone)
		&& (int32_t)A0(t) >= 0x4000);
	t = trap(0xA061, 0, 0);
	CHECK("PurgeSpace purged nothing", classic_zone_deref(mem.zone, h) != 0 && D0(t) == classic_zone_max_block(mem.zone));
	t = trap(0xA126, 0, h);
	CHECK("HandleZone in the zone", A0(t) == app && D0(t) == 0);
	t = trap(0xA126, 0, 0x3F0000);
	CHECK("HandleZone of a handle that is none is NIL with memWZErr", A0(t) == 0 && D0(t) == -111);
	t = trap(0xA148, 0, p);
	CHECK("PtrZone in the zone", A0(t) == app && D0(t) == 0);
	t = trap(0xA148, 0, p + 4);
	CHECK("PtrZone of an address that is no block is NIL with memWZErr", A0(t) == 0 && D0(t) == -111);
	t = trap(0xA020, 0x400, p);
	CHECK("SetPtrSize shrinks a zone pointer in place", D0(t) == 0 && classic_zone_ptr_size(mem.zone, p) == 0x400);
	t = trap(0xA020, 0x100000, p);
	CHECK("SetPtrSize that cannot be satisfied is memFullErr", D0(t) == -108 && classic_zone_ptr_size(mem.zone, p) == 0x400);
	t = trap(0xA166, 0, 0);
	e = A0(t);
	CHECK("NewEmptyHandle gives a handle with a NIL block", e != 0 && D0(t) == 0 && classic_zone_deref(mem.zone, e) == 0 && classic_zone_handle_size(mem.zone, e) == 0);
	{
		void *th = classic_TempNewHandle(0x1000, &err);

		CHECK("TempNewHandle in the zone", th != NULL && err == 0 && classic_zone_handle_size(mem.zone, cg_guest(&env24, th)) == 0x1000);
		classic_TempHLock(th, &err);
		CHECK("TempHLock in the zone", err == 0 && (classic_zone_get_state(mem.zone, cg_guest(&env24, th)) & CLASSIC_FLAG_LOCKED));
		classic_TempHUnlock(th, &err);
		CHECK("TempHUnlock in the zone", err == 0 && !(classic_zone_get_state(mem.zone, cg_guest(&env24, th)) & CLASSIC_FLAG_LOCKED));
		classic_TempDisposeHandle(th, &err);
		CHECK("TempDisposeHandle in the zone", err == 0);
		classic_TempHLock(th, &err);
		CHECK("TempHLock of a disposed handle is an error", err != 0);
		CHECK("TempTopMem is the end of the heap (ApplLimit)", classic_TempTopMem() == cg_host(&env24, classic_LMGetApplLimit(&lm)));
	}

	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	else
		printf("PASS: %d checks\n", checks);
	return failures != 0;
}
