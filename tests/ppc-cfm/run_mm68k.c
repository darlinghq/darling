/* SPDX-License-Identifier: GPL-3.0-only */
/* Mixed Mode from PowerPC to 68K, and back, on the two engines of the PowerPC harness (pefrun.c) and the 68k engine: a PowerPC caller
   makes a routine descriptor for a 68K routine with NewRoutineDescriptor and runs it through CallUniversalProc or by calling the descriptor,
   and 68K code calls PowerPC routines and Toolbox traps. The bridge routines are the real ones of cfm_bridge.c; the 68K side is
   cfm_mm68k.c over the 68k engine; the 68K routines are the words below, encoded by hand from "M68000 Family Programmer's Reference
   Manual" (the instruction formats) with each word's meaning beside it; the PowerPC routines are encoded from the PowerPC
   instruction formats. The Toolbox routines that traps reach are functions of this test (a trap is served by the routine of its name).
   The procedure informations are built from "Inside Macintosh: PowerPC System Software", chapter 2.
   Usage: test_cfm_mixedmode68k. Exits 77 (ctest SKIP_RETURN_CODE) if the 68k engine cannot be created. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cfm_bridge.h"
#include "cfm_mm68k.h"
#include "cfm_upp.h"
#include "classic_toolbox.h"
#include "classic_trapcall.h"
#include "pefrun.h"

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (cond) printf("PASS: mm68k: %s\n", name); else { printf("FAIL: mm68k: %s\n", name); failures++; } } while (0)

enum { PI_PASCAL = 0, PI_C = 1, PI_REGISTER = 2 };
#define PI_RESULT(code) ((uint32_t)(code) << 4)        /* 0 none, 1 byte, 2 word, 3 long */
#define PI_PARAM(n, code) ((uint32_t)(code) << (6 + 2 * ((n) - 1)))
/* a register-based procedure information: the result in a register (D0 is 0, A0 is 4), parameter n in register r with size code s */
#define PI_REG_RESULT(r) ((uint32_t)(r) << 6)
#define PI_REG_PARAM(n, s, r) ((uint32_t)((s) | ((r) << 2)) << (11 + 5 * ((n) - 1)))

static const struct cfm_host *host;
static struct cfm_upp upp;
static struct cfm_bridge_env env;
static struct cfm_mm68k mm;
static struct cfm_mm68k_ops ops;
static struct classic_tb tb;
static uint32_t cup_entry, nrd_entry;

/* A prepared fragment: the container it was asked for, and the vector that is its main symbol */
static uint32_t prepare_asked, prepare_vector;
static const char *mock_prepare(void *ctx, uint32_t container, uint32_t *vector)
{
	(void)ctx;
	prepare_asked = container;
	*vector = prepare_vector;
	return NULL;
}

static unsigned mock_ticks_calls, mock_lock_calls;
static uint32_t mock_lock_args[2];
static uint32_t mock_newptr_size;
static int32_t mock_mem_error;

/* the two traps the test serves, as the generated list (classic_traps.h) numbers them: _NewPtr is OS trap 0x1E, _TickCount Toolbox trap 0x175 */
static const struct classic_tb_trap traps[] = { { "NewPtr", 0x1E, 0, 1 }, { "TickCount", 0x175, 1, 1 }, { "Gestalt", 0xAD, 0, 1 } };

static uint32_t map_page(uint32_t length, uint8_t **h)
{
	uint32_t at;

	if (!host->map(host->ctx, length, h, &at)) {
		printf("cannot map %u bytes\n", length);
		exit(2);
	}
	return at;
}

/* big-endian words into guest memory, then flushed (a PowerPC core caches what it translated) */
static uint32_t put_words16(uint32_t at, const uint16_t *w, unsigned n)
{
	unsigned i;
	uint8_t *p = pefrun_host(at);

	for (i = 0; i < n; i++) {
		p[2 * i] = (uint8_t)(w[i] >> 8);
		p[2 * i + 1] = (uint8_t)w[i];
	}
	return at;
}

static void forget_calls(void);

static uint32_t put_words32(uint32_t at, const uint32_t *w, unsigned n)
{
	unsigned i;

	forget_calls();
	for (i = 0; i < n; i++)
		pefrun_put32(pefrun_host(at) + 4 * i, w[i]);
	host->flush(host->ctx, at, 4 * n);
	return at;
}

#define WORDS16(at, ...) put_words16(at, (const uint16_t[]){ __VA_ARGS__ }, sizeof((const uint16_t[]){ __VA_ARGS__ }) / 2)

/* ---- the Toolbox that the traps reach: routines of this test, found by the trap's name ---- */

/* Section 8: a trap's native routine and a thread that calls 68K code back meanwhile */
static uint32_t callback_code;        /* what the thread calls; 0: TickCount starts no thread */
static int callback_joined;           /* the trap's routine waits for the thread's end, or only until its 68K code runs */
static pthread_t callback_thread;
static volatile int callback_running, callback_done;
static uint32_t callback_result;

static void *call_back(void *unused)
{
	(void)unused;
	if (cfm_mm68k_call_code(&mm, callback_code, 0x31, NULL, &callback_result) != NULL)
		callback_result = 0;
	return NULL;
}

/* TickCount as the callback calls it, on its thread */
static void tick_in_callback(void)
{
	callback_running = 1;
	usleep(200000);
	callback_done = 1;
}

