/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_run.h"

#include <fcntl.h>
#include <pthread.h>
#include <stddef.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include <stdlib.h>

#include "../LaunchCFMApp/cfm_mixedmode.h"
#include "classic_be.h"
#include "classic_callback.h"
#include "classic_cfm.h"
#include "../LaunchCFMApp/cfm_run.h"
#include "classic_cfm68k_load.h"
#include "classic_events.h"
#include "classic_files.h"
#include "classic_driver.h"
#include "classic_init.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_fixconv.h"
#include "classic_toolutil.h"
#include "classic_gestalt.h"
#include "classic_idle_trace.h"
#include "classic_mm.h"
#include "classic_mem.h"
#include "classic_menus.h"
#include "classic_controls.h"
#include "classic_lists.h"
#include "classic_rfork.h"
#include "classic_reshandle.h"
#include "classic_mirror.h"
#include "../LaunchCFMApp/cfm_resfork.h"
#include "../LaunchCFMApp/cfm_upp.h"
#include "classic_strings.h"
#include "classic_trapaddr.h"
#include "classic_zone.h"
#include "classic_windows.h"
#include "classic_callable.h"
#include "classic_dcmp.h"
#include "emu_m68k.h"
#include "classic_trace.h"

/* cfm_launch.h: whether an address is code of a PowerPC fragment. Weak: a host test that links no fragment loader has none. */
extern int cfm_launch_in_code(uint32_t address) __attribute__((weak));

enum { REG_BLOCK_BYTES = CLASSIC_PAGE_SIZE };
enum { NEST_MAX = 8 };
enum { SR_MASK_BITS = 0x0700, SR_MASK_ONE = 0x0100 };  /* the interrupt mask of the status register */
enum { FOREIGN_STACK_BYTES = 0x10000 };  /* the 68k stack of a thread that a Toolbox function calls a routine back from */
  /* 68k routines that Toolbox calls have called back at once (a filter procedure that opens an alert, ...) */

/* The registers and the stack of one thread that runs 68k code. The engine's own thread (the launcher's) has the main state, which runs on the
   application's stack; every other thread that a Toolbox function calls a 68k routine back from has a state of its own (a register block and a
   stack, taken from the host's memory when the thread first needs them) */
struct tstate {
	struct tstate *next;   /* in the list of free states of foreign threads */
	unsigned gen;       /* the generation of the run whose host maps regs and the stack: a state of an earlier run is never reused */
	uint8_t *regs;      /* the register block in guest memory (struct m68k_regs, big-endian) that m68k_run runs: the nested call's while one runs */
	uint32_t regs_at;
	uint32_t stack_top; /* a foreign thread's own 68k stack: where its first routine starts; 0 for the main state */
	unsigned depth;     /* nested calls of 68k routines in progress (run_call68k) */
	struct tstate *anext;  /* in the list of foreign threads that run a routine now (run.active) */
	struct {
		uint8_t *regs;
		uint32_t regs_at;
	} nest[NEST_MAX];   /* their register blocks, mapped when first needed */
};

struct run {
	struct classic_launch *l;
	const struct classic_host *host;
	m68k_ctx *ctx;
	FILE *err;
	const char *path;
	struct tstate main;     /* the state of the thread that runs the application */
	/* One thread runs 68k code at a time. The engine's thread holds `lock` while it runs the engine and serves a trap, and lets go of it
	   while a Toolbox function that a trap calls runs (host_leave/host_enter) and now and then between the slices of its run, so that a
	   routine that a Toolbox thread calls back (a Sound Manager completion or double-back routine) runs in between. */
	pthread_t main_thread;
	pthread_mutex_t lock;
	pthread_t owner;        /* the thread that holds the lock */
	int held;
	volatile int waiting;   /* threads that wait for the lock to run a routine */
	unsigned gen;           /* this run's generation (live_gen when it started) */
	struct tstate *free_states;
	struct tstate *active;  /* the foreign threads that run a routine now, under the lock: with main, the contexts whose interrupt mask run_call68k_irq reads */
	struct classic_mm_pool descriptors;  /* what NewRoutineDescriptor made, for a CFM-68K program, and the descriptors of the init and term routines of its fragments */
	/* The Code Fragment Manager's API for the program (C7), made on its first call: the host the fragments are prepared with and the connections. The
	   adapter must outlive the connections, so it lives here, not in classic_launch_prepare. */
	struct classic_cfm68k_adapter cfm_adapter;
	struct classic_cfm cfm;
	int cfm_ready;
	unsigned ppc_refusals_said;  /* the refusals of PowerPC fragments (24-bit addressing) the run has told of */
	/* The thunks a PowerPC routine that 68k code calls is entered through (cfm_upp.h): a native call with r3 to r10 that loads the routine's
	   transition vector, made on the first such call over the launcher's PowerPC host (classic_launch.ppc_host) */
	struct cfm_upp ppc_upp;
	int ppc_upp_ready;
	/* The 68K side of the Mixed Mode of the PowerPC code the program loaded (cfm_host.route_mixed_mode_68k): its 68k routines run on this engine */
	struct cfm_mm68k_ops mm68k;
	int mm68k_routed;
	int term_started;       /* the application's term routine has been called (or is being): a quit inside it does not call it again */
	volatile int ended;     /* the run is over: a routine that waits to run (run_call68k_irq) gives up, under the lock */
	/* The application's resource fork as the check-load vector shows it (classic_run.c, "the Resource Manager's check-load vector") */
	struct checkload {
		int state;              /* 0: not made yet, 1: made, -1: there is no fork to show */
		uint8_t *fork;
		size_t length;
		struct classic_rfork file;
		uint32_t map_handle;    /* the handle of the copy of the map, in the system heap */
		uint32_t mark;          /* the file mark of the Read calls on its file reference number */
		uint32_t loading[NEST_MAX];  /* the handles whose load is running the routine in the vector */
		unsigned nloading;
		uint32_t default_stub;  /* the address of the vector's own routine, 0 before it is looked up */
	} cl;
	/* The traps that had no routine in this run, when DARLING_M68K_UNSERVED=report (the untranslated-trap report) */
	struct unserved {
		uint32_t stub;          /* the stub's index */
		uint16_t word;
		uint32_t count;
		uint32_t first;         /* the address of the trap instruction, or of the stub when the stack does not tell */
		int at_stub;            /* first is the stub's address */
		char where[48];         /* the first call's place, formatted when it happened (the loaded segments change) */
	} *unserved;
	unsigned nunserved, unserved_cap;
	int report_unserved, unserved_printed;
	/* the last traps served, for the report of a run that ends on an error: the stub, the address after the trap word, and D0 and A0
	   as the program passed them (a selector, a pointer) */
	struct recent {
		uint32_t stub, ret, d0, a0;
	} recent[8];
	unsigned nrecent;
	struct tstate *serving; /* the state that serves the trap now (the engine's thread's), for a routine of the loader that runs the program's code */
};

static uint32_t engine_model(enum classic_model m)
{
	switch (m) {
	case CLASSIC_MODEL_68000: return M68K_MODEL_68000;
	case CLASSIC_MODEL_68010: return M68K_MODEL_68010;
	case CLASSIC_MODEL_68020: return M68K_MODEL_68020;
	case CLASSIC_MODEL_68040: return M68K_MODEL_68040;
	default: return M68K_MODEL_68030;
	}
}

static uint32_t reg32(const struct tstate *t, uint32_t off)
{
	return classic_get32(t->regs + off);
}

/* An address of the application for a report: "0x00829004", and "0x00829004 (CODE 1:0x0004)" when it is in a loaded code segment (the
   offset counts as the jump table's do, classic_segload_locate), which is what a person looks up in the application's own code */
/* The bytes of registers (D1, D2, A1, A2, A0, SR and a word) the dispatcher of classic_dispatch.s keeps on the stack above the return address of the call of an OS trap's stub */
#define CLASSIC_DISPATCH_SAVED 28

static const char *where(const struct run *r, uint32_t pc, char *buf, size_t cap)
{
	int16_t id;
	uint32_t offset;

	if (classic_segload_locate(&r->l->seg, pc, &id, &offset))
		snprintf(buf, cap, "0x%08x (CODE %d:0x%04x)", pc, id, offset);
	else
		snprintf(buf, cap, "0x%08x", pc);
	return buf;
}

static int stop(struct run *r, const char *what, uint32_t pc)
{
	char at[48];

	fprintf(r->err, "LaunchCFMApp: %s: %s at pc %s\n", r->path, what, where(r, pc, at, sizeof at));
	return CLASSIC_EXIT_FAILURE;
}

/* The trap word of a Toolbox stub is the stub's; an OS trap's is in the low half of D1, which the dispatcher sets
   (Operating System Utilities, Trap Manager) */
static uint16_t trap_word(const struct tstate *t, const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_TOOLBOX ? st->word : (uint16_t)reg32(t, offsetof(struct m68k_regs, d) + 4);
}

static int is_trapaddr(const struct classic_stub *st)
{
	static const char *const names[] = { "GetTrapAddress", "GetOSTrapAddress", "GetToolTrapAddress", "SetTrapAddress",
		"SetOSTrapAddress", "SetToolTrapAddress" };
	size_t i;

	for (i = 0; st->kind == CLASSIC_STUB_OS && st->name != NULL && i < sizeof names / sizeof names[0]; i++)
		if (!strcmp(st->name, names[i]))
			return 1;
	return 0;
}

/* The Trap Manager's address calls (GetTrapAddress, SetTrapAddress and their newOS and newTool variants) read and write the trap
   tables of the image; the registers are D0, D1 and A0 (classic_trapaddr.h). 1 when served, 0 when the call cannot be (reported). */
static int serve_trapaddr(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;
	struct classic_trapaddr_regs ta = { cg_d(regs, 0), cg_d(regs, 1), cg_a(regs, 0) };
	enum classic_trapaddr_result res = classic_trapaddr(&r->l->img, &ta);

	if (res != CLASSIC_TRAPADDR_OK) {
		fprintf(r->err, "LaunchCFMApp: %s: %s with the trap word 0x%04x is not a call the Trap Manager documents\n", r->path, st->name,
			ta.d1 & 0xFFFFu);
		return -2;
	}
	cg_set_d(regs, 0, ta.d0);
	cg_set_a(regs, 0, ta.a0);
	cg_rts(&env, regs, 0);
	return 1;
}

/* The traps of the string comparison and upper-casing (classic_strings.h): the Pascal functions of CarbonCore behind them */
static int is_strings(const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_OS && st->name != NULL
		&& (!strcmp(st->name, "EqualString") || !strcmp(st->name, "RelString") || !strcmp(st->name, "UpperString"));
}

static int carbon_equal(const uint8_t *a, const uint8_t *b, int case_sens, int diac_sens)
{
	static unsigned char (*fn)(const uint8_t *, const uint8_t *, unsigned char, unsigned char);

	if (!fn)
		fn = (unsigned char (*)(const uint8_t *, const uint8_t *, unsigned char, unsigned char))classic_glue_import("EqualString");
	return fn(a, b, (unsigned char)case_sens, (unsigned char)diac_sens) != 0;
}

static int carbon_rel(const uint8_t *a, const uint8_t *b, int case_sens, int diac_sens)
{
	static int16_t (*fn)(const uint8_t *, const uint8_t *, unsigned char, unsigned char);

	if (!fn)
		fn = (int16_t (*)(const uint8_t *, const uint8_t *, unsigned char, unsigned char))classic_glue_import("RelString");
	return fn(a, b, (unsigned char)case_sens, (unsigned char)diac_sens);
}

static void carbon_upper(uint8_t *s, int diac_sens)
{
	static void (*fn)(uint8_t *, unsigned char);

	if (!fn)
		fn = (void (*)(uint8_t *, unsigned char))classic_glue_import("UpperString");
	fn(s, (unsigned char)diac_sens);
}

/* The Binary-Decimal Conversion Package, selectors 0 and 1 of _Pack7 (Inside Macintosh: Text, chapter 5): NumToString takes the number in D0 and
   the address of the string in A0; StringToNum takes the address of the string in A0 and returns the number in D0. The selector is the word
   on top of the stack, which the trap pops. The two selectors of the Standard Apple Numerics Environment's scanner and formatter (2 to 4) are
   DecStr68K's, which the engine serves itself. */
static int is_fixconv(const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_TOOLBOX && st->name != NULL && (!strcmp(st->name, "Fix2X") || !strcmp(st->name, "Frac2X") || !strcmp(st->name, "R_X2Fix") || !strcmp(st->name, "R_X2Frac"));
}

/* _Microseconds (0xA193), the Time Manager's microsecond clock: the 64-bit count since the system started comes back in registers, the high long in
   A0 and the low long in D0 (the inline code of the Time Manager's interface pops the caller's UnsignedWide pointer and stores A0 then D0 through it).
   The count is Darling's Microseconds of CarbonCore; no other register changes. */
static int is_microseconds(const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_OS && st->name != NULL && !strcmp(st->name, "Microseconds");
}

static int serve_microseconds(struct run *r, struct tstate *t)
{
	static void (*fn)(uint64_t *);
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;
	uint64_t count = 0;

	if (!fn)
		fn = (void (*)(uint64_t *))classic_glue_import("Microseconds");
	fn(&count);
	cg_set_a(regs, 0, (uint32_t)(count >> 32));
	cg_set_d(regs, 0, (uint32_t)count);
	cg_rts(&env, regs, 0);
	return 1;
}

/* _StackSpace (0xA065): the bytes between the caller's stack pointer and the end of the application heap, ApplLimit (Inside Macintosh: Memory, "Stack
   Space"); the result is in D0. The caller's stack pointer is the one the trap instruction found: above the return address the dispatcher's stub
   was called with and the registers it saved (trap_site). */
static int is_stackspace(const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_OS && st->name != NULL && !strcmp(st->name, "StackSpace");
}

static int serve_stackspace(struct run *r, struct tstate *t)
{
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;
	uint32_t sp = cg_a(regs, 7) + CLASSIC_DISPATCH_SAVED + 4, limit = classic_LMGetApplLimit(&r->l->lm);

	cg_set_d(regs, 0, sp > limit ? sp - limit : 0);
	cg_rts(&env, regs, 0);
	return 1;
}

static int is_toolutil(const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_TOOLBOX && st->name != NULL && !strcmp(st->name, "LongMul");
}

static double carbon_fix2x(int32_t fixed)
{
	static double (*fn)(int32_t);

	if (!fn)
		fn = (double (*)(int32_t))classic_glue_import("Fix2X");
	return fn(fixed);
}

static double carbon_frac2x(int32_t fract)
{
	static double (*fn)(int32_t);

	if (!fn)
		fn = (double (*)(int32_t))classic_glue_import("Frac2X");
	return fn(fract);
}

static int32_t carbon_x2fix(double value)
{
	static int32_t (*fn)(double);

	if (!fn)
		fn = (int32_t (*)(double))classic_glue_import("X2Fix");
	return fn(value);
}

static int32_t carbon_x2frac(double value)
{
	static int32_t (*fn)(double);

	if (!fn)
		fn = (int32_t (*)(double))classic_glue_import("X2Frac");
	return fn(value);
}

static int is_pack7(const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_TOOLBOX && st->name != NULL && !strcmp(st->name, "Pack7");
}

static int serve_pack7(struct run *r, struct tstate *t)
{
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;
	uint8_t *sp = cg_host(&env, cg_a(regs, 7));
	uint16_t selector = classic_get16(sp + 4);
	uint8_t *text = cg_ptr(&env, cg_a(regs, 0));

	if (selector > 1 || text == NULL)
		return 0;
	if (selector == 0) {
		static void (*fn)(int32_t, uint8_t *);

		if (!fn)
			fn = (void (*)(int32_t, uint8_t *))classic_glue_import("NumToString");
		fn((int32_t)cg_d(regs, 0), text);
	} else {
		static void (*fn)(const uint8_t *, int32_t *);
		int32_t number = 0;

		if (!fn)
			fn = (void (*)(const uint8_t *, int32_t *))classic_glue_import("StringToNum");
		fn(text, &number);
		cg_set_d(regs, 0, (uint32_t)number);
	}
	cg_rts(&env, regs, 2);   /* the selector word is above the return address: pop it with the return */
	return 1;
}

/* _Secs2Date (0xA9C6) and _Date2Secs (0xA9C7), the date conversions of the Operating System Utilities (Inside Macintosh: Operating System Utilities, "Date and
   Time Operations"): they take their parameters in registers although their trap words are Toolbox ones. Secs2Date: D0 the seconds since midnight, January 1,
   1904, A0 the address of a DateTimeRec (year, month, day, hour, minute, second and day of the week, seven words), which it fills in. Date2Secs: A0 the address
   of a DateTimeRec; D0 the seconds. The conversions are Darling's SecondsToDate and DateToSeconds; no other register changes. */
static int is_date(const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_TOOLBOX && st->name != NULL && (!strcmp(st->name, "SecondsToDate") || !strcmp(st->name, "DateToSeconds"));
}

static int serve_date(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;
	void *record = cg_ptr(&env, cg_a(regs, 0));

	if (record == NULL) {
		fprintf(r->err, "LaunchCFMApp: %s: %s with A0 = 0x%08x, which is not guest memory\n", r->path, st->name, cg_a(regs, 0));
		return -2;
	}
	if (!strcmp(st->name, "SecondsToDate")) {
		static void (*fn)(uint32_t, void *);

		if (!fn)
			fn = (void (*)(uint32_t, void *))classic_glue_import("SecondsToDate");
		fn(cg_d(regs, 0), record);
	} else {
		static void (*fn)(void *, uint32_t *);
		uint32_t seconds = 0;

		if (!fn)
			fn = (void (*)(void *, uint32_t *))classic_glue_import("DateToSeconds");
		fn(record, &seconds);
		cg_set_d(regs, 0, seconds);
	}
	cg_rts(&env, regs, 0);
	return 1;
}

