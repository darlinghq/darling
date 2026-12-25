/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Memory Manager of the PowerPC code of a classic 68k program (classic_ppcmem.h), on a mock Carbon: its routines work on the program's zone,
   a block of one side is the other's to use, MemError is the last call's, and the engine lock is taken only where the caller does not have it.
   Inside Macintosh: Memory (the routines' C prototypes and result codes). */
#include "classic_ppcmem.h"
#include "mem_test.h"

#define ZONE_AT 0xA0000u
#define ZONE_RESERVE 0x20000u

static int held, enters, leaves;

static void t_enter(void *ctx) { (void)ctx; held = 1; enters++; }
static void t_leave(void *ctx) { (void)ctx; held = 0; leaves++; }
static int t_held(void *ctx) { (void)ctx; return held; }

static const struct classic_glue_env env32 = { .base = arena, .lowmem = LOWMEM_AT, .host_enter = t_enter, .host_leave = t_leave, .host_held = t_held };

#define CALL(type, name, params) ((type (*) params)classic_ppcmem_routine(name))
#define AT(p) ((uint32_t)((const uint8_t *)(p) - arena))
#define IN_ZONE(p) (AT(p) >= ZONE_AT && AT(p) < ZONE_AT + ZONE_RESERVE)

/* bytes in the memory of the PowerPC caller */
static const uint8_t *text(const char *s)
{
	return memcpy(arena + 0x9F010, s, strlen(s) + 1);
}

int main(void)
{
	static uint8_t *handle_word;  /* the PowerPC caller's Handle variable: a big-endian word of its memory */
	struct classic_error err;
	uint8_t *p, *q, *h, *k;
	int32_t total = 0, contig = 0;
	int16_t code = 1;

	CHECK("no routine before there is a program", classic_ppcmem_routine("NewPtr") == NULL);
	memset(&carbon_state, 0, sizeof carbon_state);
	CHECK("the accessors bind", classic_lm_bind(&lm, arena + LOWMEM_AT, &err) == CLASSIC_OK);
	classic_LMSetApplLimit(&lm, APPL_LIMIT0);
	CHECK("a heap that is Carbon's initialises", classic_mem_init(&mem, &mock_carbon, &env32, &lm, PARTITION, &err) == CLASSIC_OK);
	classic_mem_install(&mem);
	CHECK("no routine for a program whose heap is not a zone", classic_ppcmem_routine("NewPtr") == NULL);
	classic_mem_free(&mem);
	CHECK("the zone heap initialises", classic_mem_init_zone(&mem, &mock_carbon, &env32, &lm, PARTITION, ZONE_AT, ZONE_RESERVE, &err) == CLASSIC_OK);
	classic_mem_install(&mem);
	CHECK("a name that is not the Memory Manager's has none", classic_ppcmem_routine("GetResource") == NULL
		&& classic_ppcmem_routine("BlockMove") == NULL);

	carbon_state.new_calls = 0;
	p = CALL(uint8_t *, "NewPtr", (int32_t))(1792);
	q = CALL(uint8_t *, "NewPtr", (int32_t))(1792);
	CHECK("NewPtr takes its blocks from the program's zone, not from Carbon", p && q && IN_ZONE(p) && IN_ZONE(q) && carbon_state.new_calls == 0
		&& carbon_state.mem_err == 0);
	CHECK("two blocks of one size have the same block header", memcmp(p - 12, q - 12, 12) == 0);
	CHECK("the header names the application zone, as PtrZone and ApplicationZone do", classic_get32(p - 4) == AT(mem.app_zone)
		&& CALL(void *, "PtrZone", (void *))(p) == mem.app_zone && CALL(void *, "ApplicationZone", (void))() == mem.app_zone);
	CHECK("the 68k side's Memory Manager knows the block", classic24_GetPtrSize(p) == 1792);
	classic_DisposePtr(p);
	CHECK("and disposes of it", carbon_state.mem_err == 0 && CALL(int32_t, "GetPtrSize", (void *))(p) == 0 && carbon_state.mem_err == -111);
	CALL(void, "DisposePtr", (void *))(q);
	CHECK("DisposePtr", carbon_state.mem_err == 0);
	CHECK("NewPtr of more than the zone holds is NULL and memFullErr", CALL(void *, "NewPtr", (int32_t))(0x40000) == NULL && carbon_state.mem_err == -108);

	h = classic_NewHandle(100);
	memset(cg_host(&env32, classic_get32(h)), 0x5A, 100);
	CHECK("GetHandleSize of a handle of the 68k side", CALL(int32_t, "GetHandleSize", (void *))(h) == 100);
	CHECK("GetHandleSize of nil is 0 and nilHandleErr", CALL(int32_t, "GetHandleSize", (void *))(NULL) == 0 && carbon_state.mem_err == -109);
	CALL(void, "HLock", (void *))(h);
	CHECK("HLock: the 68k side sees the handle locked", ((uint8_t)classic_HGetState(h) & 0x80) != 0
		&& ((uint8_t)CALL(int8_t, "HGetState", (void *))(h) & 0x80) != 0);
	CALL(void, "HUnlock", (void *))(h);
	CALL(void, "HLockHi", (void *))(h);
	CHECK("HLockHi moves the block to the top and locks it", (uint8_t)classic_HGetState(h) == 0x80
		&& classic_get32(h) + 100 == mem.zone->base + mem.zone->size);
	CALL(void, "HUnlock", (void *))(h);

	handle_word = arena + 0x9F000;
	classic_put32(handle_word, AT(h));
	CHECK("HandToHand puts the handle of the copy in the caller's variable", CALL(int16_t, "HandToHand", (uint8_t *))(handle_word) == 0
		&& classic_get32(handle_word) != AT(h) && (k = arena + classic_get32(handle_word), IN_ZONE(k)) && classic24_GetHandleSize(k) == 100
		&& cg_host(&env32, classic_get32(k))[99] == 0x5A);
	CHECK("PtrAndHand appends", CALL(int16_t, "PtrAndHand", (const void *, void *, int32_t))(text("abcd"), k, 4) == 0 && classic24_GetHandleSize(k) == 104
		&& memcmp(cg_host(&env32, classic_get32(k)) + 100, "abcd", 4) == 0);
	CHECK("HandAndHand appends the first to the second", CALL(int16_t, "HandAndHand", (void *, void *))(h, k) == 0
		&& classic24_GetHandleSize(k) == 204 && classic24_GetHandleSize(h) == 100);
	CHECK("PtrToXHand replaces", CALL(int16_t, "PtrToXHand", (const void *, void *, int32_t))(text("xy"), k, 2) == 0 && classic24_GetHandleSize(k) == 2);
	CHECK("PtrToHand makes one", CALL(int16_t, "PtrToHand", (const void *, uint8_t *, int32_t))(text("hello"), handle_word, 5) == 0
		&& classic24_GetHandleSize(arena + classic_get32(handle_word)) == 5);
	CHECK("TempNewHandle gives its result code", (h = CALL(uint8_t *, "TempNewHandle", (int32_t, int16_t *))(16, &code)) != NULL && code == 0);
	CALL(void, "DisposeHandle", (void *))(h);
	CHECK("DisposeHandle", carbon_state.mem_err == 0);
	CALL(void, "PurgeSpace", (int32_t *, int32_t *))(&total, &contig);
	CHECK("PurgeSpace and FreeMem are of the zone", total >= contig && contig > 0 && CALL(int32_t, "FreeMem", (void))() == classic_FreeMem());

	CHECK("each call took the engine lock and gave it back", enters > 0 && enters == leaves && !held);
	enters = leaves = 0;
	held = 1;
	p = CALL(uint8_t *, "NewPtrClear", (int32_t))(8);
	CHECK("a caller that has the lock keeps it", p != NULL && enters == 0 && leaves == 0 && held);
	classic_mem_free(&mem);
	classic_mem_install(NULL);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