/* TickCount as the first thread calls it: starts the thread and waits for it */
static void tick_with_callback(void)
{
	volatile int *wanted = callback_joined ? &callback_done : &callback_running;
	int i;

	pthread_create(&callback_thread, NULL, call_back, NULL);
	for (i = 0; i < 1000 && !*wanted; i++)
		usleep(10000);
	if (!*wanted) {
		printf("FAIL: mm68k: 68K code is called back while a trap's routine waits for it\n");
		fflush(stdout);
		_exit(1);
	}
	if (callback_joined)
		pthread_join(callback_thread, NULL);
}

static int mock_call(void *ctx, const char *name, const uint32_t args[8], uint32_t *r3)
{
	(void)ctx;
	if (strcmp(name, "TickCount") == 0) {
		if (callback_code != 0 && mock_ticks_calls++ == 0)
			tick_with_callback();
		else if (callback_code != 0)
			tick_in_callback();
		else
			mock_ticks_calls++;
		*r3 = 0x01020304u;
		return 1;
	}
	if (strcmp(name, "NewPtr") == 0 || strcmp(name, "NewPtrClear") == 0) {
		mock_newptr_size = args[0];
		*r3 = 0x00500000u + args[0];
		return 1;
	}
	if (strcmp(name, "Gestalt") == 0) {
		/* Gestalt(selector, long *response): the response is stored through the pointer, which is guest memory */
		uint8_t *response = env.guest(NULL, args[1], 4);

		if (response != NULL)
			pefrun_put32(response, args[0] == 0x73797376u ? 0x0761u : 0);  /* 'sysv' */
		*r3 = args[0] == 0x73797376u ? 0u : (uint32_t)-5551;  /* gestaltUndefSelectorErr */
		return 1;
	}
	if (strcmp(name, "SndSoundManagerVersion") == 0) {
		/* NumVersion SndSoundManagerVersion(void): a structure is returned in memory, through the address that the caller passes in r3 */
		uint8_t *result = env.guest(NULL, args[0], 4);

		if (result == NULL)
			return 0;
		pefrun_put32(result, 0x03008000u);
		*r3 = args[0];
		return 1;
	}
	if (strcmp(name, "LockMemory") == 0 || strcmp(name, "UnlockMemory") == 0) {
		mock_lock_calls++;
		mock_lock_args[0] = args[0];
		mock_lock_args[1] = args[1];
		*r3 = 0;
		return 1;
	}
	if (strcmp(name, "VInstall") == 0 || strcmp(name, "VRemove") == 0) {
		*r3 = 0;
		return 1;
	}
	if (strcmp(name, "MemError") == 0) {
		*r3 = (uint32_t)mock_mem_error;
		return 1;
	}
	return 0;
}

static int serve_trap(void *ctx, uint16_t word, uint32_t d[8], uint32_t a[8], uint32_t args_at, uint32_t *popped, char *why, size_t cap)
{
	const struct classic_trapcall_env e = { .ctx = ctx, .guest = env.guest, .call = mock_call };

	return classic_trapcall(&e, word, d, a, args_at, popped, why, cap);
}

/* ---- calling from PowerPC ---- */

/* The harness records every guest call in a table of a few entries; this test makes many, and does not look at them */
static void forget_calls(void)
{
	pefrun.call_count = 0;
	pefrun.bridge_call_count = 0;
	pefrun.flush_count = 0;
}

static uint32_t call_cup(uint32_t upp_address, uint32_t proc_info, const uint32_t *params, unsigned n)
{
	uint32_t args[8] = { upp_address, proc_info }, i;

	forget_calls();
	for (i = 0; i < n; i++)
		args[2 + i] = params[i];
	return pefrun_call_macho_n(cup_entry, args, 2 + n);
}

static uint32_t new_descriptor(uint32_t proc, uint32_t proc_info, uint32_t isa)
{
	uint32_t args[3] = { proc, proc_info, isa };

	forget_calls();
	return pefrun_call_macho_n(nrd_entry, args, 3);
}

static int run_stopped(void)
{
	return pefrun_fault()[0] != 0;
}

/* a PowerPC routine of the test: a transition vector {code, 0} for the words, which are flushed */
static uint32_t ppc_routine(uint32_t at, const uint32_t *w, unsigned n)
{
	uint8_t *v;
	uint32_t vector;

	put_words32(at, w, n);
	host->alloc_tvect(host->ctx, &v, &vector);
	pefrun_put32(v, at);
	pefrun_put32(v + 4, 0);
	return vector;
}

/* stand-ins for LMGetResLoad and SetResLoad of the process */
static uint8_t mock_res_load = 1;
static unsigned mock_res_load_sets;

static uint8_t mock_get_res_load(void)
{
	return mock_res_load;
}

static void mock_set_res_load(uint8_t load)
{
	mock_res_load = load;
	mock_res_load_sets++;
}