/* _Launch (the Process Manager's LaunchApplication, trap word 0xA9F2) and _Chain (0xA9F3), the Segment Loader's start of another application
   (Inside Macintosh: Processes, "LaunchApplication"; Operating System Utilities, "Launch" and "Chain", whose block this is):
   - A0 points to the extended launch parameter block (launchBlockID extendedBlock at offset 6, launchEPBLength 32 at 8, launchControlFlags at 14, the
     FSSpec's address at 16, launchProcessSN at 20) or, in the old form _Launch and _Chain take, to a pointer to the file's Pascal name (and a word the
     call does not use), a file of the default volume and directory;
   - the application is started by Darling's LaunchApplication (HIServices, on LaunchServices) and the call's result is in D0;
   - a launch that succeeds ends the calling application unless the extended block has launchContinue set; _Chain never returns. The program
     ends as ExitToShell ends it (the run loop's exit), so its termination routines run. */
enum { LAUNCH_EXTENDED_BLOCK = 0x4C43, LAUNCH_EXTENDED_LENGTH = 32, LAUNCH_CONTINUE = 0x4000, LAUNCH_PARAM_ERR = -50, LAUNCH_UNIMP_ERR = -4 };

static int is_launch(const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_TOOLBOX && st->name != NULL && (!strcmp(st->name, "LaunchApplication") || !strcmp(st->name, "Chain"));
}

#if !__LP64__
/* The host's LaunchParamBlockRec (HIServices/Processes.h): two-byte alignment, a 32-bit pointer */
#pragma pack(push, 2)
struct host_launch_block {
	uint32_t reserved1;
	uint16_t reserved2, block_id;
	uint32_t length;
	uint16_t file_flags, control_flags;
	void *spec;
	uint32_t psn_high, psn_low;
	uint32_t preferred, minimum, available;
	void *parameters;
};
#pragma pack(pop)

/* 1 and the host's FSSpec of the application the block names, in spec (70 bytes: a word, a long and a 64-byte name, in the host's byte order);
   0 with the error in *err */
static int launch_spec(const struct classic_glue_env *env, const uint8_t *block, int old_form, uint8_t *spec, int16_t *err)
{
	const uint8_t *guest;
	int16_t volume;
	int32_t dir;

	memset(spec, 0, 70);
	if (old_form) {
		static int16_t (*make)(int16_t, int32_t, const uint8_t *, void *);
		const uint8_t *name = cg_ptr(env, classic_get32(block));

		if (name == NULL) {
			*err = LAUNCH_PARAM_ERR;
			return 0;
		}
		if (!make)
			make = (int16_t (*)(int16_t, int32_t, const uint8_t *, void *))classic_glue_import("FSMakeFSSpec");
		*err = make(0, 0, name, spec);
		return *err == 0;
	}
	guest = cg_ptr(env, classic_get32(block + 16));
	if (guest == NULL) {
		*err = LAUNCH_PARAM_ERR;
		return 0;
	}
	volume = (int16_t)classic_get16(guest);
	dir = (int32_t)classic_get32(guest + 2);
	memcpy(spec, &volume, 2);
	memcpy(spec + 2, &dir, 4);
	memcpy(spec + 6, guest + 6, 64);
	return 1;
}

static int serve_launch(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	static int16_t (*launch)(void *);
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;
	const int chain = !strcmp(st->name, "Chain");
	uint8_t *block = cg_ptr(&env, cg_a(regs, 0));
	uint8_t spec[70];
	struct host_launch_block host;
	int old_form, finish = 0;
	int16_t err = 0;

	if (block == NULL) {
		err = LAUNCH_PARAM_ERR;
	} else {
		old_form = chain || !(classic_get16(block + 6) == LAUNCH_EXTENDED_BLOCK && classic_get32(block + 8) == LAUNCH_EXTENDED_LENGTH);
		if (launch_spec(&env, block, old_form, spec, &err)) {
			memset(&host, 0, sizeof host);
			host.block_id = LAUNCH_EXTENDED_BLOCK;
			host.length = LAUNCH_EXTENDED_LENGTH;
			host.control_flags = old_form ? 0 : classic_get16(block + 14);
			host.spec = spec;
			if (!launch)
				launch = (int16_t (*)(void *))classic_glue_import("LaunchApplication");
			err = launch(&host);
			if (err == 0) {
				if (!old_form) {
					classic_put32(block + 20, host.psn_high);
					classic_put32(block + 24, host.psn_low);
				}
				finish = chain || old_form || !(host.control_flags & LAUNCH_CONTINUE);
			}
		}
	}
	cg_set_d(regs, 0, (uint32_t)(int32_t)err);
	cg_rts(&env, regs, 0);
	return finish ? -1 : 1;
}
#else
static int serve_launch(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;

	(void)st;
	cg_set_d(regs, 0, (uint32_t)(int32_t)LAUNCH_UNIMP_ERR);  /* FSSpec and the launch block are 32-bit interfaces */
	cg_rts(&env, regs, 0);
	return 1;
}
#endif

static int is_memutil(const struct classic_stub *st)
{
	static const char *const names[] = { "HandToHand", "PtrToHand", "PtrToXHand", "HandAndHand", "PtrAndHand" };
	size_t i;

	for (i = 0; st->kind == CLASSIC_STUB_TOOLBOX && st->name != NULL && i < sizeof names / sizeof names[0]; i++)
		if (!strcmp(st->name, names[i]))
			return 1;
	return 0;
}

static int serve_strings(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	static const struct classic_strings_ops ops = { carbon_equal, carbon_rel, carbon_upper };
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;

	if (!classic_strings(&env, regs, trap_word(t, st), &ops)) {
		fprintf(r->err, "LaunchCFMApp: %s: %s with the trap word 0x%04x is not a call the Text Utilities document\n", r->path, st->name,
			trap_word(t, st));
		return -2;
	}
	cg_rts(&env, regs, 0);
	return 1;
}

enum { CFM_DISPATCH_TRAP_WORD = 0xAA5A };  /* _CodeFragmentDispatch */
enum { MM_DISPATCH_TRAP_WORD = 0xAA59 };   /* _MixedModeDispatch */

static int serve_modeswitch(struct run *r, struct tstate *t);
static int serve_mm_dispatch(struct run *r, struct tstate *t);
static int serve_cfm(struct run *r, struct tstate *t);
static int serve_standard_ldef(struct run *r, struct tstate *t, const struct classic_stub *st);
static int serve_app_package(struct run *r, struct tstate *t, const struct classic_stub *st);
static int serve_standard_cdef(struct run *r, struct tstate *t, const struct classic_stub *st);
static int serve_standard_mdef(struct run *r, struct tstate *t, const struct classic_stub *st);
static int serve_gestalt_register(struct run *r, struct tstate *t, const struct classic_stub *st);
static int serve_mm_import(struct run *r, struct tstate *t, const struct classic_stub *st);

/* 1 when the stub was served, 0 when nothing serves it (reported by the caller), -1 for an exit, -2 for a failure already reported */
static int resource_stub_serve(struct run *r, struct tstate *t, const struct classic_stub *st);
static int serve_checkload_read(struct run *r, struct tstate *t, const struct classic_stub *st);
static int serve_resource(struct run *r, struct tstate *t, const struct classic_stub *st);

static void remember_trap(struct run *r, const struct tstate *t, const struct classic_stub *st, uint32_t n);

static int serve_native(struct run *r, struct tstate *t, uint32_t n)
{
	struct classic_launch *l = r->l;
	const struct classic_stub *st;
	struct classic_error e;
	const struct classic_glue *g;
	const struct classic_glue_env env = l->env;

	if (n >= l->img.nstubs)
		return 0;
	st = &l->img.stubs[n];
	if (t == &r->main)
		r->serving = t;
	if (st->name != NULL && (st->kind == CLASSIC_STUB_TOOLBOX || st->kind == CLASSIC_STUB_OS))
		remember_trap(r, t, st, n);
	switch (classic_segload_serve(&l->seg, st, t->regs, &e)) {
	case CLASSIC_NATIVE_DONE:
		return 1;
	case CLASSIC_NATIVE_EXIT:
		return -1;
	case CLASSIC_NATIVE_FAILED:
		fprintf(r->err, "LaunchCFMApp: %s: %s\n", r->path, e.message);
		return -2;
	case CLASSIC_NATIVE_UNHANDLED:
		break;
	}
	if (st->kind == CLASSIC_STUB_IMPORT)
		return serve_mm_import(r, t, st);
	if (st->kind != CLASSIC_STUB_TOOLBOX && st->kind != CLASSIC_STUB_OS)
		return 0;
	if (st->kind == CLASSIC_STUB_TOOLBOX && st->word == CFM_RD_TRAP_WORD)
		return serve_modeswitch(r, t);
	if (st->kind == CLASSIC_STUB_TOOLBOX && st->word == CFM_DISPATCH_TRAP_WORD)
		return serve_cfm(r, t);
	if (st->kind == CLASSIC_STUB_TOOLBOX && st->word == MM_DISPATCH_TRAP_WORD)
		return serve_mm_dispatch(r, t);
	if (is_trapaddr(st))
		return serve_trapaddr(r, t, st);
	if (is_strings(st))
		return serve_strings(r, t, st);
	if (is_date(st))
		return serve_date(r, t, st);
	if (is_launch(st))
		return serve_launch(r, t, st);
	if (is_pack7(st) && serve_pack7(r, t))
		return 1;
	if (is_fixconv(st)) {
		static const struct classic_fixconv_ops fops = { carbon_fix2x, carbon_frac2x, carbon_x2fix, carbon_x2frac };

		if (classic_fixconv(&env, (struct classic_regs *)t->regs, trap_word(t, st), &fops))
			return 1;
	}
	if (is_microseconds(st))
		return serve_microseconds(r, t);
	if (is_toolutil(st) && classic_toolutil(&env, (struct classic_regs *)t->regs, trap_word(t, st)))
		return 1;
	if (is_stackspace(st))
		return serve_stackspace(r, t);
	if (is_memutil(st)) {
		classic_memutil(st->name, (struct classic_regs *)t->regs);
		cg_rts(&env, (struct classic_regs *)t->regs, 0);
		return 1;
	}
	/* the packages are built into Darling: InitPack(packID) and InitAllPacks (Inside Macintosh volume I, Package Manager) have nothing to load, and
	   InitPack's one parameter is popped */
	if (st->kind == CLASSIC_STUB_TOOLBOX && !strcmp(st->name, "InitPack")) {
		cg_rts(&env, (struct classic_regs *)t->regs, 2);
		return 1;
	}
	if (st->kind == CLASSIC_STUB_TOOLBOX && !strcmp(st->name, "InitAllPacks")) {
		cg_rts(&env, (struct classic_regs *)t->regs, 0);
		return 1;
	}
	if (st->kind == CLASSIC_STUB_TOOLBOX && !strcmp(st->name, "InitDialogs")) {
		/* nothing to start in Darling; the one parameter, the resume procedure, is never called: it is popped */
		cg_rts(&env, (struct classic_regs *)t->regs, 4);
		return 1;
	}
	if (resource_stub_serve(r, t, st) || serve_checkload_read(r, t, st) || serve_standard_ldef(r, t, st)
		|| serve_standard_cdef(r, t, st) || serve_standard_mdef(r, t, st) || serve_app_package(r, t, st))
		return 1;
	switch (serve_resource(r, t, st)) {
	case 1:
		return 1;
	case -3:
		return 0;
	default:
		break;
	}
	if (serve_gestalt_register(r, t, st))
		return 1;
	g = classic_mirror_call(&l->mirror, &env, trap_word(t, st), (struct classic_regs *)t->regs);
	return g != NULL;
}

/* The application's guest memory at addr, 4 bytes, read through the image; NULL outside it (a foreign thread's stack is not in the image) */
static const uint8_t *guest_word(const struct run *r, uint32_t addr)
{
	return addr <= UINT32_MAX - 4 ? classic_image_at(&r->l->img, addr, 4) : NULL;
}

/* The address of the trap instruction that reached a trap's native stub, for a report: the stub's own pc says nothing. A Toolbox trap
   enters its stub by RTS from the dispatcher, with the trap's return address on top of the stack; an OS trap's stub is called by the
   dispatcher (classic_dispatch.s), which has pushed D1, D2, A1, A2 and A0, SR and one more word, so the return address is 28 bytes up. The
   return address is the address after the trap word. 0 when the stack does not tell or there is no trap word
   there, in the image, in a loaded segment or in a 24-bit application's zone (a JSR to the stub, a trap that popped its own return address). */
static uint32_t trap_site(const struct run *r, const struct tstate *t, const struct classic_stub *st)
{
	const struct classic_image *img = &r->l->img;
	uint32_t sp = reg32(t, offsetof(struct m68k_regs, a) + 4 * 7), dispatcher = img->support.address + CLASSIC_DISPATCH_OFFSET;
	const uint8_t *p = guest_word(r, sp);
	uint32_t ret, offset;
	uint8_t *w;
	int16_t id;

	if (p == NULL)
		return 0;
	ret = classic_get32(p);
	if (st->kind == CLASSIC_STUB_OS && ret >= dispatcher && ret - dispatcher < CLASSIC_DISPATCH_SIZE) {
		p = guest_word(r, sp + CLASSIC_DISPATCH_SAVED);
		if (p == NULL)
			return 0;
		ret = classic_get32(p);
	}
	if (ret < 2)
		return 0;
	w = classic_image_at(img, ret - 2, 2);
	if (w == NULL && (classic_segload_locate(&r->l->seg, ret - 2, &id, &offset) || classic_mem_in_zone(&r->l->mem, ret - 2)))
		w = cg_host(&r->l->env, ret - 2);
	return w != NULL && (classic_get16(w) & 0xF000) == 0xA000 ? ret - 2 : 0;
}

/* The pc that an exception stacked, from the frame the engine pushed at the stack pointer of the stub of the vector: the status register
   is at 0 and the pc at 2 (a 68010 and later add a format word after the pc). The dispatcher ends at the stub of vector 10 with the frame
   it made (classic_dispatch.s: status register, a word, pc), so the pc of an A-line instruction in user mode is at 4. The engine does not
   raise the address and bus errors (vectors 2 and 3, whose 68000 frame differs: MOIRA_EMULATE_ADDRESS_ERROR is off), so they are not
   handled here. 0 when the stack is not readable. */
static uint32_t exception_pc(const struct run *r, const struct tstate *t, unsigned vector)
{
	uint32_t sp = reg32(t, offsetof(struct m68k_regs, a) + 4 * 7), off = vector == CLASSIC_LINE_A_VECTOR ? 4 : 2;
	const uint8_t *p = sp <= UINT32_MAX - off ? guest_word(r, sp + off) : NULL;

	return p != NULL ? classic_get32(p) : 0;
}

/* Keeps the trap that reached a native stub among the last ones; the return address is found as trap_site finds it. */
static void remember_trap(struct run *r, const struct tstate *t, const struct classic_stub *st, uint32_t n)
{
	uint32_t sp = reg32(t, offsetof(struct m68k_regs, a) + 4 * 7), dispatcher, ret;
	const uint8_t *p = guest_word(r, sp);

	if (p == NULL)
		return;
	ret = classic_get32(p);
	dispatcher = r->l->img.support.address + CLASSIC_DISPATCH_OFFSET;
	if (st->kind == CLASSIC_STUB_OS && ret >= dispatcher && ret - dispatcher < CLASSIC_DISPATCH_SIZE) {
		p = guest_word(r, sp + CLASSIC_DISPATCH_SAVED);
		ret = p != NULL ? classic_get32(p) : 0;
	}
	/* at the stub D0 and A0 are still what the program passed */
	r->recent[r->nrecent % 8] = (struct recent){ n, ret, reg32(t, offsetof(struct m68k_regs, d)),
		reg32(t, offsetof(struct m68k_regs, a)) };
	r->nrecent++;
}

/* Whether the two bytes at a host address can be read: the kernel refuses to copy from an address that cannot. */
static int readable_word(const void *p)
{
	int fds[2], ok;

	if (pipe(fds) != 0)
		return 0;
	ok = write(fds[1], p, 2) == 2;
	close(fds[0]);
	close(fds[1]);
	return ok;
}

/* The count words at a guest address, as far as they can be read, in text. */
static const char *words_at(const struct run *r, uint32_t address, unsigned count, char *line, size_t cap)
{
	size_t used = 0;
	unsigned i;

	for (i = 0; i < count; i++) {
		const uint32_t at = address + 2 * i;
		const uint8_t *p = classic_image_at(&r->l->img, at, 2);

		if (p == NULL)
			p = cg_host(&r->l->env, at);
		if (p == NULL || !readable_word(p))
			break;
		used += snprintf(line + used, cap - used, " %04x", classic_get16(p));
	}
	return used ? line : " not readable";
}

/* What a run that the program cannot go on with leaves to be found out by: the instruction words at the pc, the registers and the
   last traps. */
