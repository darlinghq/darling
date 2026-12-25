/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of the generated trap glue for the M1 set (plan task G2): hand-built 68k stack frames and register
   blocks go through the glue, which calls the mock Darling functions below that record what they were given.
   The mocks stand in for Carbon: on the ppc slice the same glue calls the real MacMemory.cpp, Resources.cpp and so on. */
#include "classic_events.h"
#include "classic_gestalt.h"
#include "events_mock.h"
#include "glue_test.h"

/* ---- the mocks: what the Darling function was called with, and what it returns ---- */
static struct { const char *fn; intptr_t a[3]; unsigned calls; } last;
static int16_t mem_err;     /* what MemError reports */
static void *ret_ptr;       /* what a pointer-returning mock returns */
static int32_t ret_int;     /* what an integer-returning mock returns */
static uint8_t pb_seen[0x60];  /* a copy of the parameter block as the mock saw it */
static uint32_t pb_set_buffer;  /* if not 0, a parameter block call stores it in ioBuffer, as a call that returns a pointer does */

static void rec(const char *fn, intptr_t a, intptr_t b, intptr_t c)
{
	last.fn = fn; last.a[0] = a; last.a[1] = b; last.a[2] = c; last.calls++;
}
#define P(x) ((intptr_t)(x))

/* The Memory Manager traps are served by classic_mem.c (check_mem.c tests it); here its entry points are mocks. */
int16_t MemError(void) { return mem_err; }
void *classic_NewHandle(int32_t n) { rec("NewHandle", n, 0, 0); return ret_ptr; }
void *classic_NewHandleClear(int32_t n) { rec("NewHandleClear", n, 0, 0); return ret_ptr; }
void *classic_NewPtr(int32_t n) { rec("NewPtr", n, 0, 0); return ret_ptr; }
void *classic_NewPtrClear(int32_t n) { rec("NewPtrClear", n, 0, 0); return ret_ptr; }
void classic_DisposeHandle(void *h) { rec("DisposeHandle", P(h), 0, 0); }
void classic_DisposePtr(void *p) { rec("DisposePtr", P(p), 0, 0); }
void *classic_NewHandleSys(int32_t n) { rec("NewHandleSys", n, 0, 0); return ret_ptr; }
void *classic_NewHandleSysClear(int32_t n) { rec("NewHandleSysClear", n, 0, 0); return ret_ptr; }
void *classic_NewPtrSys(int32_t n) { rec("NewPtrSys", n, 0, 0); return ret_ptr; }
void *classic_NewPtrSysClear(int32_t n) { rec("NewPtrSysClear", n, 0, 0); return ret_ptr; }
void *classic_GetZone(void) { rec("GetZone", 0, 0, 0); return ret_ptr; }
void classic_SetZone(void *z) { rec("SetZone", P(z), 0, 0); }
void classic_MaxApplZone(void) { rec("MaxApplZone", 0, 0, 0); }
void classic_SetApplLimit(void *p) { rec("SetApplLimit", P(p), 0, 0); }
void classic_MoreMasters(void) { rec("MoreMasters", 0, 0, 0); }
int32_t classic_FreeMem(void) { rec("FreeMem", 0, 0, 0); return ret_int; }
int32_t classic_FreeMemSys(void) { rec("FreeMemSys", 0, 0, 0); return ret_int; }
int32_t classic_MaxMem(void *grow) { rec("MaxMem", P(grow), 0, 0); return ret_int; }
int32_t classic_MaxMemSys(void *grow) { rec("MaxMemSys", P(grow), 0, 0); return ret_int; }
int32_t classic_CompactMem(int32_t n) { rec("CompactMem", n, 0, 0); return ret_int; }
int32_t classic_CompactMemSys(int32_t n) { rec("CompactMemSys", n, 0, 0); return ret_int; }
void classic_PurgeMem(int32_t n) { rec("PurgeMem", n, 0, 0); }
void classic_PurgeMemSys(int32_t n) { rec("PurgeMemSys", n, 0, 0); }
uint32_t classic_StripAddress(uint32_t a) { rec("StripAddress", a, 0, 0); return a; }
void HLock(void *h) { rec("HLock", P(h), 0, 0); }
void HUnlock(void *h) { rec("HUnlock", P(h), 0, 0); }
int32_t GetHandleSize(void *h) { rec("GetHandleSize", P(h), 0, 0); return ret_int; }
void classic_SetHandleSize(void *h, int32_t n) { rec("SetHandleSize", P(h), n, 0); }
/* Darling's BlockMove calls set MemError to noErr (MacMemory.cpp), so the mocks do */
void BlockMove(void *s, void *d, int32_t n) { rec("BlockMove", P(s), P(d), n); mem_err = 0; }
void BlockMoveData(void *s, void *d, int32_t n) { rec("BlockMoveData", P(s), P(d), n); mem_err = 0; }
void *GetResource(int32_t t, int16_t id) { rec("GetResource", t, id, 0); return ret_ptr; }
void *Get1Resource(int32_t t, int16_t id) { rec("Get1Resource", t, id, 0); return ret_ptr; }
void classic_ReleaseResource(void *h) { rec("ReleaseResource", P(h), 0, 0); }
int16_t ResError(void) { rec("ResError", 0, 0, 0); return (int16_t)ret_int; }
void SysBeep(int16_t n) { rec("SysBeep", n, 0, 0); }
void DrawString(void *s) { rec("DrawString", P(s), 0, 0); }
void classic_OpenPort(void *p) { rec("OpenPort", P(p), 0, 0); }
void classic_InitPort(void *p) { rec("InitPort", P(p), 0, 0); }
void classic_ClosePort(void *p) { rec("ClosePort", P(p), 0, 0); }
void classic_OpenCPort(void *p) { rec("OpenCPort", P(p), 0, 0); }
void classic_InitCPort(void *p) { rec("InitCPort", P(p), 0, 0); }
void classic_CloseCPort(void *p) { rec("CloseCPort", P(p), 0, 0); }
void classic_SetPort(void *p) { rec("SetPort", P(p), 0, 0); }
void classic_GetPort(void *p) { rec("GetPort", P(p), 0, 0); }
void PortSize(int16_t w, int16_t h) { rec("PortSize", w, h, 0); }
void MovePortTo(int16_t lg, int16_t tg) { rec("MovePortTo", lg, tg, 0); }
void SetOrigin(int16_t h, int16_t v) { rec("SetOrigin", h, v, 0); }
static int16_t pb_call(const char *fn, void *pb)
{
	rec(fn, P(pb), 0, 0);
	if (pb) {
		memcpy(pb_seen, pb, sizeof pb_seen);
		if (pb_set_buffer)
			classic_put32((uint8_t *)pb + 32, pb_set_buffer);
	}
	return (int16_t)ret_int;
}
/* the File Manager traps with a working directory translation are the classic layer's own functions (classic_files.c), which call Darling's */
int16_t classic_PBHOpenSync(void *pb) { return pb_call("PBHOpenSync", pb); }
int16_t classic_PBHCreateSync(void *pb) { return pb_call("PBHCreateSync", pb); }
int16_t classic_PBWriteSync(void *pb) { return pb_call("PBWriteSync", pb); }
int16_t classic_PBCloseSync(void *pb) { return pb_call("PBCloseSync", pb); }