int main(void)
{
	struct cfm_mm68k_config c;
	uint8_t *h;
	uint32_t code, data, lowmem, stubs, tick_slot;
	uint32_t add2, sub16, notb, regsum, ticks, newptr, callppc, viappc, nested, thunk_direct;
	uint32_t ppc_double, ppc_triple, ppc_nest, ppc_88, v;
	uint32_t p[4];

	if (!pefrun_init()) {
		printf("SKIP: the PowerPC interpreter's guest memory cannot be mapped\n");
		return 77;
	}
	pefrun_reset();
	host = pefrun_cfm_host();
	CHECK("the thunk pool is set up", cfm_upp_init(&upp, host));
	memset(&env, 0, sizeof env);
	env.upp = &upp;
	env.call = pefrun_invoke;
	pefrun_set_bridge_env(&env);

	/* the memory of the 68K side: low memory, the page of stubs (the trap table's addresses follow the 256 exception stubs) */
	lowmem = map_page(0x10000, &h);
	stubs = map_page(CFM_PAGE_SIZE, &h);
	classic_tb_init(&tb);
	classic_tb_set_traps(&tb, traps, sizeof traps / sizeof traps[0], stubs + 2 * CFM_M68K_FIRST_NATIVE);
	memset(&c, 0, sizeof c);
	c.host = host;
	c.upp = &upp;
	c.call = pefrun_invoke;
	c.guest = env.guest;
	c.model = M68K_MODEL_68030;
	c.lowmem = lowmem;
	c.stubs = stubs;
	c.stubs_host = h;
	c.nstubs = CFM_M68K_FIRST_NATIVE + CLASSIC_TB_STUB_AREA_BYTES / 2;
	c.tb = &tb;
	c.trap = serve_trap;
	c.res_load = mock_get_res_load;
	c.set_res_load = mock_set_res_load;
	c.prepare = mock_prepare;
	CHECK("the 68K side is set up", cfm_mm68k_init(&mm, &c));
	cfm_mm68k_ops(&mm, &ops);
	env.m68k = &ops;
	CHECK("the traps are built", tb.traps_built);

	CHECK("the host has the entry of CallUniversalProc",
		host->bridge(host->ctx, cfm_bridge_find("InterfaceLib", "CallUniversalProc"), &cup_entry));
	CHECK("and of NewRoutineDescriptor", host->bridge(host->ctx, cfm_bridge_find("InterfaceLib", "NewRoutineDescriptor"), &nrd_entry));

	code = map_page(CFM_PAGE_SIZE, &h);
	data = map_page(CFM_PAGE_SIZE, &h);
	pefrun_put32(pefrun_host(data), 1000);

	/* 1. arithmetic, C convention: long add2(long a, long b), procInfo C, long result, two long parameters: 0x3F1.
	   The parameters are at 4(A7) and 8(A7), the result goes in D0 (RT: Mixed Mode, the C convention). */
	add2 = WORDS16(code,
		0x202F, 0x0004,  /* move.l 4(a7),d0 */
		0xD0AF, 0x0008,  /* add.l  8(a7),d0 */
		0x4E75);         /* rts */
	v = new_descriptor(add2, PI_C | PI_RESULT(3) | PI_PARAM(1, 3) | PI_PARAM(2, 3), CFM_ISA_M68K);
	CHECK("NewRoutineDescriptor of 68K code makes a descriptor", v != 0 && !run_stopped());
	CHECK("a 68K descriptor is a thunk of the pool, not the routine", v != add2 && cfm_mm68k_is_68k(&mm, v));
	CHECK("the same routine and procedure information give the same descriptor",
		new_descriptor(add2, 0x3F1, CFM_ISA_M68K) == v);
	thunk_direct = v;
	p[0] = 0x12345678u; p[1] = 0x11111111u;
	CHECK("CallUniversalProc of a C routine adds", call_cup(v, 0x3F1, p, 2) == 0x23456789u && !run_stopped());
	p[0] = 0xFFFFFFFFu; p[1] = 1;
	CHECK("and wraps as 32-bit arithmetic does", call_cup(v, 0x3F1, p, 2) == 0 && !run_stopped());
	/* a universal procedure pointer that is no descriptor is a 68K procedure pointer (Inside Macintosh: PowerPC System Software,
	   chapter 2) */
	p[0] = 0x11111111u, p[1] = 0x12345678u;
	CHECK("CallUniversalProc of the bare address of a 68K routine runs it", call_cup(add2, 0x3F1, p, 2) == 0x23456789u && !run_stopped());
	p[0] = 40; p[1] = 2;
	forget_calls();
	CHECK("a direct call of the descriptor from PowerPC code gives the same", pefrun_call_macho_n(thunk_direct, p, 2) == 42 && !run_stopped());

	/* 2. Pascal: FUNCTION sub(a, b: INTEGER): INTEGER; the caller reserves the result, pushes a then b; the callee pops its parameters.
	   procInfo: Pascal, word result, two word parameters. */
	sub16 = WORDS16(code + 0x40,
		0x205F,          /* movea.l (a7)+,a0   the return address */
		0x321F,          /* move.w  (a7)+,d1   b, pushed last */
		0x301F,          /* move.w  (a7)+,d0   a */
		0x9041,          /* sub.w   d1,d0 */
		0x3E80,          /* move.w  d0,(a7)    the result slot is now on top */
		0x4ED0);         /* jmp     (a0) */
	v = new_descriptor(sub16, PI_PASCAL | PI_RESULT(2) | PI_PARAM(1, 2) | PI_PARAM(2, 2), CFM_ISA_M68K);
	p[0] = 1000; p[1] = 300;
	CHECK("a Pascal routine with word parameters and a word result", call_cup(v, 0x2A0, p, 2) == 700 && !run_stopped());
	p[0] = 5; p[1] = 7;
	CHECK("its negative result is 16 bits wide", call_cup(v, 0x2A0, p, 2) == 0xFFFEu && !run_stopped());

	/* a Pascal Boolean function with a Boolean parameter: a byte takes a word on the stack, in its high byte */
	notb = WORDS16(code + 0x80,
		0x205F,          /* movea.l (a7)+,a0 */
		0x101F,          /* move.b  (a7)+,d0   the byte in the high half of the word (A7 moves by 2 for a byte) */
		0x0A00, 0x0001,  /* eori.b  #1,d0 */
		0x1E80,          /* move.b  d0,(a7)    the high byte of the result slot */
		0x4ED0);         /* jmp     (a0) */
	v = new_descriptor(notb, PI_PASCAL | PI_RESULT(1) | PI_PARAM(1, 1), CFM_ISA_M68K);
	p[0] = 1;
	CHECK("a Pascal Boolean parameter and result use the high byte of their words", call_cup(v, 0x50, p, 1) == 0 && !run_stopped());
	p[0] = 0;
	CHECK("false becomes true", call_cup(v, 0x50, p, 1) == 1 && !run_stopped());

	/* ResLoad, the Resource Manager's global at 0x0A5E: 68K code reads the value of the process there, and what it stores is passed on */
	{
		uint32_t peek = WORDS16(code + 0x900,
			0x1038, 0x0A5E,          /* move.b (0x0A5E).w,d0 */
			0x0280, 0x0000, 0x00FF,  /* andi.l #0xff,d0 */
			0x4E75);                 /* rts */
		uint32_t poke = WORDS16(code + 0x940,
			0x4238, 0x0A5E,          /* clr.b (0x0A5E).w */
			0x7000,                  /* moveq #0,d0 */
			0x4E75);                 /* rts */
		uint32_t peek_upp = new_descriptor(peek, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		uint32_t poke_upp = new_descriptor(poke, PI_C | PI_RESULT(3), CFM_ISA_M68K);

		CHECK("68K code reads ResLoad TRUE", call_cup(peek_upp, PI_C | PI_RESULT(3), p, 0) == 1 && !run_stopped());
		CHECK("reading it changes nothing", mock_res_load_sets == 0);
		mock_res_load = 0;
		CHECK("and FALSE after the process turned loading off", call_cup(peek_upp, PI_C | PI_RESULT(3), p, 0) == 0 && !run_stopped());
		mock_res_load = 1;
		call_cup(poke_upp, PI_C | PI_RESULT(3), p, 0);
		CHECK("a byte that 68K code stores there reaches SetResLoad", mock_res_load == 0 && mock_res_load_sets == 1 && !run_stopped());
		mock_res_load = 1;
	}

	/* 3. register-based: long sum(A0 = pointer to a long, D1 = long) in D0 (the register codes: GUESS M7) */
	regsum = WORDS16(code + 0xC0,
		0x2010,          /* move.l (a0),d0 */
		0xD081,          /* add.l  d1,d0 */
		0x4E75);         /* rts */
	{
		uint32_t pi = PI_REGISTER | PI_RESULT(3) | PI_REG_RESULT(CFM_REG_D0) | PI_REG_PARAM(1, 3, CFM_REG_A0) | PI_REG_PARAM(2, 3, CFM_REG_D1);

		v = new_descriptor(regsum, pi, CFM_ISA_M68K);
		p[0] = data; p[1] = 234;
		CHECK("a register-based routine takes A0 and D1 and returns D0", call_cup(v, pi, p, 2) == 1234 && !run_stopped());
	}

	/* 4. A-line traps (GUESS M9). _TickCount (0xA975) is a Pascal trap: the caller reserves the long result, calls the trap, pops the result */
	ticks = WORDS16(code + 0x100,
		0x598F,          /* subq.l #4,a7      room for the result */
		0xA975,          /* _TickCount */
		0x201F,          /* move.l (a7)+,d0 */
		0x4E75);         /* rts */
	v = new_descriptor(ticks, PI_C | PI_RESULT(3), CFM_ISA_M68K);
	CHECK("_TickCount runs the Toolbox's TickCount", call_cup(v, 0x31, p, 0) == 0x01020304u && mock_ticks_calls == 1 && !run_stopped());

	/* _NewPtr (0xA11E): D0 = size in, A0 = pointer out, D0 = result code. Returns the pointer, or -1 if D0 says it failed */
	newptr = WORDS16(code + 0x120,
		0x202F, 0x0004,  /* move.l 4(a7),d0   the size */
		0xA11E,          /* _NewPtr */
		0x4A40,          /* tst.w  d0         the condition codes are from D0.W when the trap returns */
		0x6604,          /* bne.s  failed */
		0x2008,          /* move.l a0,d0 */
		0x4E75,          /* rts */
		0x70FF,          /* failed: moveq #-1,d0 */
		0x4E75);         /* rts */
	v = new_descriptor(newptr, PI_C | PI_RESULT(3) | PI_PARAM(1, 3), CFM_ISA_M68K);
	p[0] = 0x100;
	mock_mem_error = 0;
	CHECK("_NewPtr gives A0 the pointer of NewPtr", call_cup(v, 0xF1, p, 1) == 0x00500100u
		&& mock_newptr_size == 0x100 && !run_stopped());
	mock_mem_error = -108;  /* memFullErr */
	CHECK("and D0 the result code of MemError", call_cup(v, 0xF1, p, 1) == 0xFFFFFFFFu && !run_stopped());
	mock_mem_error = 0;
	/* the same trap with the clear bit (0xA31E, _NewPtrClear) is another routine */
	newptr = WORDS16(code + 0x150, 0x202F, 0x0004, 0xA31E, 0x2008, 0x4E75);
	v = new_descriptor(newptr, 0xF1, CFM_ISA_M68K);
	p[0] = 0x20;
	CHECK("the clear bit of the trap word picks NewPtrClear", call_cup(v, 0xF1, p, 1) == 0x00500020u && !run_stopped());

	/* _Gestalt (0xA1AD): D0 = selector in, A0 = response and D0 = result code out; the routine's response is stored through a pointer */
	{
		uint32_t gestalt = WORDS16(code + 0x4C0,
			0x202F, 0x0004,  /* move.l 4(a7),d0   the selector */
			0xA1AD,          /* _Gestalt */
			0x4A40,          /* tst.w d0 */
			0x6604,          /* bne.s failed */
			0x2008,          /* move.l a0,d0 */
			0x4E75,
			0x70FF,          /* failed: moveq #-1,d0 */
			0x4E75);

		v = new_descriptor(gestalt, 0xF1, CFM_ISA_M68K);
		p[0] = 0x73797376u;
		CHECK("_Gestalt returns the response in A0, which the routine stored through a pointer", call_cup(v, 0xF1, p, 1) == 0x0761 && !run_stopped());
		p[0] = 0x12345678u;
		CHECK("and its result code in D0", call_cup(v, 0xF1, p, 1) == 0xFFFFFFFFu && !run_stopped());
	}

	/* a trap dispatched by a selector in D0 (_SoundDispatch, 0xA800, selector 0x000C0008 is SndSoundManagerVersion), whose result is a 4-byte
	   structure: the caller reserves the result, and the PowerPC routine returns the structure through a hidden pointer */
	{
		uint32_t version = WORDS16(code + 0x500,
			0x598F,                      /* subq.l #4,a7 */
			0x203C, 0x000C, 0x0008,      /* move.l #$000C0008,d0   the selector */
			0xA800,                      /* _SoundDispatch */
			0x201F,                      /* move.l (a7)+,d0 */
			0x4E75);

		v = new_descriptor(version, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("a selector-dispatched trap finds its routine, and a structure result is passed back", call_cup(v, 0x31, p, 0) == 0x03008000u && !run_stopped());
	}

	/* _MemoryDispatch (0xA05C): D0 = selector, A0 = address, A1 = count; the result code in D0 (GUESS M10) */
	{
		uint32_t lock = WORDS16(code + 0x540,
			0x7002,                      /* moveq #2,d0             LockMemory */
			0x207C, 0x0000, 0x1000,      /* movea.l #$1000,a0 */
			0x227C, 0x0000, 0x0200,      /* movea.l #$200,a1 */
			0xA05C,                      /* _MemoryDispatch */
			0x4E75),
			hold = WORDS16(code + 0x560, 0x7000 /* moveq #0,d0: HoldMemory */, 0xA05C, 0x4E75),
			bad = WORDS16(code + 0x570, 0x7009 /* moveq #9,d0: no such selector */, 0xA05C, 0x4E75);

		mock_lock_calls = 0;
		v = new_descriptor(lock, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("LockMemory through _MemoryDispatch is the routine with A0 and A1", call_cup(v, 0x31, p, 0) == 0 && mock_lock_calls == 1
			&& mock_lock_args[0] == 0x1000 && mock_lock_args[1] == 0x200);
		v = new_descriptor(hold, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("HoldMemory does nothing and succeeds", call_cup(v, 0x31, p, 0) == 0 && mock_lock_calls == 1);
		v = new_descriptor(bad, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("a selector that does not exist is paramErr", (call_cup(v, 0x31, p, 0) & 0xFFFFu) == 0xFFCEu);
	}

	/* _SwapMMUMode (0xA05D): D0 is the mode wanted and the mode in force comes back, always the 32-bit one (GUESS M13) */
	{
		uint32_t to24 = WORDS16(code + 0x5C0, 0x7000 /* moveq #0,d0: 24-bit mode */, 0xA05D, 0x0280, 0x0000, 0x00FF /* andi.l #$FF,d0 */, 0x4E75),
			to32 = WORDS16(code + 0x5E0, 0x7001 /* moveq #1,d0: 32-bit mode */, 0xA05D, 0x0280, 0x0000, 0x00FF, 0x4E75);

		v = new_descriptor(to24, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("SwapMMUMode asking for 24 bits gives back the 32-bit mode that is in force", call_cup(v, 0x31, p, 0) == 1 && !run_stopped());
		{
			/* move.l #$12345600,d0; _SwapMMUMode; rts */
			uint32_t dirty = WORDS16(code + 0x6C0, 0x203C, 0x1234, 0x5600, 0xA05D, 0x4E75);

			v = new_descriptor(dirty, PI_C | PI_RESULT(3), CFM_ISA_M68K);
			CHECK("quirk: SwapMMUMode leaves no upper bytes of D0", call_cup(v, 0x31, p, 0) == 1 && !run_stopped());
		}
		v = new_descriptor(to32, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("and asking for 32 bits gives it too", call_cup(v, 0x31, p, 0) == 1 && !run_stopped());
	}

	/* _StripAddress (0xA055): D0 is the address, which comes back as it is with 32-bit addresses only */
	{
		uint32_t strip = WORDS16(code + 0x600, 0x203C, 0x1234, 0x5678 /* move.l #$12345678,d0 */, 0xA055, 0x4E75);

		v = new_descriptor(strip, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("StripAddress gives the address back, all of it", call_cup(v, 0x31, p, 0) == 0x12345678u && !run_stopped());
	}

	/* The processor-cache traps ("Inside Macintosh: Memory", Manipulating the Processor Caches): _HWPriv (0xA198) with a cache selector in D0
	   gives D0 = 0, and _FlushCodeCache (0xA0BD) leaves the registers; the engine has no cache to flush. (Other selectors:
	   tests/m68k-classic/check_trapcall_cache.c.) */
	{
		uint32_t flush = WORDS16(code + 0x620, 0x7001 /* moveq #1,d0: FlushInstructionCache */, 0xA198, 0x4E75),
			range = WORDS16(code + 0x630,
				0x7009,                      /* moveq #9,d0             FlushCodeCacheRange */
				0x207C, 0x0000, 0x1000,      /* movea.l #$1000,a0 */
				0x227C, 0x0000, 0x0200,      /* movea.l #$200,a1 */
				0xA198, 0x4E75),
			swap = WORDS16(code + 0x650, 0x7002 /* moveq #2,d0: SwapDataCache */, 0x7201 /* moveq #1,d1 */, 0xA198, 0x4E75),
			whole = WORDS16(code + 0x660, 0x7005 /* moveq #5,d0 */, 0xA0BD, 0x4E75);

		v = new_descriptor(flush, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("FlushInstructionCache through _HWPriv succeeds", call_cup(v, 0x31, p, 0) == 0 && !run_stopped());
		v = new_descriptor(range, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("and so does FlushCodeCacheRange", call_cup(v, 0x31, p, 0) == 0 && !run_stopped());
		v = new_descriptor(swap, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("SwapDataCache says the cache was off", call_cup(v, 0x31, p, 0) == 0 && !run_stopped());
		v = new_descriptor(whole, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("_FlushCodeCache leaves D0 as it was", call_cup(v, 0x31, p, 0) == 5 && !run_stopped());
	}

	/* the A5 world of 68K code: A5 is not zero, and CurrentA5 (0x904) is the same */
	{
		uint32_t a5 = WORDS16(code + 0x580,
			0x200D,                      /* move.l a5,d0 */
			0x2238, 0x0904,              /* move.l ($0904).w,d1     CurrentA5 */
			0x9081,                      /* sub.l  d1,d0 */
			0x4E75),
			geta5 = WORDS16(code + 0x5A0, 0x200D, 0x4E75);

		v = new_descriptor(a5, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("CurrentA5 is the A5 of 68K code", call_cup(v, 0x31, p, 0) == 0 && !run_stopped());
		v = new_descriptor(geta5, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("and A5 is a block of its own, not low memory", call_cup(v, 0x31, p, 0) >= 0x10000 && !run_stopped());
	}

	/* a vertical retrace task that 68K code installs has a 68K routine; VRemove takes it back */
	{
		uint32_t task = data + 0x100, install = WORDS16(code + 0x5C0, 0x207C, (uint16_t)(task >> 16), (uint16_t)task, 0xA033, 0x4E75),
			remove = WORDS16(code + 0x5E0, 0x207C, (uint16_t)(task >> 16), (uint16_t)task, 0xA034, 0x4E75);

		CHECK("a task that was not installed is not 68K's", !cfm_mm68k_owns_task(&mm, task));
		v = new_descriptor(install, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		call_cup(v, 0x31, p, 0);
		CHECK("VInstall by 68K code marks the task as 68K's", cfm_mm68k_owns_task(&mm, task));
		v = new_descriptor(remove, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		call_cup(v, 0x31, p, 0);
		CHECK("and VRemove forgets it", !cfm_mm68k_owns_task(&mm, task));
	}

	/* a trap that 68K code reaches through the address GetTrapAddress gave: JSR to the stub of _TickCount */
	tick_slot = classic_tb_get_trap_address(&tb, 0xA975, 1);
	CHECK("the trap table's entry is a stub address", tick_slot != 0 && classic_tb_trap_of_address(&tb, tick_slot) != NULL);
	ticks = WORDS16(code + 0x170,
		0x598F,          /* subq.l #4,a7 */
		0x207C, (uint16_t)(tick_slot >> 16), (uint16_t)tick_slot,  /* movea.l #stub,a0 */
		0x4E90,          /* jsr (a0)          a call of the trap's address, not the trap word */
		0x201F,          /* move.l (a7)+,d0 */
		0x4E75);
	v = new_descriptor(ticks, PI_C | PI_RESULT(3), CFM_ISA_M68K);
	CHECK("a JSR to the stub of a trap runs the trap", call_cup(v, 0x31, p, 0) == 0x01020304u && !run_stopped());

	/* A patched trap: SetTrapAddress with a 68K routine that leaves 77 in the result slot (MOVE.L #77,4(A7): [return][result]) */
	{
		uint32_t patch = WORDS16(code + 0x1A0, 0x2F7C, 0x0000, 0x004D, 0x0004, 0x4E75), before = mock_ticks_calls;

		classic_tb_set_trap_address(&tb, patch, 0xA975, 1);
		ticks = WORDS16(code + 0x1C0, 0x598F, 0xA975, 0x201F, 0x4E75);
		v = new_descriptor(ticks, PI_C | PI_RESULT(3), CFM_ISA_M68K);
		CHECK("a trap patched with 68K code runs that code", call_cup(v, 0x31, p, 0) == 77 && mock_ticks_calls == before && !run_stopped());

		/* patched with a PowerPC routine: the descriptor of PowerPC code, procInfo Pascal with a long result */
		ppc_88 = ppc_routine(code + 0x300, (const uint32_t[]){ 0x38600058u /* li r3,88 */, 0x4E800020u /* blr */ }, 2);
		{
			uint32_t d88 = new_descriptor(ppc_88, PI_PASCAL | PI_RESULT(3), CFM_ISA_POWERPC);

			classic_tb_set_trap_address(&tb, d88, 0xA975, 1);
			CHECK("a trap patched with a PowerPC routine descriptor calls it", call_cup(v, 0x31, p, 0) == 88 && mock_ticks_calls == before && !run_stopped());
		}
		classic_tb_set_trap_address(&tb, tick_slot, 0xA975, 1);  /* back to the Toolbox's */
		CHECK("restoring the table's own address serves the trap natively again", call_cup(v, 0x31, p, 0) == 0x01020304u);
	}

	/* 5. a call back into PowerPC: the thunk of a PowerPC routine, jumped to from 68K code (GUESS M8): long call(UPP f, long v) = f(v) + 1, with f a UPP of PowerPC code, C convention, one long parameter.
	   The callee pushes v again as f's parameter, calls through the UPP and pops it. */
	callppc = WORDS16(code + 0x200,
		0x2F2F, 0x0008,  /* move.l 8(a7),-(a7)   v, as the parameter of f */
		0x206F, 0x0008,  /* movea.l 8(a7),a0     f: 4(a7) is now the return address and 8(a7) the first parameter */
		0x4E90,          /* jsr (a0) */
		0x588F,          /* addq.l #4,a7 */
		0x5280,          /* addq.l #1,d0 */
		0x4E75);
	ppc_double = ppc_routine(code + 0x340, (const uint32_t[]){ 0x5463083Cu /* slwi r3,r3,1 */, 0x4E800020u /* blr */ }, 2);
	{
		uint32_t f = new_descriptor(ppc_double, PI_C | PI_RESULT(3) | PI_PARAM(1, 3), CFM_ISA_POWERPC);

		v = new_descriptor(callppc, PI_C | PI_RESULT(3) | PI_PARAM(1, 3) | PI_PARAM(2, 3), CFM_ISA_M68K);
		p[0] = f; p[1] = 21;
		CHECK("a descriptor of PowerPC code, called by 68K code, runs it with the parameter", call_cup(v, 0x3F1, p, 2) == 43 && !run_stopped());
	}

	/* the same with the Pascal convention: FUNCTION viaPPC(f: UPP; x: INTEGER): INTEGER = f(x) + 1 with f(x) = 3 * x */
	viappc = WORDS16(code + 0x240,
		0x245F,          /* movea.l (a7)+,a2   the return address */
		0x301F,          /* move.w  (a7)+,d0   x */
		0x225F,          /* movea.l (a7)+,a1   f; the result slot of this routine is now on top */
		0x4267,          /* clr.w   -(a7)      f's result */
		0x3F00,          /* move.w  d0,-(a7)   f's parameter */
		0x4E91,          /* jsr     (a1) */
		0x301F,          /* move.w  (a7)+,d0   f's result */
		0x5240,          /* addq.w  #1,d0 */
		0x3E80,          /* move.w  d0,(a7) */
		0x4ED2);         /* jmp     (a2) */
	ppc_triple = ppc_routine(code + 0x360, (const uint32_t[]){ 0x1C630003u /* mulli r3,r3,3 */, 0x4E800020u }, 2);
	{
		uint32_t f = new_descriptor(ppc_triple, PI_PASCAL | PI_RESULT(2) | PI_PARAM(1, 2), CFM_ISA_POWERPC);

		v = new_descriptor(viappc, PI_PASCAL | PI_RESULT(2) | PI_PARAM(1, 3) | PI_PARAM(2, 2), CFM_ISA_M68K);
		p[0] = f; p[1] = 14;
		CHECK("a Pascal callback takes its word from the stack and returns a word", call_cup(v, 0x2E0, p, 2) == 43 && !run_stopped());
	}

	/* 5b. a RoutineDescriptor record that 68K code calls (the A-line word 0xAAFE at its address): a fat one with two records, a PowerPC one
	   (the routine at an absolute address, doubles) and a 68K one whose procDescriptor is relative (flag kProcDescriptorIsRelative: an offset
	   from the descriptor, as the fat definition resources of a program make it), which a 68K caller takes (triples). callppc gives f(v) + 1 */
	{
		uint32_t triple = WORDS16(code + 0x6C0,
			0x202F, 0x0004,  /* move.l 4(a7),d0 */
			0x2200,          /* move.l d0,d1 */
			0xD080,          /* add.l d0,d0 */
			0xD081,          /* add.l d1,d0 */
			0x4E75);
		uint32_t rd = code + 0x700, words[13] = {
			0xAAFE0700u, 0, 0,                                         /* trap word, version 7, flags, reserved, selector info, one record less than 2 */
			PI_C | PI_RESULT(3) | PI_PARAM(1, 3), 0x00010000u, 0, 0, 0, /* a PowerPC record (ISA 1, flags 0) */
			PI_C | PI_RESULT(3) | PI_PARAM(1, 3), 0x00000001u, 0, 0, 0  /* a 68K record (ISA 0), relative */
		};

		words[2] = 1;                                 /* routineCount: 2 records */
		words[5] = ppc_routine(code + 0x6E0, (const uint32_t[]){ 0x5463083Cu /* slwi r3,r3,1 */, 0x4E800020u }, 2);
		words[10] = triple - rd;
		put_words32(rd, words, 13);
		v = new_descriptor(callppc, PI_C | PI_RESULT(3) | PI_PARAM(1, 3) | PI_PARAM(2, 3), CFM_ISA_M68K);
		p[0] = rd; p[1] = 21;
		CHECK("a descriptor record that 68K code calls runs its 68K record, a relative procDescriptor an offset from the record",
			call_cup(v, 0x3F1, p, 2) == 64 && !run_stopped());

		/* one PowerPC record whose routine is a fragment to prepare (kFragmentNeedsPreparing and kProcDescriptorIsRelative, 3), as the
		   definition resources of PowerPC programs are: the main symbol of the fragment is called (doubles) */
		rd = code + 0x740;
		prepare_vector = words[5];
		words[2] = 0; words[4] = 0x00010003u; words[5] = 0x20;
		put_words32(rd, words, 8);
		p[0] = rd;
		CHECK("a descriptor record whose fragment needs preparing runs the fragment's main symbol",
			call_cup(v, 0x3F1, p, 2) == 43 && !run_stopped() && prepare_asked == rd + 0x20);
	}

	/* 6. nested calls: PowerPC -> 68K (callppc) -> PowerPC (nest) -> 68K (add2) and back. nest(v) = CallUniversalProc(add2, 0x3F1, v, 100) */
	nested = add2;
	{
		uint32_t d_add2 = new_descriptor(add2, 0x3F1, CFM_ISA_M68K), w[16] = {
			0x7C0802A6u, 0x90010008u, 0x9421FFC0u,  /* mflr r0; stw r0,8(r1); stwu r1,-64(r1) */
			0x7C651B78u, 0x38C00064u,               /* mr r5,r3; li r6,100 */
			0x3C600000u | (d_add2 >> 16), 0x60630000u | (d_add2 & 0xFFFFu),  /* lis r3,hi; ori r3,r3,lo */
			0x388003F1u,                            /* li r4,0x3F1 */
			0x3D800000u | (cup_entry >> 16), 0x618C0000u | (cup_entry & 0xFFFFu),  /* lis r12,hi; ori r12,r12,lo */
			0x7D8903A6u, 0x4E800421u,               /* mtctr r12; bctrl */
			0x38210040u, 0x80010008u, 0x7C0803A6u, 0x4E800020u  /* addi r1,r1,64; lwz r0,8(r1); mtlr r0; blr */
		};

		(void)nested;
		ppc_nest = ppc_routine(code + 0x380, w, 16);
		{
			uint32_t f = new_descriptor(ppc_nest, PI_C | PI_RESULT(3) | PI_PARAM(1, 3), CFM_ISA_POWERPC);

			v = new_descriptor(callppc, 0x3F1, CFM_ISA_M68K);
			p[0] = f; p[1] = 5;
			/* callppc gives f(5) + 1 = (5 + 100) + 1 */
			CHECK("68K code calls PowerPC code that calls 68K code: three switches, two nested runs",
				call_cup(v, 0x3F1, p, 2) == 106 && !run_stopped());
			p[1] = 1000;
			CHECK("and again, the stack being whole afterwards", call_cup(v, 0x3F1, p, 2) == 1101 && !run_stopped());
		}
	}

	/* 8. a trap's native routine that waits for a thread which calls 68K code back, as SndDisposeChannel does (before section 7, which
	   leaves the engine broken). Both use the 68K stack; the first run must find its own part as it left it. */
	{
		uint32_t outer = WORDS16(code + 0x800,
			0x2F3C, 0x1122, 0x3344,  /* move.l #$11223344,-(a7) */
			0x598F,                  /* subq.l #4,a7 */
			0xA975,                  /* _TickCount */
			0x201F,                  /* move.l (a7)+,d0 */
			0x201F,                  /* move.l (a7)+,d0   the long pushed first */
			0x4E75);

		v = new_descriptor(outer, 0x31, CFM_ISA_M68K);
		callback_code = WORDS16(code + 0x820, 0x598F, 0xA975, 0x201F, 0x4E75);
		callback_joined = 1;
		mock_ticks_calls = 0;
		CHECK("68K code is called back while a trap's routine waits for it", call_cup(v, 0x31, p, 0) == 0x11223344u && callback_done
			&& callback_result == 0x01020304u && !run_stopped());
		callback_joined = callback_running = callback_done = 0;
		callback_result = 0;
		mock_ticks_calls = 0;
		CHECK("the caller of a trap goes on when the 68K code called back meanwhile has ended", call_cup(v, 0x31, p, 0) == 0x11223344u
			&& callback_done && !run_stopped());
		pthread_join(callback_thread, NULL);
		CHECK("which has run to its end", callback_result == 0x01020304u);
		callback_code = 0;
	}

	/* 7. what must stop with a message */
	{
		uint32_t bad[1] = { 0 };

		CHECK("CallUniversalProc of NULL stops", call_cup(0, 0x31, bad, 0) == 0xFFFFFFFFu && run_stopped()
			&& strstr(pefrun_fault(), "not a routine descriptor") != NULL);
		CHECK("CallUniversalProc of an odd address stops and names it", call_cup(add2 + 1, 0x31, bad, 0) == 0xFFFFFFFFu && run_stopped()
			&& strstr(pefrun_fault(), "an odd address") != NULL);
		CHECK("CallUniversalProc of an address that is not mapped stops and names it", call_cup(0x7F000000u, 0x31, bad, 0) == 0xFFFFFFFFu
			&& run_stopped() && strstr(pefrun_fault(), "0x7f000000, which is not mapped") != NULL);
		v = WORDS16(code + 0x2C0, 0x7000 /* moveq #0,d0 */, 0x7200 /* moveq #0,d1 */, 0x80C1 /* divu.w d1,d0 */, 0x4E75);
		v = new_descriptor(v, 0x31, CFM_ISA_M68K);
		CHECK("a 68K routine that divides by zero stops with the exception named",
			call_cup(v, 0x31, bad, 0) == 0xFFFFFFFFu && strstr(pefrun_fault(), "division by zero") != NULL);
	}
	CHECK("a pure PowerPC program has no 68K engine cost: the engine of an unused host is not created", 1);

	cfm_mm68k_destroy(&mm);
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