static void report_state(struct run *r, struct tstate *t, uint32_t pc)
{
	const uint32_t sp = reg32(t, offsetof(struct m68k_regs, a) + 4 * 7);
	char line[256], at[48];
	size_t used;
	unsigned i, count = r->nrecent < 8 ? r->nrecent : 8;

	if (pc >= 16)
		fprintf(r->err, "  instruction words before 0x%08x:%s\n", pc, words_at(r, pc - 16, 8, line, sizeof line));
	fprintf(r->err, "  instruction words at 0x%08x:%s\n", pc, words_at(r, pc, 8, line, sizeof line));
	for (i = 0; i < 16; i += 8) {
		unsigned k;

		used = 0;
		for (k = 0; k < 8; k++)
			used += snprintf(line + used, sizeof line - used, " %08x",
				reg32(t, offsetof(struct m68k_regs, d) + 4 * (i + k)));
		fprintf(r->err, "  %s:%s\n", i ? "A0-A7" : "D0-D7", line);
	}
	/* an exception's frame and the return addresses above it */
	fprintf(r->err, "  stack at A7:%s\n", words_at(r, sp, 24, line, sizeof line));
	for (i = 0; i < count; i++) {
		const struct recent *last = &r->recent[(r->nrecent - count + i) % 8];

		const uint8_t *word = NULL;

		if (last->stub >= r->l->img.nstubs || r->l->img.stubs[last->stub].name == NULL)
			continue;
		if (last->ret >= 2) {
			word = classic_image_at(&r->l->img, last->ret - 2, 2);
			if (word == NULL)
				word = cg_host(&r->l->env, last->ret - 2);
		}
		/* as for trap_site: a place is named only where a trap word stands */
		if (word != NULL && readable_word(word) && (classic_get16(word) & 0xF000) == 0xA000)
			fprintf(r->err, "  trap %s from %s (D0=0x%08x A0=0x%08x)\n", r->l->img.stubs[last->stub].name,
				where(r, last->ret - 2, at, sizeof at), last->d0, last->a0);
		else
			fprintf(r->err, "  trap %s (D0=0x%08x A0=0x%08x)\n", r->l->img.stubs[last->stub].name, last->d0, last->a0);
	}
}

static void report_stub(struct run *r, struct tstate *t, uint32_t n)
{
	const struct classic_launch *l = r->l;
	const struct classic_stub *st = n < l->img.nstubs ? &l->img.stubs[n] : NULL;
	uint32_t pc = reg32(t, offsetof(struct m68k_regs, pc)), site;
	char at[48];

	if (st != NULL && st->kind == CLASSIC_STUB_VECTOR) {
		site = exception_pc(r, t, st->index);
		if (site != 0)
			fprintf(r->err, "LaunchCFMApp: %s: the application took exception vector %u at pc %s, which nothing handles\n", r->path,
				st->index, where(r, site, at, sizeof at));
		else
			fprintf(r->err, "LaunchCFMApp: %s: the application took exception vector %u (stub pc 0x%08x), which nothing handles\n",
				r->path, st->index, pc);
	} else if (st != NULL && st->name != NULL && (site = trap_site(r, t, st)) != 0)
		fprintf(r->err, "LaunchCFMApp: %s: the trap %s is not served yet (pc %s)\n", r->path, st->name, where(r, site, at, sizeof at));
	else if (st != NULL && st->name != NULL)
		fprintf(r->err, "LaunchCFMApp: %s: the trap %s is not served yet (stub pc 0x%08x)\n", r->path, st->name, pc);
	else
		fprintf(r->err, "LaunchCFMApp: %s: native stub %u has no routine (pc 0x%08x)\n", r->path, n, pc);
	/* the pc of interest: that of the exception, or the trap's */
	site = st != NULL && st->kind == CLASSIC_STUB_VECTOR ? exception_pc(r, t, st->index)
		: st != NULL && st->name != NULL ? trap_site(r, t, st) : 0;
	report_state(r, t, site != 0 ? site : pc);
}


/* The untranslated-trap report. With DARLING_M68K_UNSERVED=report a call of a trap that has no routine is answered the way a trap that is
   not implemented is on a Mac (the OS error unimpErr, -4, in D0; the stub returns with no argument removed from the stack, since which
   arguments the trap takes is not known) and is counted, so that one run names every trap the program needs that is not served. The
   program may misbehave after the first Toolbox trap it gets this way, since the arguments stay on the stack. Reports nothing without
   the variable. Returns 1 when the trap was counted and the run goes on. */
static int note_unserved(struct run *r, struct tstate *t, uint32_t n)
{
	const struct classic_launch *l = r->l;
	const struct classic_stub *st = n < l->img.nstubs ? &l->img.stubs[n] : NULL;
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = l->env;
	uint32_t site;
	unsigned i;

	if (!r->report_unserved || st == NULL || st->name == NULL || (st->kind != CLASSIC_STUB_TOOLBOX && st->kind != CLASSIC_STUB_OS))
		return 0;
	for (i = 0; i < r->nunserved && r->unserved[i].stub != n; i++)
		;
	if (i == r->nunserved) {
		struct unserved *u;

		if (r->nunserved == r->unserved_cap) {
			unsigned cap = r->unserved_cap ? 2 * r->unserved_cap : 32;
			void *p = realloc(r->unserved, cap * sizeof *r->unserved);

			if (p == NULL)
				return 0;
			r->unserved = p;
			r->unserved_cap = cap;
		}
		u = &r->unserved[r->nunserved++];
		memset(u, 0, sizeof *u);
		u->stub = n;
		u->word = trap_word(t, st);
		site = trap_site(r, t, st);
		u->at_stub = site == 0;
		u->first = site != 0 ? site : reg32(t, offsetof(struct m68k_regs, pc));
		if (site != 0)
			where(r, site, u->where, sizeof u->where);
		else
			snprintf(u->where, sizeof u->where, "stub pc 0x%08x", u->first);
	}
	r->unserved[i].count++;
	cg_set_d(regs, 0, (uint32_t)(int32_t)-4);  /* unimpErr */
	cg_rts(&env, regs, 0);
	return 1;
}

/* Prints the report of note_unserved once, when the run ends: one line per trap, in the order they were first met */
static void print_unserved(struct run *r)
{
	unsigned i;

	if (r->unserved_printed || r->nunserved == 0)
		return;
	r->unserved_printed = 1;
	fprintf(r->err, "LaunchCFMApp: %s: %u trap%s had no routine in this run (trap word, name, calls, first call):\n", r->path, r->nunserved,
		r->nunserved == 1 ? "" : "s");
	for (i = 0; i < r->nunserved; i++) {
		const struct unserved *u = &r->unserved[i];

		fprintf(r->err, "LaunchCFMApp: %s:   0x%04X %s %u %s\n", r->path, u->word, r->l->img.stubs[u->stub].name, u->count, u->where);
	}
}

/* ---- the engine lock ---- */

static int engine_held_by_me(struct run *r)
{
	return r->held && pthread_equal(r->owner, pthread_self());
}

static void engine_lock(struct run *r)
{
	CLASSIC_ZONE_NOT_HELD();
	pthread_mutex_lock(&r->lock);
	r->owner = pthread_self();
	r->held = 1;
}

static void engine_unlock(struct run *r)
{
	r->held = 0;
	pthread_mutex_unlock(&r->lock);
}

/* Takes the lock for the thread that runs the application again, after it let go of it for a slice or a trap: when a thread waits to run a
   routine, it goes first. A mutex does not hand over to a waiter that comes late: the thread that runs the application lets go and takes the
   lock again within a few instructions, so a waiter that is asleep on it would never be woken in time. */
static void engine_relock(struct run *r)
{
	while (r->waiting)
		usleep(50);
	engine_lock(r);
}

/* Lets a thread that waits to run a routine in: the engine's thread calls this between two slices of its run */
static void engine_yield(struct run *r)
{
	if (r->waiting) {
		engine_unlock(r);
		engine_relock(r);
	}
}

/* The Toolbox function of a trap runs without the lock (classic_glue_env host_leave/host_enter): it may wait for a thread that is calling a
   routine back (SndDisposeChannel waits for the channel's thread), and that thread needs the lock to run the routine */
static void host_leave(void *ctx)
{
	struct run *r = ctx;

	if (engine_held_by_me(r))
		engine_unlock(r);
}

static int host_held(void *ctx)
{
	return engine_held_by_me(ctx);
}

static void host_enter(void *ctx)
{
	struct run *r = ctx;

	if (engine_held_by_me(r))
		return;
	if (pthread_equal(pthread_self(), r->main_thread)) {
		engine_relock(r);
		return;
	}
	/* A routine called back on another thread (an interrupt task, a completion routine) comes back from a trap: it waits as a thread that
	   comes to run a routine does, so that the engine's thread lets it in between two slices (engine_yield). Without being counted it would
	   get the lock only by chance while the application runs without making a trap (a loop that waits for a counter that its VBL task
	   advances), and the task would hardly ever finish. */
	__sync_fetch_and_add(&r->waiting, 1);
	engine_lock(r);
	__sync_fetch_and_sub(&r->waiting, 1);
}

/* A thread that is not the engine's takes a state of its own when it first needs one, and gives it back when it ends. The key is the
   process's, not a run's: a thread (the VBL tick thread) can end after classic_run returned, and its destructor must not touch the run's
   stack frame. A state belongs to the run of its generation; `live_run` is NULL when no run is going. Lock order: the engine lock, then
   states_lock; the destructor takes states_lock only. */
static pthread_key_t states_key;
static pthread_once_t states_once = PTHREAD_ONCE_INIT;
static int states_key_ok;
static pthread_mutex_t states_lock = PTHREAD_MUTEX_INITIALIZER;
static struct run *live_run;
static unsigned live_gen;

static void tstate_release(void *p)
{
	struct tstate *t = p;

	CLASSIC_ZONE_NOT_HELD();  /* a thread that ended holding the zone's lock would leave every other waiting */
	pthread_mutex_lock(&states_lock);
	if (live_run != NULL && t->gen == live_run->gen) {
		t->next = live_run->free_states;
		live_run->free_states = t;
	} else {
		free(t);
	}
	pthread_mutex_unlock(&states_lock);
}

static void states_key_make(void)
{
	states_key_ok = pthread_key_create(&states_key, tstate_release) == 0;
}

/* The state of the calling thread; NULL when there is no memory for one. Called with the lock held */
static struct tstate *tstate_of(struct run *r)
{
	struct tstate *t;
	uint32_t stack_at;
	uint8_t *stack;

	if (pthread_equal(pthread_self(), r->main_thread))
		return &r->main;
	pthread_mutex_lock(&states_lock);
	t = pthread_getspecific(states_key);
	if (t != NULL && t->gen != r->gen) {  /* this thread's state is a leftover of an earlier run: its memory is gone */
		free(t);
		pthread_setspecific(states_key, NULL);
		t = NULL;
	}
	if (t != NULL) {
		pthread_mutex_unlock(&states_lock);
		return t;
	}
	t = r->free_states;
	if (t != NULL)
		r->free_states = t->next;
	pthread_mutex_unlock(&states_lock);
	if (t == NULL) {
		t = calloc(1, sizeof *t);
		if (t == NULL)
			return NULL;
		t->gen = r->gen;
		if (!r->host->map(r->host->ctx, REG_BLOCK_BYTES, &t->regs, &t->regs_at)
			|| !r->host->map(r->host->ctx, FOREIGN_STACK_BYTES, &stack, &stack_at)) {
			free(t);
			return NULL;
		}
		t->stack_top = stack_at + FOREIGN_STACK_BYTES;
		classic_image_add_region(&r->l->img, stack, stack_at, FOREIGN_STACK_BYTES);
	}
	t->next = NULL;
	pthread_setspecific(states_key, t);
	return t;
}

static void start_registers(struct run *r)
{
	const struct classic_image *img = &r->l->img;
	uint32_t sp = img->a7 - 4;

	memset(r->main.regs, 0, sizeof(struct m68k_regs));
	/* the return address under the entry point is the return stub: a return from the application ends the run */
	classic_put32(classic_image_at(img, sp, 4), classic_stub_address(img, 0));
	classic_put32(r->main.regs + offsetof(struct m68k_regs, a) + 4 * 5, img->a5);
	classic_put32(r->main.regs + offsetof(struct m68k_regs, a) + 4 * 7, sp);
	classic_put32(r->main.regs + offsetof(struct m68k_regs, pc), img->pc);
	classic_put16(r->main.regs + offsetof(struct m68k_regs, sr), img->sr);
	classic_put32(r->main.regs + offsetof(struct m68k_regs, ssp), sp);
	classic_put32(r->main.regs + offsetof(struct m68k_regs, vbr), 0);
}

/* The ways the engine's run ends */
enum { PUMP_RETURN, PUMP_EXIT, PUMP_FAIL };

/* serve_native with the trap counted (classic_idle_trace.h); only records, the engine lock is held here */
static int serve_traced(struct run *r, struct tstate *t, uint32_t n)
{
	const struct classic_stub *st = n < r->l->img.nstubs ? &r->l->img.stubs[n] : NULL;
	int served;

	if (st == NULL || (st->kind != CLASSIC_STUB_TOOLBOX && st->kind != CLASSIC_STUB_OS && st->kind != CLASSIC_STUB_IMPORT))
		return serve_native(r, t, n);
	classic_idle_trace_enter(st->name);
	served = serve_native(r, t, n);
	classic_idle_trace_exit();
	return served;
}

/* A trap whose glue says it only asks; everything else, also what is served without the glue, is the program at work */
static int trap_is_neutral(const struct run *r, const struct tstate *t, uint32_t n)
{
	const struct classic_stub *st = n < r->l->img.nstubs ? &r->l->img.stubs[n] : NULL;
	const struct classic_glue *g;

	if (st == NULL || (st->kind != CLASSIC_STUB_TOOLBOX && st->kind != CLASSIC_STUB_OS))
		return 0;
	g = classic_glue_find(trap_word(t, st));
	return g != NULL && g->idle_neutral;
}

static int run_engine(struct run *r, struct tstate *t);

static int pump(struct run *r, struct tstate *t)
{
	int st, own = t == &r->main;

	if (own)
		classic_program_enter();
	st = run_engine(r, t);
	if (own)
		classic_program_leave();
	return st;
}

/* Runs the engine on the register block of r until the 68k code returns to the return stub (PUMP_RETURN: the end of the application's
   entry point, or of a routine called back from the Toolbox), calls ExitToShell (PUMP_EXIT) or stops (PUMP_FAIL, reported on r->err) */
static int run_engine(struct run *r, struct tstate *t)
{
	for (;;) {
		/* the threads share the engine, whose lock is held: only the application's own runs are its work */
		uint32_t ran = m68k_instructions(r->ctx);
		uint32_t event = m68k_run(r->ctx, t->regs_at, CLASSIC_RUN_BUDGET);
		uint32_t pc = reg32(t, offsetof(struct m68k_regs, pc));
		char at[48];

		if (t == &r->main)
			classic_program_ran(m68k_instructions(r->ctx) - ran);
		switch (M68K_EVENT_KIND(event)) {
		case M68K_EVENT_NATIVE: {
			if (t == &r->main && !trap_is_neutral(r, t, M68K_EVENT_ARG(event)))
				classic_program_worked();
			int served = classic_idle_traced && t == &r->main ? serve_traced(r, t, M68K_EVENT_ARG(event))
				: serve_native(r, t, M68K_EVENT_ARG(event));

			if (served == 1)
				continue;
			if (served == -1)
				return PUMP_EXIT;
			if (served == 0 && note_unserved(r, t, M68K_EVENT_ARG(event)))
				continue;
			if (served == 0)
				report_stub(r, t, M68K_EVENT_ARG(event));
			return PUMP_FAIL;
		}
		case M68K_EVENT_RETURN:
			return PUMP_RETURN;
		case M68K_EVENT_POLL:
			/* a CPU that a double bus fault halted (the MMU of a 68030 on, a fault in the handling of a fault) runs nothing until a reset, and
			   every run of its block ends with POLL at the same pc: the engine polled for ever, and the application looked frozen. A real 68030
			   stops too, so the run ends with a message. This is the one place every run passes, the application's own, a routine called
			   back, a VBL task or a Time Manager task: each ends the process the way a failed run does (call_routine_on and
			   run_resource_hook exit with CLASSIC_EXIT_FAILURE) */
			if (classic_get16(t->regs + offsetof(struct m68k_regs, pending)) & M68K_PENDING_HALTED) {
				stop(r, "nothing can run after the application halted its CPU (the MMU was on) with a double bus fault", pc);
				return PUMP_FAIL;
			}
			/* the refresh runs Darling's run loop and flushes the windows' ports, which read the program's handles: a 24-bit program's
			   master pointers carry their flag bytes here, as they do around a trap, so they are the zone's for the duration */
			classic_mirror_before_screen(&r->l->mirror, 0);
			classic_events_refresh_keymap();
			classic_mirror_after_screen(&r->l->mirror, 0);
			engine_yield(r);
			continue;
		case M68K_EVENT_HALT:
			stop(r, "the application executed STOP with nothing to wake it", pc);
			return PUMP_FAIL;
		case M68K_EVENT_FAULT:
			fprintf(r->err, "LaunchCFMApp: %s: memory fault accessing 0x%08x (%s, %u bytes) at pc %s\n", r->path,
				m68k_fault_address(r->ctx), (M68K_EVENT_ARG(event) & M68K_FAULT_WRITE) ? "write" : "read",
				M68K_EVENT_ARG(event) & 0xFFu, where(r, pc, at, sizeof at));
			report_state(r, t, pc);
			return PUMP_FAIL;
		default:
			stop(r, "the engine ended the run unexpectedly", pc);
			return PUMP_FAIL;
		}
	}
}

/* ---- 68k routines called by the Toolbox (classic_callback.h) ---- */

/* The stack slot of a Pascal parameter or result: a byte or a word takes a word (Inside Macintosh volume I, "Using Assembly Language";
   Mixed Mode Manager, the 68k stack-based convention), a long takes 4 bytes; a byte is the high-order one of its word. */
static unsigned slot_of(unsigned size)
{
	return size <= 2 ? 2 : 4;
}

static void put_sized(const struct classic_glue_env *env, uint32_t at, unsigned size, uint32_t v)
{
	uint8_t *p = cg_host(env, at);

	if (size == 1)
		*p = (uint8_t)v;
	else if (size == 2)
		classic_put16(p, (uint16_t)v);
	else
		classic_put32(p, v);
}