/* ---- helpers ---- */
static void reset(void) { memset(&last, 0, sizeof last); mem_err = 0; ret_ptr = NULL; ret_int = 0; pb_set_buffer = 0; }

/* Runs a register trap with D0 and A0 (and A1) set, and checks it returned as RTS: pc from the stack, the return address popped. */
static struct thread reg_trap(uint16_t word, uint32_t d0, uint32_t a0, uint32_t a1)
{
	struct thread t;

	thread_init(&t);
	cg_set_d(&t.r, 0, d0);
	cg_set_a(&t.r, 0, a0);
	cg_set_a(&t.r, 1, a1);
	thread_call(&t);
	CHECK("a glue exists for the trap word", run_trap(&t, word) != NULL);
	CHECK("RTS: pc is the return address", pc_of(&t) == RET_ADDR);
	CHECK("RTS: only the return address is popped by a register trap", cg_a(&t.r, 7) == t.sp + 4);
	return t;
}

/* The first entry of the table for the trap word as a pass over the whole table finds it: what the lookup must agree with */
static const struct classic_glue *scan_plain(const struct classic_glue *t, size_t n, uint16_t word)
{
	for (size_t i = 0; i < n; i++)
		if (t[i].sel_loc == 0 && ((word ^ t[i].word) & t[i].mask) == 0)
			return &t[i];
	return NULL;
}