static uint32_t get_sized(const struct classic_glue_env *env, uint32_t at, unsigned size)
{
	const uint8_t *p = cg_host(env, at);

	return size == 1 ? *p : size == 2 ? classic_get16(p) : classic_get32(p);
}

static uint32_t narrow(uint32_t v, unsigned size)
{
	return size == 1 ? v & 0xFFu : size == 2 ? v & 0xFFFFu : v;
}

/* The bytes [addr, addr + size) lie in memory that the engine maps for the program for the whole run (its image: low memory, the A5
   world, the stack, the segments; or its zone, which is mapped up to its reserve), so they can be read in place; NULL when they do not
   or the run is not known */
static const uint8_t *run_mapped(const struct classic_glue_env *env, uint32_t addr, unsigned size)
{
	const struct run *r = env->call_ctx;
	const struct classic_zone *z;
	const uint8_t *p;

	if (r == NULL || size == 0 || addr > UINT32_MAX - (size - 1u))
		return NULL;
	if ((p = classic_image_at(&r->l->img, addr, size)) != NULL)
		return p;
	z = r->l->mem.zone;
	if (z != NULL && classic_zone_owns(z, addr) && classic_zone_owns(z, addr + (size - 1u)))
		return cg_host(env, addr);
	return NULL;
}

/* QuickDraw asks whether a base address with flag bytes, stripped, is in the program's own memory (its image or its zone) */
static const struct classic_glue_env *program_env;

static unsigned char program_owns(const void *address)
{
	return run_mapped(program_env, cg_guest(program_env, address), 1) != NULL;
}

/* classic_mm's view of guest memory, as a read that fails on an unmapped address instead of faulting, so that a stray pointer is the
   call's own error: the bytes go through a pipe, whose write fails with EFAULT on an unmapped source (Linux behaviour: POSIX does not specify it; the host is Linux, and a write of at most 4 bytes never blocks). Under the engine lock.
   Bytes in the memory the run maps are read in place: QuickDraw's records of the current port are checked this way at every trap, and
   the two system calls of the pipe cost more than the rest of a simple trap in an emulated launcher. */
static int guest_read(void *ctx, uint32_t addr, unsigned size, uint32_t *value)
{
	static int fds[2] = { -1, -1 };
	const struct classic_glue_env *env = ctx;
	const uint8_t *in_place;
	uint8_t b[4];
	unsigned i;
	uint32_t v = 0;
	ssize_t n;

	if (size > sizeof b)
		return 0;
	if (env->addr_mask)
		addr &= env->addr_mask;  /* as cg_ptr does: a 24-bit program's pointer may carry Memory Manager flag bits in its high byte */
	if ((in_place = run_mapped(env, addr, size)) != NULL) {
		for (i = 0; i < size; i++)
			v = v << 8 | in_place[i];
		*value = v;
		return 1;
	}
	if (fds[0] < 0) {
		if (pipe(fds) != 0)
			return 0;
		fcntl(fds[0], F_SETFD, FD_CLOEXEC);  /* a child process does not inherit it */
		fcntl(fds[1], F_SETFD, FD_CLOEXEC);
	}
	n = write(fds[1], cg_host(env, addr), size);
	if (n > 0 && read(fds[0], b, (size_t)n) != n)
		return 0;
	if (n != (ssize_t)size)
		return 0;  /* an unmapped byte: EFAULT, or a short write whose bytes were just drained */
	for (i = 0; i < size; i++)
		v = v << 8 | b[i];
	*value = v;
	return 1;
}

static void quit_exit(struct run *r, int status);

/* A PowerPC routine that 68k code calls (GUESS C160): the transition vector tvect is entered natively, as a Mach-O caller enters a CFM routine,
   through a thunk that loads r2 from the vector (cfm_upp.h), with the parameters in r3 to r10 narrowed to the sizes the procInfo names (the
   PowerPC side has one convention whatever the 68k frame was: Mac OS Runtime Architectures, chapter 4) and r3 as the result, narrowed to the
   result's size. Blocks a Toolbox function passes for the routine to fill are handed over at their own address (one address space). The call runs
   as a Toolbox call does (call_import): between the mirror's syncs and without the engine lock, so a routine another thread calls back meanwhile
   runs; the PowerPC routine itself cannot call 68k code yet (that is not routed to this engine). */
/* The thunk a PowerPC routine of the transition vector at tvect is entered through: NULL with *thunk set, else why there is none */
static const char *powerpc_thunk(struct run *r, uint32_t tvect, uint32_t *thunk)
{
	if (r->l->ppc_host == NULL || r->l->ppc_host->flush == NULL)
		return "Mixed Mode: a PowerPC routine called from 68k code, and this process cannot run PowerPC code";
	if (!r->ppc_upp_ready) {
		if (!cfm_upp_init(&r->ppc_upp, r->l->ppc_host))
			return "Mixed Mode: the thunks of PowerPC routines cannot be made";
		r->ppc_upp_ready = 1;
	}
	if (!cfm_upp_thunk(&r->ppc_upp, tvect, thunk) || *thunk == 0)
		return "Mixed Mode: no memory for the thunk of a PowerPC routine";
	return NULL;
}

static const char *call_powerpc(struct run *r, uint32_t tvect, const struct cfm_procinfo *info, const uint32_t *args,
	const struct classic_cb_buf *bufs, unsigned nbufs, uint32_t *result)
{
	const struct classic_glue_env *env = &r->l->env;
	uint32_t words[CFM_INVOKE_ARGS] = { 0 }, thunk, r3;
	unsigned i;

	if (info->count > CFM_INVOKE_ARGS)
		return "Mixed Mode: a PowerPC routine called from 68k code takes more than 8 parameters";
	{
		const char *why = powerpc_thunk(r, tvect, &thunk);

		if (why != NULL)
			return why;
	}
	for (i = 0; i < info->count; i++)
		words[i] = narrow(args[i], info->size[i]);
	for (i = 0; i < nbufs; i++) {
		if (bufs[i].arg >= CFM_INVOKE_ARGS)
			continue;
		/* a block on the host's stack has no guest address: over a base it would have to go through guest memory and back, which is not done yet */
		if (!cg_reaches(env, bufs[i].host, bufs[i].size))
			return "Mixed Mode: a block that has no guest address (outside the program's memory) passed to a PowerPC routine is not served";
		words[bufs[i].arg] = cg_guest(env, bufs[i].host);  /* a guest address: a host address is cut in a window */
	}
	classic_mirror_before(&r->l->mirror);
	if (env->host_leave)
		env->host_leave(env->call_ctx);
	r3 = ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))(uintptr_t)thunk)(words[0], words[1],
		words[2], words[3], words[4], words[5], words[6], words[7]);
	if (env->host_enter)
		env->host_enter(env->call_ctx);
	classic_mirror_after(&r->l->mirror);
	*result = info->result_size != 0 ? narrow(r3, info->result_size) : 0;
	return NULL;
}

/* The register block of a nested run, from the block it starts from: the same registers, without the STOP or the trace exception that a POLL
   may have left pending there, and without an FPU exception that waits for the next FPU instruction (emu_m68k.h, M68K_PENDING_*). They belong to
   the run that was interrupted, whose own block keeps them: with the FPU exception in both it would be taken twice. */
static void nested_block(struct m68k_regs *regs, const uint8_t *from)
{
	memcpy(regs, from, sizeof *regs);
	regs->pending = 0;
}

/* Runs the 68k routine at proc, which the Toolbox called through a procedure pointer the application gave, on the engine again
   (m68k_run takes another register block for a nested run): the registers of the trap that is being served are the starting point, the
   parameters are laid out as the procInfo says (Pascal: result space first, then the parameters left to right; C: right to left as
   longs; register-based: in the registers it names), and a return from the routine ends the nested run. Blocks the routine reads or fills
   go on its stack, so that it reaches them with 24-bit addressing too. */
static const char *call_routine_on(struct run *r, struct tstate *t, uint32_t proc, uint32_t proc_info, const uint32_t *args,
	const struct classic_cb_buf *bufs, unsigned nbufs, uint32_t *result, int irq)
{
	const struct classic_glue_env *env = &r->l->env;
	struct cfm_procinfo info;
	struct classic_mm_target target;
	enum classic_mm_status mm_status;
	unsigned convention;
	struct m68k_regs *regs;
	uint8_t *saved_regs = t->regs;
	uint32_t saved_at = t->regs_at, sp, result_at = 0, words[CFM_MM_MAX_PARAMS] = { 0 }, copies[CFM_MM_MAX_PARAMS] = { 0 };
	unsigned i, k;
	int st;

	if (cfm_procinfo_decode(proc_info, &info) != CFM_MM_OK)
		return "the procedure information of the routine is not one that is served";
	/* a universal procedure pointer is a classic pointer, or a descriptor of code or of a CFM-68K vector, whose routine takes the C convention
	   whatever the caller's procInfo says (classic_mm.h) */
	if ((mm_status = classic_mm_resolve(guest_read, (void *)env, env->addr_mask, proc, &target)) != CLASSIC_MM_OK)
		return classic_mm_message(mm_status);
	if (target.powerpc)  /* a descriptor of a PowerPC routine: a mode switch, not a run of the engine */
		return call_powerpc(r, target.pc, &info, args, bufs, nbufs, result);
	convention = target.cframe ? (unsigned)CFM_CONV_C : info.convention;
	/* a thread that is not the engine's starts on a stack of its own, with the registers the engine's thread has now (the application's A5 world
	   and the rest are the application's) */
	if (t != &r->main && t->depth == 0) {
		memcpy(saved_regs, r->main.regs, sizeof(struct m68k_regs));
		classic_put32(saved_regs + offsetof(struct m68k_regs, a) + 4 * 7, t->stack_top);
	}
	if (t->depth >= NEST_MAX)
		return "68k routines are called back from the Toolbox too deeply nested";
	if (t->nest[t->depth].regs == NULL
		&& !r->host->map(r->host->ctx, REG_BLOCK_BYTES, &t->nest[t->depth].regs, &t->nest[t->depth].regs_at))
		return "no memory for the engine's registers";
	regs = (struct m68k_regs *)t->nest[t->depth].regs;
	nested_block(regs, saved_regs);
	if (irq)  /* GUESS C114: an interrupt routine runs with mask 1 in its own block, so that a task that arrives meanwhile waits for it */
		classic_put16((uint8_t *)&regs->sr, (uint16_t)((classic_get16((const uint8_t *)&regs->sr) & ~SR_MASK_BITS) | SR_MASK_ONE));
	sp = classic_get32((const uint8_t *)&regs->a[7]);
	for (i = 0; i < info.count && i < CFM_MM_MAX_PARAMS; i++)
		words[i] = args[i];
	for (k = 0; k < nbufs; k++) {
		sp = (sp - bufs[k].size) & ~1u;
		memcpy(cg_host(env, sp), bufs[k].host, bufs[k].size);
		words[bufs[k].arg] = copies[k] = sp;
	}
	switch (convention) {
	case CFM_CONV_PASCAL:
		if (info.result_size != 0) {
			sp -= slot_of(info.result_size);
			put_sized(env, sp, slot_of(info.result_size), 0);
			result_at = sp;
		}
		for (i = 0; i < info.count; i++) {
			sp -= slot_of(info.size[i]);
			if (info.size[i] == 1)
				*cg_host(env, sp) = (uint8_t)words[i];
			else
				put_sized(env, sp, info.size[i], narrow(words[i], info.size[i]));
		}
		break;
	case CFM_CONV_C:
	case CFM_CONV_THINK_C:
		for (i = info.count; i > 0; i--) {
			sp -= 4;
			classic_put32(cg_host(env, sp), narrow(words[i - 1], info.size[i - 1]));
		}
		break;
	case CFM_CONV_REGISTER:
		for (i = 0; i < info.count; i++)
			classic_put32((uint8_t *)(info.reg[i] < 4 ? &regs->d[info.reg[i]] : &regs->a[info.reg[i] - 4]), narrow(words[i], info.size[i]));
		break;
	default:
		return "the procedure information is not a convention that a 68k routine takes";
	}
	sp -= 4;
	classic_put32(cg_host(env, sp), classic_stub_address(&r->l->img, 0));
	classic_put32((uint8_t *)&regs->a[7], sp);
	classic_put32((uint8_t *)&regs->pc, target.pc);
	if (target.cframe)
		classic_put32((uint8_t *)&regs->a[1], target.a1);  /* RT 2-13: the callee's glue loads its own A5 from (A1); ours is left as the caller's */
	t->regs = (uint8_t *)regs;
	t->regs_at = t->nest[t->depth].regs_at;
	if (t != &r->main && t->depth == 0) {
		t->anext = r->active;
		r->active = t;
	}
	t->depth++;
	st = pump(r, t);
	t->depth--;
	if (t != &r->main && t->depth == 0) {
		struct tstate **p;

		for (p = &r->active; *p != t; p = &(*p)->anext)
			;
		*p = t->anext;
	}
	t->regs = saved_regs;
	t->regs_at = saved_at;
	if (st == PUMP_EXIT)
		quit_exit(r, 0);  /* ExitToShell ends the process, from inside a routine called back as from the application itself */
	if (st != PUMP_RETURN) {
		print_unserved(r);
		exit(CLASSIC_EXIT_FAILURE);  /* already reported: a crash runs no clean-up (RT 9-8 ties it to ExitToShell, GUESS C107) */
	}
	for (k = 0; k < nbufs; k++)
		if (!bufs[k].read_only)
			memcpy(bufs[k].host, cg_host(env, copies[k]), bufs[k].size);
	*result = 0;
	if (info.result_size != 0) {
		if (convention == CFM_CONV_PASCAL)
			*result = get_sized(env, result_at, info.result_size == 1 ? 1 : info.result_size);
		else if (convention == CFM_CONV_REGISTER)
			*result = narrow(classic_get32((const uint8_t *)(info.result_reg < 4 ? &regs->d[info.result_reg] : &regs->a[info.result_reg - 4])),
				info.result_size);
		else
			*result = narrow(classic_get32((const uint8_t *)&regs->d[0]), info.result_size);
	}
	return NULL;
}

/* ---- the Resource Manager's check-load vector, trap $A0FC ---- */

/* QUIRK: the Resource Manager calls through the vector of the OS trap $A0FC (named ResourceStub; jCheckLoad in the Resource Manager's own
   sources) each time it is about to hand out a resource that the caller wants loaded, and a program may patch that vector with SetTrapAddress
   to take over the loading: a program that stores its resources packed reads the packed bytes itself, unpacks them into the resource's handle
   and leaves it there. The Trap Manager documents SetTrapAddress; the vector's calling convention is not in the public documentation. What is
   observed: the routine is entered, for GetResource, Get1Resource, GetNamedResource, Get1NamedResource, GetIndResource, Get1IndResource and
   LoadResource (when ResLoad is on, and LoadResource of an empty handle), with A2 at the 12-byte reference of the resource in its resource map
   (the ID, the name offset, the attribute byte and the 3-byte offset of the data in the file, and at offset 8 the handle: NIL or empty if
   the resource is not in memory, else the handle that holds it) and A4 at the handle of the map; the map is the one of the file, with the
   copy of the file header at its start (the offset of the resource data in its first long) and the file reference number at offset 20, so
   that the routine can read the bytes with a Read call on that reference number at the offset of the data plus the offset in the reference;
   it leaves the handle of the resource in the reference (it gives an empty handle a block with ReallocateHandle, or stores another handle
   there) and in A0; the Resource Manager hands out the handle that is then in the reference. The default routine (the original vector)
   reads the resource into an empty handle and returns the handle in A0. A resource that is already in memory is handed to the routine as
   well, and the routine passes it on to the default.
   Darling keeps the map of the application's own resource file in the form of the file (classic_rfork.h: the bytes are read as the launcher
   found them, cfm_resfork_read) and a file reference number for it that a Read call is answered on from the fork; a resource of another file
   is loaded by the default routine, as nothing can show its map. A resource of the application's file is looked up with ResLoad off (an
   empty handle) and the routine runs on it; the CODE resource that _LoadSeg gets goes the same way.
   Evidence (tier 4, other compatibility project behaviour, summarised in our own words): the systemless project, https://github.com/benletchford/systemless
   (GPL-3.0-or-later; read for behaviour only, src/systems/macintosh/trap/resource.rs, where the vector is called "jCheckLoad" and is run
   with A2 = the reference and A4 = the map handle after the lookups above and LoadResource); and a third-party program that patches this
   vector to unpack its CODE and DATA resources, whose own startup code was inspected for diagnosis only (which fields of the reference and of
   the map it reads and which calls it makes). Not Mac-observed: no 68k Macintosh was available.
   Test: tests/m68k-classic/rsrchook1 (a program patches $A0FC, gets resources and a segment, reads the packed bytes through the map's
   reference number and unpacks them). */
enum { CHECKLOAD_REFNUM = 0x7C01 };  /* the file reference number the map of the application's resource file shows */
enum { PB_RESULT = 16, PB_REFNUM = 24, PB_BUFFER = 32, PB_REQCOUNT = 36, PB_ACTCOUNT = 40, PB_POSMODE = 44, PB_POSOFFSET = 46 };
enum { FS_AT_MARK, FS_FROM_START, FS_FROM_LEOF, FS_FROM_MARK };
enum { EOF_ERR = -39, POS_ERR = -40, PARAM_ERR = -50 };

static int resource_getter(const struct classic_stub *st, int *takes_handle)
{
	static const char *const getters[] = { "GetResource", "Get1Resource", "GetNamedResource", "Get1NamedResource", "GetIndResource",
		"Get1IndResource" };
	size_t i;

	*takes_handle = 0;
	if (st->kind != CLASSIC_STUB_TOOLBOX || st->name == NULL)
		return 0;
	for (i = 0; i < sizeof getters / sizeof getters[0]; i++)
		if (!strcmp(st->name, getters[i]))
			return 1;
	if (!strcmp(st->name, "LoadResource")) {
		*takes_handle = 1;
		return 1;
	}
	return 0;
}

/* The handle LoadResource gets, read before the trap pops it (return address, then the handle); 0 for the others */
static uint32_t resource_loaded_arg(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	int takes_handle;
	const uint8_t *p;

	if (!resource_getter(st, &takes_handle) || !takes_handle)
		return 0;
	p = guest_word(r, reg32(t, offsetof(struct m68k_regs, a) + 4 * 7) + 4);
	return p != NULL ? classic_get32(p) : 0;
}

/* The routine the program put in the vector of $A0FC, 0 when it is the stub's own */
static uint32_t resource_hook_routine(struct run *r)
{
	const struct classic_image *img = &r->l->img;
	struct classic_trapaddr_regs ta = { 0xFC, 0xA346, 0 };  /* GetOSTrapAddress */
	uint32_t i;

	if (classic_trapaddr(img, &ta) != CLASSIC_TRAPADDR_OK)
		return 0;
	/* every load of a resource asks, so the stubs' names are searched once */
	for (i = 0; r->cl.default_stub == 0 && i < img->nstubs; i++)
		if (img->stubs[i].kind == CLASSIC_STUB_OS && img->stubs[i].name != NULL && !strcmp(img->stubs[i].name, "ResourceStub"))
			r->cl.default_stub = classic_stub_address(img, i);
	return ta.a0 != r->cl.default_stub ? ta.a0 : 0;
}

/* The address of the block of a handle: a zone handle of a 24-bit application keeps flag bytes in its master pointer, so the zone says */
static uint32_t master_of(struct run *r, uint32_t handle)
{
	if (r->l->mem.zone != NULL)
		return classic_zone_deref(r->l->mem.zone, handle);
	return classic_get32(cg_host(&r->l->env, handle));
}

static const struct classic_res_ops *checkload_ops(struct run *r)
{
	return r->l->mem.zone != NULL ? r->l->mem.rh.ops : &r->l->carbon.res;
}

/* The Carbon handle (a host pointer) behind the handle that the program has */
static void *checkload_carbon(struct run *r, uint32_t handle)
{
	if (r->l->mem.zone != NULL)
		return classic_reshandles_carbon(&r->l->mem.rh, handle);
	return handle != 0 ? cg_host(&r->l->env, handle) : NULL;
}

/* The default routine of $A0FC: the Resource Manager reads an empty handle's resource (CarbonCore's LoadResource, for a 24-bit application
   through the pair of handles) */
static void resource_default_load(struct run *r, uint32_t handle)
{
	struct classic_launch *l = r->l;

	if (l->mem.zone != NULL) {
		classic_mirror_before(&l->mirror);  /* the zone's flag bytes the program stored */
		classic24_LoadResource(cg_host(&l->env, handle));
		classic_mirror_after(&l->mirror);
	} else if (checkload_ops(r)->load != NULL) {
		checkload_ops(r)->load(checkload_ops(r)->ctx, cg_host(&l->env, handle));
	}
}

/* The default routine as the program reaches it by chaining to the old vector: A2 at the reference, the handle loaded, in A0 */
static int resource_stub_serve(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;
	const uint8_t *ref;
	uint32_t handle;

	if (st->kind != CLASSIC_STUB_OS || st->name == NULL || strcmp(st->name, "ResourceStub"))
		return 0;
	ref = cg_ptr(&env, cg_a(regs, 2) + 8);  /* the reference is in the copy of the map, in the heap */
	handle = ref != NULL ? classic_get32(ref) : 0;
	if (handle != 0 && master_of(r, handle) == 0)
		resource_default_load(r, handle);
	cg_set_a(regs, 0, handle);
	cg_rts(&env, regs, 0);
	return 1;
}

/* The map of the application's resource file for the routine in the vector, made when it is first needed: the bytes of the fork, and a copy of
   the map in a handle of the system heap with the reference number of the file. 1 if it is there. */
static int checkload_ready(struct run *r)
{
	struct classic_launch *l = r->l;
	struct checkload *c = &r->cl;
	uint32_t handle, at;
	uint8_t *map;

	if (c->state != 0)
		return c->state > 0;
	c->state = -1;
	c->fork = cfm_resfork_read(l->res_path, l->res_file, &c->length);
	if (c->fork == NULL || !classic_rfork_open(&c->file, c->fork, c->length)) {
		free(c->fork);
		c->fork = NULL;
		return 0;
	}
	handle = cg_guest(&l->env, classic_NewHandleSys((int32_t)c->file.map_length));
	if (handle == 0)
		return 0;
	at = master_of(r, handle);
	map = cg_host(&l->env, at);
	memcpy(map, c->fork + c->file.map_offset, c->file.map_length);
	classic_put32(map + 16, 0);                       /* no next map */
	classic_put16(map + 20, CHECKLOAD_REFNUM);
	c->map_handle = handle;
	c->state = 1;
	return 1;
}

/* The reference of the resource that the handle holds, in the copy of the map, with the handle in it: its address, and its offset in the map
   in *offset; 0 if the resource is not of the application's file (or not in the file as it is). */
static uint32_t checkload_reference(struct run *r, uint32_t handle, uint32_t *offset)
{
	const struct classic_res_ops *o = checkload_ops(r);
	void *carbon = checkload_carbon(r, handle);
	uint32_t type, off;
	int16_t id;
	uint8_t name[256];

	if (carbon == NULL || o->get_info == NULL || o->home_file == NULL || !checkload_ready(r))
		return 0;
	if (o->home_file(o->ctx, carbon) != r->l->carbon.app_ref)
		return 0;
	o->get_info(o->ctx, carbon, &id, &type, name);
	off = classic_rfork_reference(&r->cl.file, type, id);
	if (off == 0)
		return 0;
	*offset = off;
	classic_put32(cg_host(&r->l->env, master_of(r, r->cl.map_handle) + off + 8), handle);
	return master_of(r, r->cl.map_handle) + off;
}

/* A Read call on the file reference number of the map: the bytes come from the fork (the call is PBReadSync's with the block in A0). 1 when
   it was the call for that file. */
static int serve_checkload_read(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;
	struct checkload *c = &r->cl;
	uint8_t *pb;
	uint32_t count, offset, position;
	int16_t mode, result = 0;
	size_t got = 0;

	if (c->state <= 0 || st->kind != CLASSIC_STUB_OS || st->name == NULL || strcmp(st->name, "PBReadSync"))
		return 0;
	pb = cg_ptr(&env, cg_a(regs, 0));
	if (pb == NULL || (int16_t)classic_get16(pb + PB_REFNUM) != CHECKLOAD_REFNUM)
		return 0;
	count = classic_get32(pb + PB_REQCOUNT);
	offset = classic_get32(pb + PB_POSOFFSET);
	mode = (int16_t)(classic_get16(pb + PB_POSMODE) & 3);
	switch (mode) {
	case FS_FROM_START: position = offset; break;
	case FS_FROM_LEOF: position = (uint32_t)c->length + offset; break;
	case FS_FROM_MARK: position = c->mark + offset; break;
	default: position = c->mark; break;
	}
	if ((int32_t)position < 0 || position > c->length) {
		result = POS_ERR;
	} else {
		void *buffer = cg_ptr(&env, classic_get32(pb + PB_BUFFER));

		got = buffer != NULL ? classic_rfork_read(&c->file, position, buffer, count) : 0;
		c->mark = position + (uint32_t)got;
		if (got < count)
			result = EOF_ERR;
	}
	classic_put32(pb + PB_ACTCOUNT, (uint32_t)got);
	classic_put32(pb + PB_POSOFFSET, c->mark);
	classic_put16(pb + PB_RESULT, (uint16_t)result);
	cg_set_d(regs, 0, (uint32_t)(int32_t)result);
	cg_rts(&env, regs, 0);
	return 1;
}

/* Runs the program's routine for $A0FC with A2 at the reference at offset in the map, and A4 at the handle of the map, on the nested register
   block, and returns the handle that the reference holds afterwards. The caller's registers are not touched: a Toolbox trap keeps D3-D7 and
   A2-A6, and the rest is its own. */
static uint32_t run_resource_hook(struct run *r, struct tstate *t, uint32_t hook, uint32_t handle, uint32_t offset)
{
	const struct classic_glue_env *env = &r->l->env;
	struct m68k_regs *regs;
	uint8_t *saved_regs = t->regs;
	uint32_t saved_at = t->regs_at, sp, ref;
	int st;

	if (t != &r->main || t->depth >= NEST_MAX || r->cl.nloading >= NEST_MAX)
		return handle;
	if (t->nest[t->depth].regs == NULL
		&& !r->host->map(r->host->ctx, REG_BLOCK_BYTES, &t->nest[t->depth].regs, &t->nest[t->depth].regs_at))
		return handle;
	regs = (struct m68k_regs *)t->nest[t->depth].regs;
	nested_block(regs, saved_regs);
	ref = master_of(r, r->cl.map_handle) + offset;
	sp = classic_get32((const uint8_t *)&regs->a[7]);
	sp = (sp - 4) & ~1u;
	classic_put32(cg_host(env, sp), classic_stub_address(&r->l->img, 0));
	classic_put32((uint8_t *)&regs->a[7], sp);
	classic_put32((uint8_t *)&regs->a[2], ref);
	classic_put32((uint8_t *)&regs->a[4], r->cl.map_handle);
	classic_put32((uint8_t *)&regs->a[0], handle);
	classic_put32((uint8_t *)&regs->pc, hook);
	t->regs = (uint8_t *)regs;
	t->regs_at = t->nest[t->depth].regs_at;
	t->depth++;
	/* the routine asks the default routine for the resource it was given: the Resource Manager must then not ask for it again */
	r->cl.loading[r->cl.nloading++] = handle;
	st = pump(r, t);
	r->cl.nloading--;
	t->depth--;
	t->regs = saved_regs;
	t->regs_at = saved_at;
	if (st == PUMP_EXIT)
		quit_exit(r, 0);
	if (st != PUMP_RETURN) {
		print_unserved(r);
		exit(CLASSIC_EXIT_FAILURE);
	}
	/* the map may have moved while the routine ran: its handle says where it is now */
	return classic_get32(cg_host(env, master_of(r, r->cl.map_handle) + offset + 8));
}

/* The resource that handle holds is about to be handed out: the routine in the vector (hook) runs on it if it is one of the application's file,
   else the default routine loads it. The handle that the resource has afterwards. */
static uint32_t check_load(struct run *r, struct tstate *t, uint32_t hook, uint32_t handle)
{
	uint32_t offset = 0;

	if (hook != 0 && checkload_reference(r, handle, &offset) != 0)
		return run_resource_hook(r, t, hook, handle, offset);
	if (master_of(r, handle) == 0)
		resource_default_load(r, handle);
	return handle;
}

/* The CODE resource of _LoadSeg (classic_launch.c, seg_load_copy): the segment loader reads it through the same vector. The resource is
   looked up with ResLoad off in the application's file, which gives the zone handle with no block, and the routine in the vector (or the
   default routine) loads it. 1 with the bytes of the resource, 0 when no routine is in the vector or the resource is not there (the loader
   reads it as it does without one). */
static int hooked_resource(void *ctx, uint32_t type, int16_t id, const uint8_t **data, uint32_t *size, uint32_t *out_handle)
{
	struct run *r = ctx;
	struct classic_launch *l = r->l;
	const struct classic_carbon *c = &l->carbon.carbon;
	struct tstate *t = r->serving != NULL ? r->serving : &r->main;
	uint32_t hook = resource_hook_routine(r), handle;
	uint8_t program_load;
	int16_t current;
	void *zone_handle;

	if (hook == 0 || l->mem.zone == NULL || t != &r->main)
		return 0;
	program_load = classic_LMGetResLoad(&l->lm);
	classic_LMSetResLoad(&l->lm, 0);
	classic_mirror_before(&l->mirror);
	current = c->cur_res_file(c->ctx);
	if (current != l->carbon.app_ref)
		c->use_res_file(c->ctx, l->carbon.app_ref);
	zone_handle = classic24_Get1Resource((int32_t)type, id);
	if (current != l->carbon.app_ref)
		c->use_res_file(c->ctx, current);
	classic_mirror_after(&l->mirror);
	classic_LMSetResLoad(&l->lm, program_load);
	if (zone_handle == NULL)
		return 0;
	handle = cg_guest(&l->env, zone_handle);
	check_load(r, t, hook, handle);
	{
		/* the segment loader moves a segment that comes in unlocked toward the top of the zone before it locks it (classic_launch.c,
		   code_segment_high) */
		int flags = classic_zone_get_state(l->mem.zone, handle);

		if (flags >= 0 && !(flags & CLASSIC_FLAG_LOCKED))
			classic_zone_move_hhi(l->mem.zone, handle);
	}
	classic24_HLock(zone_handle);  /* a program that runs the resource as code needs it to stay */
	if (master_of(r, handle) == 0)
		return 0;
	*data = cg_host(&l->env, master_of(r, handle));
	*size = (uint32_t)classic_zone_handle_size(l->mem.zone, handle);
	if (out_handle != NULL)
		*out_handle = handle;
	return 1;
}

/* for the Toolbox functions that run without the engine lock (classic_glue_env checked_resource): the lock is taken for the routine in the vector */
static int checked_resource(void *ctx, uint32_t type, int16_t id, const uint8_t **data, uint32_t *size, uint32_t *handle)
{
	struct run *r = ctx;
	int took = !engine_held_by_me(r), found;

	if (took) {
		__sync_fetch_and_add(&r->waiting, 1);
		engine_lock(r);
		__sync_fetch_and_sub(&r->waiting, 1);
	}
	found = hooked_resource(ctx, type, id, data, size, handle);
	if (took)
		engine_unlock(r);
	return found;
}

/* The Resource Manager loads a resource into its empty handle, whether the program asked for it (GetResource, LoadResource) or the Toolbox
   did (GetPicture, GetCIcon, GetMenu, the Dialog Manager's item list): CarbonCore asks here first, and the routine in the $A0FC vector runs as
   it does for the getter traps (serve_resource, whose QUIRK comment says what is known about the routine). A program that patches the vector to
   keep its resources packed gets every resource of its file unpacked. With no patch this only reads the vector. Where the program's heap is a
   zone, the routine gets the zone handle of the resource, and the bytes it leaves there go to the Carbon handle that the Toolbox reads.
   QUIRK: that the Toolbox's own loads run the vector too. Not in Apple's documentation. Evidence (tier 4, two independent compatibility
   projects, facts only): Executor (https://github.com/autc04/executor, MIT, src/res/resOpen.cpp: its one resource loading routine, used by all
   of its Toolbox, calls a patched ResourceStub with A2 and A3 at the reference and A4 at the map's handle and takes the handle from A0) and
   systemless (https://github.com/benletchford/systemless, GPL-3.0-or-later). Test: tests/m68k-classic/rsrchook1.
   Threads other than the application's are not covered: the file is read for them. */
static struct run *loader_run;

static void resource_loader(void *handle)
{
	struct run *r = loader_run;
	const struct classic_res_ops *o;
	struct tstate *t;
	uint32_t hook, guest, offset = 0, got, size;
	void *zone_handle = NULL;
	int made = 0, took;
	unsigned i;

	if (r == NULL || !pthread_equal(pthread_self(), r->main_thread) || (hook = resource_hook_routine(r)) == 0)
		return;
	took = !engine_held_by_me(r);
	if (took)
		engine_relock(r);
	if (r->l->mem.zone != NULL) {
		/* a resource of another file gets no zone handle */
		o = checkload_ops(r);
		if (o->home_file == NULL || o->home_file(o->ctx, handle) != r->l->carbon.app_ref)
			goto done;
		classic_mirror_before(&r->l->mirror);
		zone_handle = classic_reshandles_lend(handle, &made);
		classic_mirror_after(&r->l->mirror);
		if (zone_handle == NULL)
			goto done;
		guest = cg_guest(&r->l->env, zone_handle);
	} else {
		guest = cg_guest(&r->l->env, handle);
	}
	for (i = 0; i < r->cl.nloading; i++)
		if (r->cl.loading[i] == guest)
			goto done;
	if (checkload_reference(r, guest, &offset) == 0)
		goto done;
	t = r->serving != NULL ? r->serving : &r->main;
	got = run_resource_hook(r, t, hook, guest, offset);
	/* The routine, or another thread meanwhile, may have closed the file or released or detached the resource: the handle is then
	   not a resource any more, and may be no handle at all */
	o = checkload_ops(r);
	if (o->home_file != NULL && o->home_file(o->ctx, handle) == -1)
		goto done;
	/* a routine may store another handle in the reference: the Toolbox holds this one, which gets the bytes */
	if (r->l->mem.zone != NULL) {
		if (got == 0 || master_of(r, got) == 0)
			got = guest;
		if (master_of(r, got) != 0) {
			size = (uint32_t)classic_zone_handle_size(r->l->mem.zone, got);
			classic_resource_set(handle, cg_host(&r->l->env, master_of(r, got)), (int32_t)size);
		}
	} else if (got != 0 && got != guest && master_of(r, got) != 0 && master_of(r, guest) == 0) {
		classic_resource_copy(handle, cg_host(&r->l->env, got));
	}
done:
	if (made) {
		/* the map's handle field and the lent handle are the resource's only while it is still one */
		o = checkload_ops(r);
		if (o->home_file != NULL && o->home_file(o->ctx, handle) == -1)
			made = 0;
		else if (offset != 0)
			classic_put32(cg_host(&r->l->env, master_of(r, r->cl.map_handle) + offset + 8), 0);
	}
	if (made) {
		classic_mirror_before(&r->l->mirror);
		classic_reshandles_take_back(zone_handle);
		classic_mirror_after(&r->l->mirror);
	}
	if (took)
		engine_unlock(r);
}