static const struct classic_glue *scan_selector(const struct classic_glue *t, size_t n, uint16_t word, uint32_t d0, uint32_t args_at)
{
	for (size_t i = 0; i < n; i++) {
		uint32_t sel;

		if (t[i].sel_loc == 0 || ((word ^ t[i].word) & t[i].mask) != 0)
			continue;
		sel = t[i].sel_loc <= 3 ? d0 : t[i].sel_loc == 4 ? classic_get16(gm(args_at)) : classic_get32(gm(args_at));
		if ((sel & t[i].sel_mask) == t[i].selector)
			return &t[i];
	}
	return NULL;
}

/* Every selector of the table, and one no entry has, reaches the entry a pass over the table reaches */
static int selectors_agree(const struct classic_glue *t, size_t n, int table24)
{
	for (size_t i = 0; i < n; i++) {
		if (t[i].sel_loc == 0)
			continue;
		for (int k = 0; k < 2; k++) {
			uint32_t sel = k ? t[i].selector ^ t[i].sel_mask : t[i].selector;

			classic_put32(gm(PB_AT), sel);
			if (t[i].sel_loc == 4)
				classic_put16(gm(PB_AT), (uint16_t) sel);
			if (classic_glue_find_selector(&env, t[i].word, sel, PB_AT, table24) != scan_selector(t, n, t[i].word, sel, PB_AT))
				return 0;
		}
	}
	return 1;
}