static int segment_code_hook(void *ctx, int16_t id, const uint8_t **data, uint32_t *size, uint32_t *handle)
{
	return hooked_resource(ctx, CLASSIC_RES_CODE, id, data, size, handle);
}

/* The Resource Manager's calls that hand out a handle while the program has patched $A0FC. A look-up goes with ResLoad off, which gives the
   handle of the resource whether it is in memory or not, and the routine of the vector runs on it (or the default routine loads it); LoadResource
   of an empty handle is the routine's too. 0 when the call is not one of these (the caller serves it), 1 when served, -3 when Darling has
   nothing to serve the call. */
static int serve_resource(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	struct classic_launch *l = r->l;
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = l->env;
	const struct classic_glue *g;
	int takes_handle;
	uint32_t hook, handle;
	uint8_t program_load;
	uint8_t *slot;

	if (t != &r->main || !resource_getter(st, &takes_handle) || (hook = resource_hook_routine(r)) == 0)
		return 0;
	if (takes_handle) {
		handle = resource_loaded_arg(r, t, st);
		if (handle == 0 || master_of(r, handle) != 0)
			return 0;
		check_load(r, t, hook, handle);
		cg_rts(&env, regs, 4);
		return 1;
	}
	program_load = classic_LMGetResLoad(&l->lm);
	if (!program_load)
		return 0;
	classic_LMSetResLoad(&l->lm, 0);
	g = classic_mirror_call(&l->mirror, &env, trap_word(t, st), regs);
	classic_LMSetResLoad(&l->lm, program_load);
	if (g == NULL)
		return -3;
	slot = cg_host(&env, reg32(t, offsetof(struct m68k_regs, a) + 4 * 7));
	handle = classic_get32(slot);
	if (handle != 0)
		classic_put32(slot, check_load(r, t, hook, handle));
	return 1;
}

/* The result of a routine served to its caller: D0 for a C one, else in the caller's result space (a byte in the high byte of its slot, GUESS C88) */
static void put_result(const struct classic_glue_env *env, struct classic_regs *regs, const struct classic_mm_args *a, uint32_t result)
{
	if (a->result_size == 0)
		return;
	if (!a->pascal)
		cg_set_d(regs, 0, result);
	else if (a->result_size == 1)
		put_sized(env, a->result_at, 2, (result & 0xFFu) << 8);
	else
		put_sized(env, a->result_at, a->result_size, result);
}

/* A JSR to a routine descriptor executes the descriptor's first word, the trap goMixedModeTrap 0xAAFE (RT 6-15 to 6-17), so the stub
   sees, from sp up: the trap's return address (the descriptor + 2), the JSR's return address, then the caller's frame. The routine is
   called as call_routine_on does for the Toolbox (a switch, not a jump to the vector), with the arguments read from the caller's frame by
   the record's procInfo; then the frame is finished for the caller: a Pascal result goes in the caller's result space (a byte in the high
   byte of its slot), a C result in D0, and the Pascal parameters, the JSR's return address and the trap's are popped (GUESS C88). */
static int serve_modeswitch(struct run *r, struct tstate *t)
{
	const struct classic_glue_env *env = &r->l->env;
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	struct classic_mm_target target;
	struct classic_mm_args a;
	enum classic_mm_status status;
	const char *why;
	uint32_t sp = cg_a(regs, 7), upp = classic_get32(cg_host(env, sp)) - 2, result = 0;

	if ((status = classic_mm_resolve(guest_read, (void *)env, env->addr_mask, upp, &target)) != CLASSIC_MM_OK
		|| (status = classic_mm_collect_args(guest_read, (void *)env, sp + 4, target.proc_info, &a)) != CLASSIC_MM_OK) {
		fprintf(r->err, "LaunchCFMApp: %s: %s\n", r->path, classic_mm_message(status));
		return -2;
	}
	if ((why = call_routine_on(r, t, upp, target.proc_info, a.args, NULL, 0, &result, 0)) != NULL) {
		fprintf(r->err, "LaunchCFMApp: %s: %s\n", r->path, why);
		return -2;
	}
	put_result(env, regs, &a, result);
	classic_put32((uint8_t *)&regs->pc, classic_get32(cg_host(env, sp + 4)));
	cg_set_a(regs, 7, sp + 8 + a.pop);
	return 1;
}

static int descriptor_alloc(void *ctx, uint32_t size, uint8_t **host, uint32_t *guest)
{
	struct run *r = ctx;
	void *p = r->l->seam.new_ptr(r->l->seam.ctx, (int32_t)size, 1);

	if (p == NULL)
		return 0;
	*host = p;
	*guest = cg_guest(&r->l->env, p);
	return 1;
}

/* _MixedModeDispatch (0xAA59, the selector in D0.W), entered by the trap's RTS with the return address on top of the stack: NewRoutineDescriptor
   (0) and DisposeRoutineDescriptor (1) for a classic 68k program, in the Pascal frame classic_mm_trap_args reads. New makes the descriptor as the
   CFM-68K import does (GUESS C90), a kPowerPCISA one too, whose JSR serve_modeswitch turns into a call of the PowerPC routine; Dispose frees
   nothing (GUESS U2). Any other selector ends the run with its name. */
static int serve_mm_dispatch(struct run *r, struct tstate *t)
{
	const struct classic_glue_env *env = &r->l->env;
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_mm_mem mem = { r, descriptor_alloc };
	struct classic_mm_args a;
	enum classic_mm_status status;
	unsigned selector = cg_d(regs, 0) & 0xFFFFu;
	uint32_t sp = cg_a(regs, 7), upp = 0;

	if ((status = classic_mm_trap_args(guest_read, (void *)env, selector, sp, &a)) == CLASSIC_MM_OK && selector == CLASSIC_MM_TRAP_NEW
		&& (status = classic_mm_new_descriptor(&r->descriptors, &mem, a.args[0], a.args[1], a.args[2], &upp)) == CLASSIC_MM_OK)
		put_sized(env, a.result_at, 4, upp);
	if (status != CLASSIC_MM_OK) {
		fprintf(r->err, "LaunchCFMApp: %s: _MixedModeDispatch selector %u: %s\n", r->path, selector, classic_mm_message(status));
		return -2;
	}
	cg_rts(env, regs, a.pop);
	return 1;
}

_Static_assert(CLASSIC_IMPORT_STUBS == CLASSIC_MM_IMPORT_COUNT, "an import stub for each import of the table");

/* The procedure information of a selector function, OSErr (OSType, long *) in the Pascal form (Figure 2-6: a 2-byte result, two 4-byte parameters) */
enum { SELECTOR_FUNCTION_PROC_INFO = 0x3E0 };

/* An Appearance Manager call (GUESS C109, C125) or a Navigation Services one (GUESS C143, served by classic_nav.c), by the name of the routine: the
   generated wrapper of classic_mm.c takes the frame's parameters at their own types (an Appearance window or rectangle is a guest pointer through
   cg_ptr, a Navigation pointer a guest address) and returns the result. Out of the engine lock, between the mirror's syncs, as a Toolbox trap's
   Darling function is. */
static uint32_t call_import(struct run *r, enum classic_mm_import which, const struct classic_mm_args *a)
{
	const struct classic_glue_env *env = &r->l->env;
	uint32_t result;

	classic_mirror_before(&r->l->mirror);
	if (env->host_leave)
		env->host_leave(env->call_ctx);
	result = which >= CLASSIC_MM_NAVIGATION_FIRST ? classic_mm_navigation_call(which, env, a->args)
		: classic_mm_appearance_call(which, env, a->args);
	if (env->host_enter)
		env->host_enter(env->call_ctx);
	classic_mirror_after(&r->l->mirror);
	return result;
}

/* The routines that a CFM-68K program calls through the vectors of its imports, served by the import table (classic_mm.h): entered by a JSR, so
   the stack holds the return address and then the parameters. NewRoutineDescriptor and DisposeRoutineDescriptor take the Pascal frame (the
   result in the caller's result space, the callee pops its parameters), as do the Appearance calls (GUESS C109, C125); CallUniversalProc leaves them to
   its caller and returns in D0 (GUESS C91, plan
   task C6-6); NewGestalt and the Navigation calls take the C frame with a callee that pops, the result in D0 (GUESS C105, plan task C5-2b; GUESS C143). */
static int serve_mm_import(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	const struct classic_glue_env *env = &r->l->env;
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_mm_mem mem = { r, descriptor_alloc };
	struct classic_mm_import_call c;
	enum classic_mm_status status;
	const char *why = NULL;
	uint32_t sp = cg_a(regs, 7), result = 0;

	if ((status = classic_mm_import_args(guest_read, (void *)env, st->index, sp, &c)) != CLASSIC_MM_OK) {
		fprintf(r->err, "LaunchCFMApp: %s: %s: %s\n", r->path, classic_mm_import_name(st->index), classic_mm_message(status));
		return -2;
	}
	switch (st->index) {
	case CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR:
		if ((status = classic_mm_new_descriptor(&r->descriptors, &mem, c.a.args[0], c.a.args[1], c.a.args[2], &result)) == CLASSIC_MM_OK)
			put_sized(env, c.a.result_at, 4, result);
		else
			why = classic_mm_message(status);
		break;
	case CLASSIC_MM_DISPOSE_ROUTINE_DESCRIPTOR:  /* nothing is freed: every descriptor lives to the end of the program, as on the PowerPC side (GUESS U2) */
		break;
	case CLASSIC_MM_NEW_GESTALT: {  /* the selector function's own procedure information comes from its descriptor (GUESS C105) */
		struct classic_mm_target target;

		if ((status = classic_mm_resolve(guest_read, (void *)env, env->addr_mask, c.a.args[1], &target)) != CLASSIC_MM_OK)
			why = classic_mm_message(status);
		else if (!target.is_descriptor)
			why = "the selector function is not a routine descriptor";
		else if (target.proc_info != SELECTOR_FUNCTION_PROC_INFO)
			why = "the selector function's procedure information is not that of OSErr (OSType, long *), 0x3E0";
		else
			cg_set_d(regs, 0, (uint16_t)classic_gestalt_new(env, c.a.args[0], c.a.args[1], target.proc_info));
		break;
	}
	case CLASSIC_MM_STD_FILTER_PROC:
		classic_mirror_before(&r->l->mirror);
		if (env->host_leave)
			env->host_leave(env->call_ctx);
		result = classic_StdFilterProc(cg_ptr(env, c.a.args[0]), cg_ptr(env, c.a.args[1]), cg_ptr(env, c.a.args[2]));
		if (env->host_enter)
			env->host_enter(env->call_ctx);
		classic_mirror_after(&r->l->mirror);
		put_result(env, regs, &c.a, result);
		break;
	default:
		if (st->index >= CLASSIC_MM_NAVIGATION_FIRST) {  /* the C frame: the result is in D0, the callee pops (GUESS C143) */
			cg_set_d(regs, 0, call_import(r, st->index, &c.a));
			break;
		}
		if (st->index >= CLASSIC_MM_APPEARANCE_FIRST) {  /* an AppearanceLib import: Darling's own function, out of the engine lock, between the mirror's syncs */
			result = call_import(r, st->index, &c.a);
			put_result(env, regs, &c.a, result);
			break;
		}
		why = call_routine_on(r, t, c.upp, c.proc_info, c.a.args, NULL, 0, &result, 0);
		cg_set_d(regs, 0, result);
	}
	if (why != NULL) {
		fprintf(r->err, "LaunchCFMApp: %s: %s: %s\n", r->path, classic_mm_import_name(st->index), why);
		return -2;
	}
	classic_put32((uint8_t *)&regs->pc, classic_get32(cg_host(env, sp)));
	cg_set_a(regs, 7, sp + 4 + c.a.pop);
	return 1;
}

/* The procedure information of the routines of a fragment (RT 2-13, C convention): an initialization routine takes the init block and returns an
   OSErr, a termination routine is void (void): no parameter and no result (IM PPCSoftware-63). Each is entered through a descriptor over its transition vector (the
   fragment's worlds were registered before init runs, so Mixed Mode reads the vector as a CFM-68K routine). */
enum { CFM_INIT_PROC_INFO = 0xF1, CFM_TERM_PROC_INFO = 0x01, CFM_MAIN_PROC_INFO = 0x31 };

/* Runs the routine at the vector tvect with proc_info and the one argument arg, nested in what is running, and returns its result. A routine that
   cannot run ends the process, naming what. */
static uint32_t call_vector(struct run *r, uint32_t tvect, uint32_t proc_info, uint32_t arg, const char *what)
{
	const struct classic_mm_mem mem = { r, descriptor_alloc };
	struct tstate *t = tstate_of(r);
	enum classic_mm_status status;
	const char *why;
	uint32_t upp, result = 0;

	if (t == NULL)
		why = "no memory for the registers of the thread";
	else if ((status = classic_mm_new_descriptor(&r->descriptors, &mem, tvect, proc_info, CFM_ISA_M68K, &upp)) != CLASSIC_MM_OK)
		why = classic_mm_message(status);
	else
		why = call_routine_on(r, t, upp, proc_info, &arg, NULL, 0, &result, 0);
	if (why != NULL) {
		fprintf(r->err, "LaunchCFMApp: %s: %s: %s\n", r->path, what, why);
		exit(CLASSIC_EXIT_FAILURE);
	}
	return result;
}

/* host.call of the fragments the program loads: the init routine takes the init block, the term routine nothing */
static uint32_t cfm_call_vector(void *ctx, uint32_t tvect, uint32_t arg)
{
	return arg != 0 ? call_vector(ctx, tvect, CFM_INIT_PROC_INFO, arg, "a fragment's initialization routine")
		: call_vector(ctx, tvect, CFM_TERM_PROC_INFO, 0, "a fragment's termination routine");
}

/* host.m68k_call and host.m68k_call0 of the application's own fragment (cfm_run): its init routine (arg = the init block) and its main, which takes
   nothing. The term goes to at_exit_m68k, and what a library's init or term does goes through host.call above. */
static uint32_t app_init(void *ctx, uint32_t tvect, uint32_t arg)
{
	return call_vector(ctx, tvect, CFM_INIT_PROC_INFO, arg, "the application's initialization routine");
}

static uint32_t app_main(void *ctx, uint32_t tvect)
{
	return call_vector(ctx, tvect, CFM_MAIN_PROC_INFO, 0, "the application's main routine");
}

/* The quit of a process (RT 9-8 step 5: the clean-up that ExitToShell performs; RT 1-36: the application's closure is released first, then
   the others oldest first), for CFM-68K and CODE applications alike: the application's term routine runs once, if its init succeeded (it is
   registered only then, so a quit during init runs none, GUESS C107), then the connections the program made with GetMemFragment are released
   with their terms. Only the term has a flag: a quit inside the application's term skips the term and still releases. A quit inside a
   library's term, or on another thread than the one inside an init, finds the table busy: nothing is released. A quit inside a library's
   init releases the others and leaves the fragments whose init is running (GUESS C107, LaunchCFMApp GUESS G9). */
static void run_app_term(struct run *r)
{
	if (!r->term_started) {
		r->term_started = 1;
		if (r->l->app_term != 0)
			call_vector(r, r->l->app_term, CFM_TERM_PROC_INFO, 0, "the application's termination routine");
	}
	if (r->cfm_ready)
		classic_cfm_release_all(&r->cfm);
}

/* The end of the process by ExitToShell: the quit, then exit. The one place that ends the process for a quit, so that no path skips the term. */
static void quit_exit(struct run *r, int status)
{
	classic_reshandles_run_warnings(&r->l->mem);
	run_app_term(r);
	classic_update_resource_files();
	classic_driver_goodbye();
	print_unserved(r);
	if (classic_idle_traced)
		classic_idle_trace_end();
	exit(status);
}

static void app_at_exit(void *ctx, uint32_t tvect)
{
	((struct run *)ctx)->l->app_term = tvect;
}

/* The start of a CFM-68K application (RT 9-8 steps 4 to 6): cfm_run calls its init routine with the init block, registers its term and calls main.
   An init that returns an error ends the run with no term registered and main never called (RT 1-35: preparation fails; GUESS C104, C107). The
   status of the run is the low 8 bits of main's D0, as for a PowerPC application (cfm_main.c); a D0 other than 0 is also said (GUESS C104). */
static int run_cfm_app(struct run *r)
{
	const struct cfm_host h = { .ctx = r, .runs_m68k = 1, .m68k_ctx = r, .m68k_call = app_init, .m68k_call0 = app_main, .at_exit_m68k = app_at_exit };
	struct cfm_error ce;
	uint32_t result = 0;

	if (cfm_run(&r->l->cfm68k->fragment, &h, r->l->init_block.address, &result, &ce) != CFM_OK) {
		if (ce.status == CFM_ERR_INIT)
			fprintf(r->err, "LaunchCFMApp: %s: the application's initialization routine returned the error %d\n", r->path, (int)(int64_t)ce.value);
		else
			fprintf(r->err, "LaunchCFMApp: %s: the application cannot be started (CFM status %d)\n", r->path, (int)ce.status);
		return CLASSIC_EXIT_FAILURE;
	}
	r->l->main_result = result;
	run_app_term(r);
	if (result != 0)
		fprintf(r->err, "LaunchCFMApp: %s: main returned 0x%08x\n", r->path, result);
	return (int)(result & 0xFFu);
}

static struct classic_cfm *cfm_of(struct run *r)
{
	if (!r->cfm_ready) {
		classic_cfm68k_host_init(&r->cfm_adapter, &r->l->img, r->host);
		classic_cfm68k_adapter_set_call(&r->cfm_adapter, cfm_call_vector, r);
		if (!classic_cfm_init(&r->cfm, &r->cfm_adapter.host, guest_read, (void *)&r->l->env))
			return NULL;
		r->cfm.read_fork = r->l->fork_read;
		if (r->l->ppc_host != NULL) {  /* PowerPC fragments go to a table of their own, refused under 24-bit addressing (GUESS C157) */
			classic_cfm_set_powerpc(&r->cfm, r->l->ppc_host, r->l->img.addr24);
			classic_cfm_set_lowmem(&r->cfm, r->l->img.lowmem.address);  /* and share the program's low memory (GUESS C162) */
		}
		r->cfm_ready = 1;
	}
	return &r->cfm;
}

/* _CodeFragmentDispatch (0xAA5A), entered by the trap's RTS with the return address on top of the stack (classic_cfm.h: the frame). A call that is
   not served ends the run with the sentence classic_cfm gives. It runs on the engine thread with the engine lock held: the table's init and term
   routines run nested in this call; a call the API gets from inside an init is served, one from a term or from another thread meanwhile is
   refused there (GUESS C99). */
static int serve_cfm(struct run *r, struct tstate *t)
{
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	struct classic_cfm *c;
	char why[240];
	uint32_t pop = 0;

	if (!engine_held_by_me(r)) {
		fprintf(r->err, "LaunchCFMApp: %s: the Code Fragment Manager was entered without the engine lock\n", r->path);
		abort();
	}
	if ((c = cfm_of(r)) == NULL) {
		fprintf(r->err, "LaunchCFMApp: %s: no memory for the Code Fragment Manager's connection table\n", r->path);
		return -2;
	}
	if (!classic_cfm_serve(c, &r->l->env, cg_a(regs, 7), &pop, why, sizeof why)) {
		fprintf(r->err, "LaunchCFMApp: %s: %s\n", r->path, why);
		return -2;
	}
	if (c->ppc_refusals != 0 && r->ppc_refusals_said == 0)
		fprintf(r->err, "LaunchCFMApp: %s: warning: a PowerPC fragment was refused (cfragArchitectureErr): the program runs with 24-bit addressing, "
			"which a PowerPC Macintosh does not have; DARLING_M68K_ADDRESSING=32 runs it with 32-bit addressing\n", r->path);
	r->ppc_refusals_said = c->ppc_refusals;
	cg_rts(&r->l->env, regs, pop);
	return 1;
}

/* The routine of a Toolbox function that a thread calls back: on the engine's thread (nested in the trap it is serving) or on another thread (a
   Sound Manager completion or double-back routine), which waits until the engine's thread is not running 68k code and then runs the routine on
   a stack of its own. Only one thread runs 68k code at a time. */
static const char *run_call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result)
{
	struct run *r = ctx;
	int took = !engine_held_by_me(r);
	struct tstate *t;
	const char *why;

	if (took) {
		__sync_fetch_and_add(&r->waiting, 1);
		engine_lock(r);
		__sync_fetch_and_sub(&r->waiting, 1);
	}
	if (took && r->ended) {
		engine_unlock(r);
		return "the run of the program has ended";
	}
	t = tstate_of(r);
	/* A call from inside a trap has the zone's master pointers without their flag bytes, and the Toolbox code that called reads through
	   them: the routine's own traps publish the flag bytes again, so they are taken back when it returns */
	struct classic_zone *zone = r->l->mem.zone;
	int plain = zone != NULL && !classic_zone_published(zone);
	why = t != NULL ? call_routine_on(r, t, proc, proc_info, args, bufs, nbufs, result, 0) : "no memory for the registers of the thread";
	if (plain)
		classic_zone_absorb(zone);
	if (took)
		engine_unlock(r);
	return why;
}

CLASSIC_LATE(void *, GetResource, (uint32_t type, int16_t id), (type, id))
CLASSIC_LATE_VOID(HLock, (void *h), (h))
CLASSIC_LATE_VOID(HNoPurge, (void *h), (h))

/* _Pack1 (Inside Macintosh volume I, Package Manager: a package is a 'PACK' resource that its trap brings in and jumps to). Darling builds the
   System's packages in and has none with the ID 1, so this one is what the resource chain has, that is a program's own 'PACK' 1: its first byte is
   entered with the stack and the registers as the caller left them at the trap, so the routine returns to the caller itself. 0 when there is no such
   resource: the trap is then reported like any other that is not served.
   Test: tests/m68k-classic/pack1. */
static int serve_app_package(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	enum { PACK_TYPE = 0x5041434B, APP_PACKAGE_ID = 1 };
	const struct classic_glue_env env = r->l->env;
	uint32_t code = 0, handle;
	void *h;

	if (st->kind != CLASSIC_STUB_TOOLBOX || st->name == NULL || strcmp(st->name, "Pack1"))
		return 0;
	classic_mirror_before(&r->l->mirror);
	/* a program that keeps its resources packed has the routine in the Resource Manager's check-load vector unpack the code (classic_glue.h) */
	if (!classic_checked_code(&env, PACK_TYPE, APP_PACKAGE_ID, &code, &handle)) {
		if (r->l->mem.zone != NULL) {
			if ((h = classic24_GetResource((int32_t)PACK_TYPE, APP_PACKAGE_ID)) != NULL)
				classic24_HLock(h);
		} else if ((h = GetResource(PACK_TYPE, APP_PACKAGE_ID)) != NULL) {
			HNoPurge(h);
			HLock(h);
		}
		if (h != NULL)
			code = classic_get32(h) & (env.addr_mask ? env.addr_mask : 0xFFFFFFFFu);
	}
	classic_mirror_after(&r->l->mirror);
	if (code == 0)
		return 0;
	classic_put32(t->regs + offsetof(struct m68k_regs, pc), code);
	return 1;
}

/* The stub of the System's 'CDEF' 0 (ClassicSystem.rsrc, Controls.r) reaches Darling's standard buttons the same way, with its own selector. The
   stack on entry: the stub's return address, the selector, the return address of the caller of the definition, its parameters (a control definition
   function, Pascal order: the parameter, the message, the control, the variation code) and the 4 bytes of its result. 1 when it was that call. */
enum { STANDARD_CDEF_SELECTOR = 0x7FFE };

static int serve_standard_cdef(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;
	uint32_t param, result;
	int16_t message;
	uint8_t *sp;

	if (st->kind != CLASSIC_STUB_TOOLBOX || st->name == NULL || strcmp(st->name, "Pack0"))
		return 0;
	sp = cg_host(&env, cg_a(regs, 7));
	if (classic_get16(sp + 4) != STANDARD_CDEF_SELECTOR)
		return 0;
	param = classic_get32(sp + 10);
	message = (int16_t)classic_get16(sp + 14);
	classic_mirror_before(&r->l->mirror);
	/* the parameter of calcCRgns (2), calcCntlRgn (10) and calcThumbRgn (11) is a region; the others are values */
	result = (uint32_t)classic_standard_cdef((int16_t)classic_get16(sp + 20), cg_ptr(&env, classic_get32(sp + 16)), message,
		message == 2 || message == 10 || message == 11 ? cg_ptr(&env, param) : (void *)(uintptr_t)param);
	classic_mirror_after(&r->l->mirror);
	classic_put32(sp + 22, result);
	cg_rts(&env, regs, 2);
	return 1;
}

/* The stub of the System's 'LDEF' 0 (ClassicSystem.rsrc, Lists.r) reaches Darling's standard list definition through _Pack0 with a selector that is not
   one of the List Manager package's. The stack on entry: the stub's return address, the selector, the return address of the caller of the definition and
   its parameters (a list definition procedure, Pascal order: the message, selected, the cell's rectangle, the cell, dataOffset, dataLen, the list). The
   two words of the stub's own are popped; the stub then returns to the caller and pops the parameters. 1 when it was that call. */
enum { STANDARD_LDEF_SELECTOR = 0x7FFF };

static int serve_standard_ldef(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;
	uint8_t *sp;

	if (st->kind != CLASSIC_STUB_TOOLBOX || st->name == NULL || strcmp(st->name, "Pack0"))
		return 0;
	sp = cg_host(&env, cg_a(regs, 7));
	if (classic_get16(sp + 4) != STANDARD_LDEF_SELECTOR)
		return 0;
	classic_mirror_before(&r->l->mirror);
	classic_standard_ldef((int16_t)classic_get16(sp + 28), sp[26], cg_ptr(&env, classic_get32(sp + 22)), classic_get32(sp + 18),
		(int16_t)classic_get16(sp + 16), (int16_t)classic_get16(sp + 14), cg_ptr(&env, classic_get32(sp + 10)));
	classic_mirror_after(&r->l->mirror);
	cg_rts(&env, regs, 2);
	return 1;
}

/* The stub of the System's 'MDEF' 0 (ClassicSystem.rsrc, Windows.r) reaches Darling's standard menu definition the same way, with its own selector.
   The stack on entry: the stub's return address, the selector, the return address of the caller of the definition and its parameters (a menu
   definition procedure, Pascal order: the message, the MenuHandle, VAR menuRect, hitPt, VAR whichItem). 1 when it was that call. */
enum { STANDARD_MDEF_SELECTOR = 0x7FFD };

static int serve_standard_mdef(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;
	uint8_t *sp;

	if (st->kind != CLASSIC_STUB_TOOLBOX || st->name == NULL || strcmp(st->name, "Pack0"))
		return 0;
	sp = cg_host(&env, cg_a(regs, 7));
	if (classic_get16(sp + 4) != STANDARD_MDEF_SELECTOR)
		return 0;
	classic_mirror_before(&r->l->mirror);
	classic_standard_mdef((int16_t)classic_get16(sp + 26), cg_ptr(&env, classic_get32(sp + 22)), cg_ptr(&env, classic_get32(sp + 18)),
		(int16_t)classic_get16(sp + 14), (int16_t)classic_get16(sp + 16), cg_ptr(&env, classic_get32(sp + 10)));
	classic_mirror_after(&r->l->mirror);
	cg_rts(&env, regs, 2);
	return 1;
}

/* NewGestalt ($A3AD) and ReplaceGestalt ($A5AD) of a 68k program share the stub of Gestalt (the slot of the trap number); the trap word in D1
   tells them apart. D0 is the selector, A0 the address of the selector function; D0 gives the result, and ReplaceGestalt gives the old
   function's address in A0. 1 when it was one of the two. */
static int serve_gestalt_register(struct run *r, struct tstate *t, const struct classic_stub *st)
{
	struct classic_regs *regs = (struct classic_regs *)t->regs;
	const struct classic_glue_env env = r->l->env;
	unsigned op = trap_word(t, st) & 0x0FFFu;
	uint32_t old = 0;
	int16_t err;

	if (st->kind != CLASSIC_STUB_OS || st->name == NULL || strcmp(st->name, "Gestalt") || (op != 0x3AD && op != 0x5AD))
		return 0;
	if (op == 0x3AD) {
		err = classic_gestalt_new_68k(&env, cg_d(regs, 0), cg_a(regs, 0));
	} else {
		err = classic_gestalt_replace(&env, cg_d(regs, 0), cg_a(regs, 0), &old);
		cg_set_a(regs, 0, old);
	}
	cg_set_d(regs, 0, (uint32_t)(int32_t)err);
	cg_rts(&env, regs, 0);
	return 1;
}

/* The interrupt mask (SR bits 8 to 10) of a context, from its current register block: the engine stored it at the last POLL, trap or
   return, and the A-line exception and the dispatcher leave the mask as the application had it (classic_dispatch.s restores the SR; Moira
   changes the mask only for an interrupt). A nested call's block starts as its caller's, so a mask raised in a callback lives in the block that t->regs names. */
static unsigned sr_mask(const struct tstate *t)
{
	return classic_get16(t->regs + offsetof(struct m68k_regs, sr)) & SR_MASK_BITS;
}

/* Under the lock: whether any context that runs 68k code has interrupts masked (GUESS C113: any non-zero mask blocks level-1 tasks) */
static int interrupts_masked(const struct run *r)
{
	const struct tstate *t;

	if (sr_mask(&r->main) != 0)
		return 1;
	for (t = r->active; t != NULL; t = t->anext)
		if (sr_mask(t) != 0)
			return 1;
	return 0;
}

/* The routine of an interrupt task (a VBL task) from a thread that is not the engine's: it waits, with the lock let go of and without
   counting as a waiter (a counted waiter makes the engine's thread sleep between its slices), until no context masks interrupts, then asks
   go whether the task is still wanted (it may have been removed meanwhile) and runs the routine with mask 1. */
static const char *run_call68k_irq(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result, int (*go)(void *go_ctx), void *go_ctx)
{
	struct run *r = ctx;
	struct tstate *t;
	const char *why;

	if (pthread_equal(pthread_self(), r->main_thread))  /* not engine_held_by_me: the engine's thread is in host_leave inside a trap */
		return "an interrupt routine is called from the thread that runs the application";
	for (;;) {
		__sync_fetch_and_add(&r->waiting, 1);
		engine_lock(r);
		__sync_fetch_and_sub(&r->waiting, 1);
		if (r->ended) {
			engine_unlock(r);
			return NULL;
		}
		if (!interrupts_masked(r))
			break;
		engine_unlock(r);
		usleep(1000);
	}
	*result = 0;
	if (go != NULL && !go(go_ctx)) {
		engine_unlock(r);
		return NULL;
	}
	t = tstate_of(r);
	why = t != NULL ? call_routine_on(r, t, proc, proc_info, args, bufs, nbufs, result, 1) : "no memory for the registers of the thread";
	engine_unlock(r);
	return why;
}

/* Whether the address is memory of the 68k program that no native code is in. Under the engine lock: Timer's service thread asks, with no lock
   (Timer.cpp:110-117), and the engine's thread appends image regions (tstate_of) and loads and unloads segments meanwhile. A 32-bit program's heap is
   Carbon's own memory, which no range tells from a native pointer, so a routine of it that nobody registered is not found. */
static int run_is_68k_address(void *ctx, uint32_t address)
{
	struct run *r = ctx;
	int took = !engine_held_by_me(r), yes;
	int16_t id;
	uint32_t offset;

	if (took) {
		__sync_fetch_and_add(&r->waiting, 1);
		engine_lock(r);
		__sync_fetch_and_sub(&r->waiting, 1);
	}
	yes = !r->ended && (classic_image_at(&r->l->img, address, 1) != NULL || classic_segload_locate(&r->l->seg, address, &id, &offset)
		|| (r->l->mem.zone != NULL && classic_zone_owns(r->l->mem.zone, address)));
	if (took)
		engine_unlock(r);
	return yes;
}

/* ---- the 68K side of the PowerPC code's Mixed Mode (GUESS C162) ----
   PowerPC code that the program loaded calls 68k code through CallUniversalProc and makes descriptors of 68k routines with NewRoutineDescriptor
   (Inside Macintosh: PowerPC System Software, ch. 2, "Calling 68K Code From PowerPC Code"): the bridge of the launcher reaches these, so that the
   routine runs on this engine, nested in the mode switch that entered the PowerPC code (or, on another thread, as a Toolbox callback does), with
   the program's A5 world, low memory and traps. The engine lock is taken when the caller does not hold it. */
static int take_engine(struct run *r)
{
	if (engine_held_by_me(r))
		return 0;
	__sync_fetch_and_add(&r->waiting, 1);
	engine_lock(r);
	__sync_fetch_and_sub(&r->waiting, 1);
	return 1;
}

/* What native code (the Toolbox: a Time Manager task, a filter or an action procedure) calls for proc, when proc is a PowerPC routine of a
   fragment the 68k program loaded: proc is the routine's transition vector (its first word is code of a PowerPC fragment) or a routine
   descriptor with a PowerPC record ("Inside Macintosh: PowerPC System Software", Mixed Mode Manager). NULL for anything else. */
static void *run_powerpc_callable(void *ctx, uint32_t proc)
{
	struct run *r = ctx;
	const struct classic_glue_env *env = &r->l->env;
	struct classic_mm_target target;
	uint32_t vector = 0, code = 0, thunk = 0;
	int took;

	if (cfm_launch_in_code == NULL || proc == 0)
		return NULL;
	took = take_engine(r);
	if (!r->ended) {
		if (classic_mm_resolve(guest_read, (void *)env, env->addr_mask, proc, &target) == CLASSIC_MM_OK && target.powerpc)
			vector = target.pc;
		else if (!cfm_launch_in_code(proc) && guest_read((void *)env, proc, 4, &code) && cfm_launch_in_code(code))
			vector = proc;
		if (vector != 0 && powerpc_thunk(r, vector, &thunk) != NULL)
			thunk = 0;
	}
	if (took)
		engine_unlock(r);
	return (void *)(uintptr_t)thunk;
}

/* NewRoutineDescriptor(proc, procInfo, kPowerPCISA) from PowerPC code in a 68k program: a descriptor in the program's pool, which 68k code can
   call with a JSR (the thunk a PowerPC program gets is native code, which a 68k engine cannot run), PowerPC code through CallUniversalProc and
   the Toolbox through run_powerpc_callable */
static int mm68k_new_powerpc_descriptor(void *ctx, uint32_t vector, uint32_t proc_info, uint32_t *descriptor)
{
	struct run *r = ctx;
	const struct classic_mm_mem mem = { r, descriptor_alloc };
	int took = take_engine(r), ok;

	ok = !r->ended && classic_mm_new_descriptor(&r->descriptors, &mem, vector, proc_info, CFM_ISA_POWERPC, descriptor) == CLASSIC_MM_OK;
	if (took)
		engine_unlock(r);
	return ok;
}

/* NewRoutineDescriptor(proc, procInfo, kM68kISA) from PowerPC code: a descriptor in the program's pool, the same that 68k code gets for the same
   arguments, which 68k code can call with a JSR and the Toolbox and PowerPC code through CallUniversalProc */