int main(void)
{
	struct thread t;
	struct classic_error err;
	uint32_t handle = 0x40000;

	CHECK("events globals bind", classic_events_init(arena + LOWMEM_AT, &err) == CLASSIC_OK);

	/* Memory Manager: NewHandle takes D0 = size, returns the handle in A0 and the result code in D0 */
	reset();
	ret_ptr = gm(handle);
	mem_err = -108;
	t = reg_trap(0xA122, 0x1234, 0xAAAAAAAA, 0xBBBBBBBB);
	CHECK("NewHandle: size from D0", last.a[0] == 0x1234);
	CHECK("NewHandle: handle in A0 as a guest address", cg_a(&t.r, 0) == handle);
	CHECK("NewHandle: D0 is MemError, sign extended", cg_d(&t.r, 0) == 0xFFFFFF94u);
	CHECK("NewHandle: A1 is not touched", cg_a(&t.r, 1) == 0xBBBBBBBBu);
	reset();
	ret_ptr = NULL;
	mem_err = -108;
	t = reg_trap(0xA122, 0x7FFFFFF0, 0, 0);
	CHECK("NewHandle failing: A0 is NIL, not the arena", cg_a(&t.r, 0) == 0);
	reset();
	reg_trap(0xA322, 8, 0, 0);
	CHECK("the CLEAR flag selects NewHandleClear", !strcmp(last.fn, "NewHandleClear"));
	reset();
	reg_trap(0xA11E, 8, 0, 0);
	CHECK("0xA11E is NewPtr", !strcmp(last.fn, "NewPtr"));
	reset();
	reg_trap(0xA522, 8, 0, 0);
	CHECK("the SYS flag selects NewHandleSys", !strcmp(last.fn, "NewHandleSys"));
	CHECK("bit 8 clear with the CLEAR flag is still NewHandleClear", classic_glue_find(0xA222) != NULL && !strcmp(classic_glue_find(0xA222)->name, "NewHandleClear"));
	CHECK("an Unimplemented trap word has no glue", classic_glue_find(0xA89F) == NULL);

	/* Bit 8 of an Operating System trap word only says whether the caller gets A0 back from the routine (Inside Macintosh: Operating System
	   Utilities, Trap Manager); it does not pick another routine, so a program that issues _PurgeSpace as 0xA162 (the universal headers) and
	   one that issues 0xA062 (Multiversal) call the same one, and the Sys flag still selects the system zone's variant. */
	CHECK("find: PurgeSpace as 0xA162 (bit 8 set)", classic_glue_find(0xA162) != NULL && !strcmp(classic_glue_find(0xA162)->name, "PurgeSpace"));
	CHECK("find: PurgeSpace as 0xA062 (bit 8 clear)", classic_glue_find(0xA062) != NULL && !strcmp(classic_glue_find(0xA062)->name, "PurgeSpace"));
	CHECK("find: the Sys flag with bit 8 set selects PurgeSpaceSys", classic_glue_find(0xA562) != NULL && !strcmp(classic_glue_find(0xA562)->name, "PurgeSpaceSys"));
	CHECK("find: NewPtr with bit 8 clear is NewPtr", classic_glue_find(0xA01E) != NULL && !strcmp(classic_glue_find(0xA01E)->name, "NewPtr"));
	CHECK("find: MaxMem with bit 8 clear is MaxMem", classic_glue_find(0xA01D) != NULL && !strcmp(classic_glue_find(0xA01D)->name, "MaxMem"));

	/* Handles and pointers in A0; NIL stays NIL */
	reset();
	mem_err = -111;
	t = reg_trap(0xA023, 0x22222222, handle, 0);
	CHECK("DisposeHandle: the handle as a host pointer", last.a[0] == P(gm(handle)));
	CHECK("DisposeHandle: D0 is MemError (it replaces what D0 held)", cg_d(&t.r, 0) == 0xFFFFFF91u);
	reset();
	t = reg_trap(0xA023, 0, 0, 0);
	CHECK("DisposeHandle(NIL) passes NULL, not the arena", last.a[0] == 0);
	reset();
	mem_err = -111;
	t = reg_trap(0xA029, 0xFFFFFFFF, handle, 0);
	CHECK("HLock: D0 is MemError", last.calls == 1 && cg_d(&t.r, 0) == 0xFFFFFF91u);
	reset();
	mem_err = -117;
	t = reg_trap(0xA02A, 0x11111111, handle, 0);
	CHECK("HUnlock called, D0 is MemError", !strcmp(last.fn, "HUnlock") && cg_d(&t.r, 0) == 0xFFFFFF8Bu);
	reset();
	reg_trap(0xA01F, 0, handle, 0);
	CHECK("DisposePtr called", !strcmp(last.fn, "DisposePtr") && last.a[0] == P(gm(handle)));
	reset();
	ret_int = 0x500;
	t = reg_trap(0xA025, 0, handle, 0);
	CHECK("GetHandleSize: size in D0", cg_d(&t.r, 0) == 0x500);
	reset();
	ret_int = 0;
	mem_err = -109;
	t = reg_trap(0xA025, 0, 0, 0);
	CHECK("GetHandleSize on an error: D0 is the error", cg_d(&t.r, 0) == 0xFFFFFF93u);
	reset();
	mem_err = -108;
	t = reg_trap(0xA024, 0x2000, handle, 0);
	CHECK("SetHandleSize: handle A0, new size D0", last.a[0] == P(gm(handle)) && last.a[1] == 0x2000);
	CHECK("SetHandleSize: D0 is MemError", cg_d(&t.r, 0) == 0xFFFFFF94u);

	/* BlockMove: A0 source, A1 destination, D0 count; a source below 64 KiB is a low-memory global */
	reset();
	mem_err = -108;  /* a failed call before: Darling's BlockMove sets MemError back to noErr, so D0 is 0, not -108 */
	t = reg_trap(0xA02E, 16, 0x174, 0x50000);
	CHECK("BlockMove: D0 is noErr after an earlier failure", cg_d(&t.r, 0) == 0);
	CHECK("BlockMove: source in A0 (a low-memory address is moved to the block)", last.a[0] == P(lowmem(0x174)));
	CHECK("BlockMove: destination in A1", last.a[1] == P(gm(0x50000)));
	CHECK("BlockMove: count in D0", last.a[2] == 16);
	reset();
	reg_trap(0xA22E, 4, 0xFFFF, 0x10000);
	CHECK("BlockMoveData: 0xFFFF is low memory", last.a[0] == P(lowmem(0xFFFF)) && !strcmp(last.fn, "BlockMoveData"));
	CHECK("an address of exactly 0x10000 is not low memory", last.a[1] == P(gm(0x10000)));
	CHECK("find: the trap word 0xA42E (flag bit 10, not a BlockMove variant) has no glue", classic_glue_find(0xA42E) == NULL);

	/* Resource Manager (Pascal): GetResource(type, id) returns a Handle. Frame: result, type, id, return address */
	reset();
	thread_init(&t);
	ret_ptr = gm(handle);
	push32(&t, 0xDEADBEEF);  /* the result space */
	push32(&t, 0x53545220);  /* 'STR ' */
	push16(&t, 0xFFFF);      /* ID -1 */
	thread_call(&t);
	CHECK("GetResource has glue", run_trap(&t, 0xA9A0) != NULL);
	CHECK("GetResource: type is the first pushed, ID the last", last.a[0] == 0x53545220 && last.a[1] == -1);
	CHECK("GetResource: pc from the return address", pc_of(&t) == RET_ADDR);
	CHECK("GetResource: the callee pops its 6 bytes of arguments and the return address", cg_a(&t.r, 7) == STACK_TOP - 4);
	CHECK("GetResource: the result is in the slot A7 now points at", classic_get32(gm(cg_a(&t.r, 7))) == handle);
	reset();
	thread_init(&t);
	push32(&t, 0);
	push32(&t, 0x0000FFFF);  /* a ResType below 0x10000 is an integer, not a low-memory pointer */
	push16(&t, 0);
	thread_call(&t);
	run_trap(&t, 0xA81F);
	CHECK("Get1Resource: a ResType below 0x10000 is not translated", !strcmp(last.fn, "Get1Resource") && last.a[0] == 0xFFFF);
	CHECK("Get1Resource: NIL result", classic_get32(gm(cg_a(&t.r, 7))) == 0);
	reset();
	thread_init(&t);
	push32(&t, handle);
	thread_call(&t);
	run_trap(&t, 0xA9A3);
	CHECK("ReleaseResource: a Handle argument", last.a[0] == P(gm(handle)) && cg_a(&t.r, 7) == STACK_TOP);
	reset();
	thread_init(&t);
	push32(&t, 0);
	thread_call(&t);
	run_trap(&t, 0xA9A3);
	CHECK("ReleaseResource(NIL) passes NULL", last.a[0] == 0);
	reset();
	thread_init(&t);
	ret_int = -192;
	push16(&t, 0xEEEE);
	thread_call(&t);
	run_trap(&t, 0xA9AF);
	CHECK("ResError: the INTEGER result, big-endian, in the slot", classic_get16(gm(cg_a(&t.r, 7))) == 0xFF40 && cg_a(&t.r, 7) == STACK_TOP - 2);

	/* SysBeep, TickCount, DrawString, Gestalt */
	reset();
	thread_init(&t);
	push16(&t, 3);
	thread_call(&t);
	run_trap(&t, 0xA9C8);
	CHECK("SysBeep: INTEGER duration, pops 2", last.a[0] == 3 && cg_a(&t.r, 7) == STACK_TOP);
	reset();
	thread_init(&t);
	ev.ticks = 0x80000001u;
	push32(&t, 0);
	thread_call(&t);
	run_trap(&t, 0xA975);
	CHECK("TickCount: the unsigned long result", classic_get32(gm(cg_a(&t.r, 7))) == 0x80000001u);
	reset();
	thread_init(&t);
	push32(&t, 0x30000);
	thread_call(&t);
	run_trap(&t, 0xA884);
	CHECK("DrawString: the string pointer", last.a[0] == P(gm(0x30000)));
	reset();
	thread_init(&t);
	push32(&t, 0x910);  /* a string in low memory: CurApName */
	thread_call(&t);
	run_trap(&t, 0xA884);
	CHECK("DrawString: a pointer below 64 KiB is moved to the low-memory block", last.a[0] == P(lowmem(0x910)));
	CHECK("a Toolbox trap word with the auto-pop bit set finds the same glue", classic_glue_find(0xADA0) == classic_glue_find(0xA9A0)
		&& classic_glue_find(0xADA0) != NULL && !strcmp(classic_glue_find(0xADA0)->name, "GetResource"));
	CHECK("Gestalt: the classic environment is set", classic_gestalt_init(CLASSIC_KIND_CODE, CLASSIC_MODEL_68030) == CLASSIC_OK);
	t = reg_trap(0xA1AD, 0x73797376, 0xCCCCCCCC, 0);  /* 'sysv', selector in D0 */
	CHECK("Gestalt: the response comes back in A0 and D0 is noErr", cg_a(&t.r, 0) == 0x0761 && cg_d(&t.r, 0) == 0);
	t = reg_trap(0xA1AD, 0x61626364, 0xCCCCCCCC, 0);  /* 'abcd': no System has it */
	CHECK("Gestalt: an unknown selector is gestaltUndefSelectorErr in D0 (sign extended), response 0 in A0",
		cg_d(&t.r, 0) == 0xFFFFEA51u && cg_a(&t.r, 0) == 0);

	/* SysEnvirons: D0 = the version requested, A0 = the record; D0 = the result code (the classic layer fills the record) */
	reset();
	memset(gm(PB_AT), 0xEE, 16);
	t = reg_trap(0xA090, 0xFFFF0002u, PB_AT, 0);  /* the high word of D0 is not the version */
	CHECK("SysEnvirons: the record is written big-endian", classic_get16(gm(PB_AT)) == 2 && classic_get16(gm(PB_AT) + 4) == 0x0761
		&& classic_get16(gm(PB_AT) + 6) == 4 && gm(PB_AT)[8] == 1 && gm(PB_AT)[9] == 1);
	CHECK("SysEnvirons: D0 is noErr", cg_d(&t.r, 0) == 0);
	t = reg_trap(0xA090, 3, PB_AT, 0);
	CHECK("SysEnvirons: a version above 2 gives envVersTooBig in D0, sign extended", cg_d(&t.r, 0) == 0xFFFFEA82u);

	/* File Manager parameter blocks: A0 = the block, D0 = the result; its pointer fields are translated for the call */
	reset();
	memset(gm(PB_AT), 0, 0x60);
	classic_put32(gm(PB_AT) + 18, 0x910);    /* ioNamePtr = CurApName */
	classic_put32(gm(PB_AT) + 32, 0x0300);   /* ioBuffer, also a low-memory address */
	ret_int = -43;
	t = reg_trap(0xA200, 0, PB_AT, 0);
	CHECK("PBHOpenSync: the block is passed as a host pointer", last.a[0] == P(gm(PB_AT)));
	CHECK("PBHOpenSync: ioNamePtr is translated for the call", classic_get32(pb_seen + 18) == LOWMEM_AT + 0x910);
	CHECK("PBHOpenSync: ioBuffer is translated for the call", classic_get32(pb_seen + 32) == LOWMEM_AT + 0x300);
	CHECK("PBHOpenSync: the app sees its own ioNamePtr again", classic_get32(gm(PB_AT) + 18) == 0x910);
	CHECK("PBHOpenSync: and its own ioBuffer", classic_get32(gm(PB_AT) + 32) == 0x300);
	CHECK("PBHOpenSync: D0 is the result code", cg_d(&t.r, 0) == 0xFFFFFFD5u);
	reset();
	memset(gm(PB_AT), 0, 0x60);
	classic_put32(gm(PB_AT) + 0, 0x0100);    /* qLink, ioCmdAddr and ioMisc are not translated: the hint does not name them */
	classic_put32(gm(PB_AT) + 8, 0x0200);
	classic_put32(gm(PB_AT) + 28, 0x0300);   /* ioMisc is an integer in some calls (PBSetEOF) */
	reg_trap(0xA200, 0, PB_AT, 0);
	CHECK("PBHOpenSync: qLink, ioCmdAddr and ioMisc are not in the ptrs= hint and are passed as they are",
		classic_get32(pb_seen) == 0x0100 && classic_get32(pb_seen + 8) == 0x0200 && classic_get32(pb_seen + 28) == 0x0300);
	reset();
	memset(gm(PB_AT), 0, 0x60);
	classic_put32(gm(PB_AT) + 18, 0x910);
	classic_put32(gm(PB_AT) + 32, 0x0300);
	pb_set_buffer = 0x00ABCDEF;
	reg_trap(0xA200, 0, PB_AT, 0);
	CHECK("a pointer field the call changes is left as the call set it", classic_get32(gm(PB_AT) + 32) == 0x00ABCDEF);
	CHECK("and the field it left alone is restored", classic_get32(gm(PB_AT) + 18) == 0x910);
	reset();
	memset(gm(PB_AT), 0, 0x60);
	ret_int = -36;
	t = reg_trap(0xA001, 0x33333333, PB_AT, 0);
	CHECK("PBCloseSync: D0 is the result code, which replaces what D0 held", cg_d(&t.r, 0) == 0xFFFFFFDCu);
	reset();
	memset(gm(PB_AT), 0, 0x60);
	reg_trap(0xA003, 0, PB_AT, 0);
	CHECK("PBWriteSync: NIL ioNamePtr stays NIL for the call", last.calls == 1 && classic_get32(pb_seen + 18) == 0);
	reset();
	memset(gm(PB_AT), 0, 0x60);
	classic_put32(gm(PB_AT) + 18, 0x50000);
	reg_trap(0xA001, 0, PB_AT, 0);
	CHECK("PBCloseSync: an ordinary pointer is left alone", classic_get32(pb_seen + 18) == 0x50000);
	reset();
	memset(gm(PB_AT), 0, 0x60);
	classic_put32(gm(PB_AT) + 18, 0x910);
	classic_put32(gm(PB_AT) + 32, 0x0300);  /* in a file parameter block this is the Finder info, not a pointer */
	reg_trap(0xA208, 0, PB_AT, 0);
	CHECK("PBHCreateSync: ioNamePtr translated", classic_get32(pb_seen + 18) == LOWMEM_AT + 0x910);
	CHECK("PBHCreateSync: data at offset 32 is not a pointer and is not translated", classic_get32(pb_seen + 32) == 0x0300);
	reset();
	t = reg_trap(0xA200, 0, 0, 0);
	CHECK("PBHOpenSync(NIL) passes NULL", last.a[0] == 0);
	CHECK("an unmapped async variant (PBSetFVersAsync) is not served", classic_glue_find(0xA443) == NULL);

	/* The dispatcher's lookup of a trap word, which it makes at every call, finds what a pass over the whole table finds: for every
	   A-line trap word, asked twice (the second answer comes from what the first one learned), and for every selector */
	int plain_agree = 1, plain24_agree = 1;

	for (int round = 0; round < 2; round++)
		for (uint32_t w = 0xA000; w <= 0xAFFF; w++) {
			if (classic_glue_find((uint16_t) w) != scan_plain(classic_glue_table, classic_glue_count, (uint16_t) w))
				plain_agree = 0;
			if (classic_glue_find24((uint16_t) w) != scan_plain(classic_glue_table24, classic_glue_count24, (uint16_t) w))
				plain24_agree = 0;
		}
	CHECK("find agrees with a pass over the table for every A-line trap word", plain_agree);
	CHECK("find24 agrees with a pass over the 24-bit table for every A-line trap word", plain24_agree);
	CHECK("find_selector agrees with a pass over the table for every selector", selectors_agree(classic_glue_table, classic_glue_count, 0));
	CHECK("find_selector agrees with a pass over the 24-bit table for every selector",
		selectors_agree(classic_glue_table24, classic_glue_count24, 1));

	/* A call that neither draws nor moves a block leaves the classic screen alone (screen=none in trap-status.tsv); one that may move a
	   block (a pixel image in a relocatable block) or write memory the program names (the screen's) does not */
	CHECK("HLock leaves the screen alone", classic_glue_find(0xA029) && classic_glue_find(0xA029)->screen_free);
	CHECK("GetHandleSize leaves the screen alone", classic_glue_find(0xA025) && classic_glue_find(0xA025)->screen_free);
	CHECK("NewHandle may move blocks: the screen is synchronised", classic_glue_find(0xA122) && !classic_glue_find(0xA122)->screen_free);
	CHECK("SetHandleSize may move the block: the screen is synchronised", classic_glue_find(0xA024) && !classic_glue_find(0xA024)->screen_free);
	CHECK("BlockMove may write into the screen: the screen is synchronised", classic_glue_find(0xA02E) && !classic_glue_find(0xA02E)->screen_free);

	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