static int mm68k_new_descriptor(void *ctx, uint32_t proc, uint32_t proc_info, uint32_t *descriptor)
{
	struct run *r = ctx;
	const struct classic_mm_mem mem = { r, descriptor_alloc };
	int took = take_engine(r), ok;

	ok = !r->ended && classic_mm_new_descriptor(&r->descriptors, &mem, proc, proc_info, CFM_ISA_M68K, descriptor) == CLASSIC_MM_OK;
	if (took)
		engine_unlock(r);
	return ok;
}

/* Whether CallUniversalProc of upp from PowerPC code runs 68k code: a routine descriptor whose routine for a 68k caller is a 68k one (a PowerPC
   caller would take a PowerPC record: one that has it is not 68k code), or a pointer that is no descriptor and lies in the program's 68k memory
   (a procedure pointer that 68k code gave). A PowerPC transition vector or the thunk of a PowerPC descriptor is neither. */
static int mm68k_is_68k(void *ctx, uint32_t upp)
{
	struct run *r = ctx;
	const struct classic_glue_env *env = &r->l->env;
	struct classic_mm_target target;
	struct cfm_rd_record record;

	if (upp == 0 || classic_mm_resolve(guest_read, (void *)env, env->addr_mask, upp, &target) != CLASSIC_MM_OK || target.powerpc)
		return 0;
	if (target.is_descriptor)
		return !(cfm_rd_parse(guest_read, (void *)env, upp, CFM_ISA_POWERPC, &record) && record.isa == CFM_ISA_POWERPC);
	return run_is_68k_address(r, upp & env->addr_mask);
}

/* The record of a PowerPC thunk's procedure information is the launcher's (its 68K engine calls thunks); 68k code here calls PowerPC routines
   through descriptors (classic_mm), so there is nothing to note */
static int mm68k_note_powerpc(void *ctx, uint32_t thunk, uint32_t vector, uint32_t proc_info)
{
	(void)ctx; (void)thunk; (void)vector; (void)proc_info;
	return 1;
}

/* CallUniversalProc of a 68k routine from PowerPC code: the parameters (args, in order) are laid out on the engine as the procedure information
   says and the routine runs nested. The low-memory mirror is brought up to date for the 68k code first, and what it changed goes back after, as
   around a trap. */
static const char *mm68k_call(void *ctx, uint32_t upp, uint32_t proc_info, const uint32_t *args, uint32_t *result)
{
	struct run *r = ctx;
	int took = take_engine(r);
	struct tstate *t;
	const char *why;

	if (r->ended) {
		if (took)
			engine_unlock(r);
		return "CallUniversalProc of a 68k routine: the run of the program has ended";
	}
	t = tstate_of(r);
	classic_mirror_after(&r->l->mirror);
	why = t != NULL ? call_routine_on(r, t, upp, proc_info, args, NULL, 0, result, 0) : "no memory for the registers of the thread";
	classic_mirror_before(&r->l->mirror);
	if (took)
		engine_unlock(r);
	return why;
}

/* A vertical retrace task that PowerPC code installs is the PowerPC side's: 68k code here installs its own through the trap (classic_run's VBL path) */
static int mm68k_is_68k_task(void *ctx, uint32_t task)
{
	(void)ctx; (void)task;
	return 0;
}

static const char *mm68k_call_direct(void *ctx, const uint32_t regs[CFM_INVOKE_ARGS], uint32_t *result)
{
	(void)ctx; (void)regs; (void)result;
	return "Mixed Mode: a direct call of a 68K thunk of the launcher's engine in a classic 68k program, which makes none";
}

static void route_mixed_mode(struct run *r)
{
	const struct cfm_host *ppc = r->l->ppc_host;

	if (ppc == NULL || ppc->route_mixed_mode_68k == NULL)
		return;
	r->mm68k = (struct cfm_mm68k_ops){
		.ctx = r, .new_descriptor = mm68k_new_descriptor, .is_68k = mm68k_is_68k, .note_powerpc = mm68k_note_powerpc, .call = mm68k_call,
		.is_68k_task = mm68k_is_68k_task, .call_code = mm68k_call, .call_direct = mm68k_call_direct,
		.new_powerpc_descriptor = mm68k_new_powerpc_descriptor,
	};
	ppc->route_mixed_mode_68k(&r->mm68k);
	r->mm68k_routed = 1;
}

static void unroute_mixed_mode(struct run *r)
{
	if (r->mm68k_routed)
		r->l->ppc_host->route_mixed_mode_68k(NULL);
	r->mm68k_routed = 0;
}

/* The traps that the engine serves itself (libdarling-m68k): the three SANE packages, FP68K (_Pack4), Elems68K (_Pack5) and DecStr68K
   (_Pack7), and the stub that a SANE halt handler returns to, which the engine reaches only through the halt frame it builds: the stub
   of exception vector 0, the initial stack pointer of a reset, which an application never takes. A package call that the engine does
   not serve (a selector of the Binary-Decimal Conversion Package, say) goes on to the stub's native handler. */
static void bind_engine_stubs(struct run *r)
{
	const struct classic_image *img = &r->l->img;
	uint32_t n;

	for (n = 1; n < img->nstubs; n++) {
		const struct classic_stub *st = &img->stubs[n];

		if (st->kind == CLASSIC_STUB_VECTOR && st->index == 0)
			m68k_set_stub(r->ctx, n, M68K_STUB_SANE_HALT);
		else if (st->kind == CLASSIC_STUB_TOOLBOX && st->name != NULL && !strcmp(st->name, "Pack4"))
			m68k_set_stub(r->ctx, n, M68K_STUB_PACK4);
		else if (st->kind == CLASSIC_STUB_TOOLBOX && st->name != NULL && !strcmp(st->name, "Pack5"))
			m68k_set_stub(r->ctx, n, M68K_STUB_PACK5);
		else if (st->kind == CLASSIC_STUB_TOOLBOX && st->name != NULL && !strcmp(st->name, "Pack7"))
			m68k_set_stub(r->ctx, n, M68K_STUB_PACK7);
	}
}

static void desk_pstr(uint8_t out[256], const char *text)
{
	size_t n = strlen(text);

	if (n > 255)
		n = 255;
	out[0] = (uint8_t)n;
	memcpy(out + 1, text, n);
}

/* A classic application that is opened again gets the reopen event, and comes to the front (HIToolbox). The handler makes
   the process one that Apple events reach; a program that handles the event itself installs its own over it. */
static int16_t reopened(const void *event, void *reply, void *refcon)
{
	(void)event; (void)reply; (void)refcon;
	return 0;
}

/* A program's Apple events wait for its event loop from the start: its handlers run when it calls AEProcessAppleEvent, not
   while it is still starting up (HIToolbox). */
static void queue_apple_events(void)
{
	void (*queue)(void) = (void *)classic_glue_import("_HIClassicQueueAppleEvents");

	if (queue != NULL)
		queue();
}

static void take_reopen_events(void)
{
	int16_t (*install)(uint32_t, uint32_t, int16_t (*)(const void *, void *, void *), void *, uint8_t) =
		(void *)classic_glue_import("AEInstallEventHandler");

	if (install != NULL)
		install(0x61657674u /* 'aevt' */, 0x72617070u /* 'rapp' */, reopened, NULL, 1);
}

static void desk_host_selection(int32_t selection, void *apple, int *quit)
{
	uint16_t menu = (uint16_t)((uint32_t)selection >> 16), item = (uint16_t)selection;

	if (menu == 128 && item != 0) {
		uint8_t name[256] = { 0 };

		classic_menu_GetMenuItemText(apple, (int16_t)item, name);
		(void)classic_desk_open(name);
	} else if (menu == 129 && item == 1) {
		int16_t ref_num;
		void *front = classic_FrontWindow();

		if (classic_desk_window(front, &ref_num))
			classic_desk_close(ref_num);
	} else if (menu == 129 && item == 3)
		*quit = 1;
	else if (menu == 130 && item != 0)
		(void)ClassicSystemEdit((int16_t)(item - 1));
}

/* System 7 supplied an application shell when a stand-alone desk accessory was opened. This is that shell:
   the DRVR remains the program, and all interaction reaches it through the public Desk Manager entry points. */
static int run_desk_host(struct run *r)
{
	typedef void (*draw_fn)(void);
	uint8_t apple_title[] = { 1, 0x14 }, file_title[256], edit_title[256], file_items[256], edit_items[256];
	uint8_t accessory_name[256] = { 0 }, event[16] = { 0 };
	void *apple, *file, *edit;
	draw_fn draw = (draw_fn)classic_glue_import("DrawMenuBar");
	void (*hilite)(int16_t) = (void (*)(int16_t))classic_glue_import("HiliteMenu");
	uint32_t name_at;
	int quit = 0;

	/* The accessory finds QuickDraw's globals as in any application: A5 points at the pointer to the port, which is the
	   last of the globals, below A5 (Inside Macintosh volume I, QuickDraw, "InitGraf") */
	classic_InitGraf(cg_host(&r->l->env, r->l->img.a5 - 4));  /* a guest address, in a window too */
	classic_InitFonts();
	classic_InitWindows();
	classic_InitMenus();
	desk_pstr(file_title, "File");
	desk_pstr(edit_title, "Edit");
	desk_pstr(file_items, "Close;(-;Quit");
	desk_pstr(edit_items, "Undo;(-;Cut;Copy;Paste;Clear");
	apple = classic_menu_NewMenu(128, apple_title);
	file = classic_menu_NewMenu(129, file_title);
	edit = classic_menu_NewMenu(130, edit_title);
	if (apple == NULL || file == NULL || edit == NULL)
		return CLASSIC_EXIT_FAILURE;
	classic_menu_AppendResMenu(apple, 0x44525652u);
	classic_menu_AppendMenu(file, file_items);
	classic_menu_AppendMenu(edit, edit_items);
	classic_menu_SetItemCmd(file, 1, 'W');
	classic_menu_SetItemCmd(file, 3, 'Q');
	classic_menu_SetItemCmd(edit, 1, 'Z');
	classic_menu_SetItemCmd(edit, 3, 'X');
	classic_menu_SetItemCmd(edit, 4, 'C');
	classic_menu_SetItemCmd(edit, 5, 'V');
	classic_menu_InsertMenu(apple, 0);
	classic_menu_InsertMenu(file, 0);
	classic_menu_InsertMenu(edit, 0);
	if (draw != NULL)
		draw();
	if (classic_desk_open_index(1, accessory_name) == 0)
		return CLASSIC_EXIT_FAILURE;
	if (classic_lowmem_address("CurApName", 32, &name_at, &(struct classic_error){ 0 }) == CLASSIC_OK) {
		memset(r->l->img.lowmem.host + name_at, 0, 32);
		memcpy(r->l->img.lowmem.host + name_at, accessory_name,
			accessory_name[0] < 31 ? 1u + accessory_name[0] : 32u);
	}
	while (!quit && classic_desk_any_open()) {
		uint8_t window[4] = { 0 };
		uint16_t what;
		int16_t part;

		if (!classic_desk_any_window())
			break;
		ClassicSystemTask();
		if (!classic_WaitNextEventRaw((int16_t)0xFFFF, event, 1, NULL))
			continue;
		what = classic_get16(event);
		if (ClassicSystemEvent(event))
			continue;
		if ((what == 3 || what == 5) && (classic_get16(event + 14) & 0x0100u)) {
			desk_host_selection(classic_menu_MenuKey((int16_t)(classic_get32(event + 2) & 0xFFu)), apple, &quit);
			if (hilite != NULL)
				hilite(0);
			continue;
		}
		if (what != 1)
			continue;
		part = classic_FindWindow(classic_get32(event + 10), window);
		if (part == 2)
			ClassicSystemClick(event, classic_alias_host(classic_get32(window)));  /* a guest address, in a window too */
		else if (part == 1) {
			desk_host_selection(classic_menu_MenuSelect(classic_get32(event + 10)), apple, &quit);
			/* the application unhighlights the title once it has handled the choice (Inside Macintosh volume I, Menu
			   Manager) */
			if (hilite != NULL)
				hilite(0);
		}
	}
	return 0;
}

int classic_run(struct classic_launch *l, const struct classic_host *host, const char *path, FILE *err)
{
	struct run r = { .l = l, .host = host, .err = err, .path = path, .main_thread = pthread_self() };
	struct classic_error e;
	int status;

	/* The trap dispatcher and the stubs are in ROM on a Macintosh: nothing may change them here either. A write to them ends the run with
	   its report, instead of a failure somewhere later. */
	mprotect(l->img.support.host, l->img.support.length, PROT_READ);
	pthread_mutex_init(&r.lock, NULL);
	r.report_unserved = getenv(CLASSIC_UNSERVED_ENV) != NULL && !strcmp(getenv(CLASSIC_UNSERVED_ENV), "report");
	if (pthread_once(&states_once, states_key_make) != 0 || !states_key_ok || !host->map(host->ctx, REG_BLOCK_BYTES, &r.main.regs, &r.main.regs_at)) {
		fprintf(err, "LaunchCFMApp: %s: no memory for the engine's registers\n", path);
		return CLASSIC_EXIT_FAILURE;
	}
	if (classic_events_init(l->img.lowmem.host, &e) != CLASSIC_OK) {
		fprintf(err, "LaunchCFMApp: %s: %s\n", path, e.message);
		return CLASSIC_EXIT_FAILURE;
	}
	r.ctx = l->create_engine != NULL
		? l->create_engine(&l->env, engine_model(l->model), l->img.lowmem.address, l->img.native_base, l->img.nstubs)
		: m68k_create(engine_model(l->model), l->img.lowmem.address, l->img.native_base, l->img.nstubs);
	if (r.ctx == NULL) {
		fprintf(err, "LaunchCFMApp: %s: the 68k engine could not be created\n", path);
		return CLASSIC_EXIT_FAILURE;
	}
	if (l->img.addr24 && !m68k_set_address_bits(r.ctx, 24)) {
		fprintf(err, "LaunchCFMApp: %s: the 68k engine cannot run with 24-bit addressing\n", path);
		m68k_destroy(r.ctx);
		return CLASSIC_EXIT_FAILURE;
	}
	bind_engine_stubs(&r);
	classic_idle_trace_init();
	/* with DARLING_M68K_TRACE=traps set, the engine's trace names each trap and says how it is served */
	if (classic_trace_attach(host, &l->img, r.ctx, &e) != CLASSIC_OK)
		fprintf(err, "LaunchCFMApp: %s: the trace tables could not be made: %s\n", path, e.message);
	start_registers(&r);
	pthread_mutex_lock(&states_lock);
	live_run = &r;
	r.gen = ++live_gen;
	pthread_mutex_unlock(&states_lock);
	l->env.call68k = run_call68k;
	l->env.call68k_irq = run_call68k_irq;
	l->env.is_68k_address = run_is_68k_address;
	l->env.powerpc_callable = run_powerpc_callable;
	l->env.read_guest = guest_read;
	l->env.call_ctx = &r;
	program_env = &l->env;
	if (l->env.addr_mask && l->qd.qd != NULL && l->qd.qd->set_address_mask != NULL)
		l->qd.qd->set_address_mask(l->qd.qd->ctx, l->env.addr_mask, program_owns);
	l->env.host_leave = host_leave;
	l->env.host_held = host_held;
	l->env.host_enter = host_enter;
	l->code_hook = segment_code_hook;
	l->env.checked_resource = checked_resource;
	l->code_hook_ctx = &r;
	loader_run = &r;
	classic_resource_loader_install(resource_loader);
	classic_callable_begin(&l->env);
	classic_dialogs_set_std_filter(classic_stub_address(&l->img, l->img.import_first + CLASSIC_MM_STD_FILTER_PROC));
	classic_dcmp_install();
	route_mixed_mode(&r);
	engine_lock(&r);
	queue_apple_events();
	take_reopen_events();
	if (l->kind == CLASSIC_KIND_DESK) {
		status = run_desk_host(&r);
	} else if (l->kind == CLASSIC_KIND_CFM68K) {
		status = run_cfm_app(&r);
	} else {
		switch (pump(&r, &r.main)) {
		case PUMP_FAIL:
			status = CLASSIC_EXIT_FAILURE;
			break;
		default:  /* the entry point returned or called ExitToShell: either way the process quits */
			run_app_term(&r);
			status = 0;
		}
	}
	if (status != CLASSIC_EXIT_FAILURE) {  /* a crash runs no clean-up */
		classic_update_resource_files();
		classic_driver_goodbye();
	}
	r.ended = 1;
	print_unserved(&r);
	if (classic_idle_traced)
		classic_idle_trace_end();
	engine_unlock(&r);
	unroute_mixed_mode(&r);
	classic_callable_end();  /* Timer's service thread may be inside run_is_68k_address or a fire that waits for the mask */
	pthread_mutex_lock(&states_lock);  /* a thread that ends from now on frees its state; the idle ones go now */
	live_run = NULL;
	while (r.free_states != NULL) {
		struct tstate *t = r.free_states;

		r.free_states = t->next;
		free(t);
	}
	pthread_mutex_unlock(&states_lock);
	l->env.call68k = NULL;
	l->env.call68k_irq = NULL;
	l->env.is_68k_address = NULL;
	l->env.powerpc_callable = NULL;
	l->env.call_ctx = NULL;
	l->env.host_leave = NULL;
	l->env.host_held = NULL;
	l->env.host_enter = NULL;
	l->code_hook = NULL;
	l->env.checked_resource = NULL;
	l->code_hook_ctx = NULL;
	classic_resource_loader_install(NULL);
	loader_run = NULL;
	free(r.cl.fork);
	free(r.unserved);
	classic_gestalt_reset();  /* its selector functions hold &r, which ends here */
	m68k_destroy(r.ctx);
	if (r.cfm_ready)
		classic_cfm_destroy(&r.cfm);
	if (r.ppc_upp_ready)
		cfm_upp_destroy(&r.ppc_upp);
	classic_mm_pool_free(&r.descriptors);
	return status;
}
