/* SPDX-License-Identifier: GPL-3.0-only */
/* The Code Fragment Manager's API for classic 68k code (plan task C7-4b) on the real engine: hand-encoded 68k code, run from the entry point of
   an image of the classic image builder (a 68030), calls _CodeFragmentDispatch (0xAA5A) with the Pascal frame of classic_cfm.h and calls what it
   finds. The fragment is the byte-built one of tests/ppc-cfm/fixture_m68k.h, which GetMemFragment loads from the program's own memory.

   What is shown: a library is loaded and found by name again, a symbol of it is found and a descriptor over its vector runs its routine with the
   world it loaded; closing it takes its worlds away and its ID is gone; an application fragment's initialization routine runs when it is loaded
   and its termination routine when it is closed; a library of the table connects for 'm68k' and not for 'pwpc'; an initialization routine
   calls the API itself and is served; and a callback thread that enters the API while the engine thread is inside an initialization routine
   ends the run with a message and does not wait for the end of the routine, whose thread needs the engine lock the caller holds (GUESS C99;
   the thread's refusal exits the process, so that case runs in a child). */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <pthread.h>
#include <signal.h>
#include <sys/wait.h>

#include "classic_engine_test.h"
#include "classic_glue.h"
#include "classic_launch.h"
#include "classic_mm.h"
#include "classic_run.h"
#include "events_mock.h"
#include "fixture_m68k.h"
#include "cfm_fragments.h"

#define APP(s) (REGS(s) + 0x1000)
#define OUT(s) (REGS(s) + 0x800)
#define VARS(s) (REGS(s) + 0x900)
#define V(s, n) (VARS(s) + 4 * (n))
#define POOL(s) (REGS(s) + 0x3000)
#define CONT(s) (REGS(s) + 0x4000)
#define STR(s) (REGS(s) + 0x800 + 0x200)
#define M68K 0x6D36386Bu
#define PWPC 0x70777063u

struct sc {
	struct eng e;
	struct classic_launch l;
	struct classic_mem mem;
	struct classic_seg seg;
	int failed_before;
};

static int16_t c_mem_error(void *ctx) { (void)ctx; return 0; }
static void c_set_err(void *ctx, int16_t e) { (void)ctx; (void)e; }
static int16_t c_cur_res_file(void *ctx) { (void)ctx; return 0; }
static void c_use_res_file(void *ctx, int16_t r) { (void)ctx; (void)r; }
static int c_res_load(void *ctx) { (void)ctx; return 1; }
static void c_set_res_load(void *ctx, int l) { (void)ctx; (void)l; }

/* nothing here calls Carbon: the accessors the mirror binds answer for a program that has no resource file */
static const struct classic_carbon mock_carbon = {
	.mem_error = c_mem_error, .set_mem_error = c_set_err, .res_error = c_mem_error, .set_res_error = c_set_err,
	.cur_res_file = c_cur_res_file, .use_res_file = c_use_res_file, .res_load = c_res_load, .set_res_load = c_set_res_load,
};
static uint32_t pool_next;

void (*classic_glue_import(const char *name))(void)
{
	(void)name;
	return NULL;
}

static void *pool_new_ptr(void *ctx, int32_t size, int clear)
{
	uint32_t at = pool_next;

	(void)clear;
	pool_next += ((uint32_t)size + 3u) & ~3u;
	memset(eng_host(ctx, POOL((struct sc *)ctx) + at), 0, (size_t)size);
	return eng_host(ctx, POOL((struct sc *)ctx) + at);
}

static void teardown(struct sc *s)
{
	eng_release(s);
	memset(s, 0, sizeof *s);
}

static int setup(struct sc *s)
{
	static struct fx x;
	struct classic_host h = { .ctx = &s->e.host, .map = real_map, .warn = real_warn };
	struct classic_error err;

	memset(s, 0, sizeof *s);
	s->e.host.next = 0x00800000u;
	fx_init(&x);
	x.opt.model = CLASSIC_MODEL_68030;
	x.opt.stack_size = 64 * KB;
	if (classic_build_image(&h, &x.opt, &s->e.img, &err) != CLASSIC_OK || !real_map(&s->e.host, WORK_SIZE, &s->e.work, &s->e.w)) {
		printf("FAIL: build: %s\n", err.message);
		failures++;
		return 0;
	}
	s->seg = (struct classic_seg){ .id = 3, .loaded = 1, .address = APP(s) - 4, .length = 0x1000 };
	s->l.seg.segs = &s->seg;
	s->l.seg.nsegs = 1;
	s->l.model = CLASSIC_MODEL_68030;
	s->l.img = s->e.img;
	s->l.create_engine = eng_engine;
	s->l.env = (struct classic_glue_env){ .base = eng_base(&s->e), .lowmem = s->e.img.lowmem.address };
	s->l.seam = (struct classic_carbon){ .ctx = s, .new_ptr = pool_new_ptr };
	pool_next = 0;
	if (classic_lm_bind(&s->l.lm, s->e.img.lowmem.host, &err) != CLASSIC_OK)
		return 0;
	classic_mirror_init(&s->l.mirror, &mock_carbon, &s->l.lm, &s->mem);
	return 1;
}

static int run_at(struct sc *s, FILE *err)
{
	struct classic_host h = { .ctx = &s->e.host, .map = real_map, .warn = real_warn };

	s->l.img.pc = APP(s);
	return classic_run(&s->l, &h, "app", err);
}

/* ---- a little assembler for the calls ---- */

struct code { struct sc *s; uint32_t at; };

static void w16(struct code *c, uint32_t v)
{
	wr16(c->s, c->at, (uint16_t)v);
	c->at += 2;
}

static void w32(struct code *c, uint32_t v)
{
	w16(c, v >> 16);
	w16(c, v & 0xFFFFu);
}

/* the kinds of parameter of a Pascal call: a long, the address of a long, or the value of one */
enum { IMM, PTR, VAL };
struct arg { int kind; uint32_t v; };

/* the call _CodeFragmentDispatch(selector, args...) with the result slot, its OSErr stored as a long in the variable result_var */
static void cfm_call(struct code *c, unsigned selector, const struct arg *a, unsigned n, uint32_t result_var)
{
	unsigned i;

	w16(c, 0x4267);  /* CLR.W -(A7): the result slot */
	for (i = 0; i < n; i++) {
		w16(c, a[i].kind == IMM ? 0x2F3C : a[i].kind == PTR ? 0x4879 : 0x2F39);  /* MOVE.L #imm,-(A7); PEA abs; MOVE.L abs,-(A7) */
		w32(c, a[i].v);
	}
	w16(c, 0x3F3C);
	w16(c, selector);
	w16(c, 0xAA5A);
	w16(c, 0x4283);  /* CLR.L D3 */
	w16(c, 0x361F);  /* MOVE.W (A7)+,D3 */
	w16(c, 0x23C3);  /* MOVE.L D3,abs */
	w32(c, result_var);
}

static void copy_long(struct code *c, uint32_t from, uint32_t to)
{
	w16(c, 0x23F9);  /* MOVE.L abs,abs */
	w32(c, from);
	w32(c, to);
}

/* a pstring at where */
static void put_pstring(struct sc *s, uint32_t where, const char *text)
{
	unsigned i, n = (unsigned)strlen(text);

	at(s, where, 1)[0] = (uint8_t)n;
	for (i = 0; i < n; i++)
		at(s, where + 1 + i, 1)[0] = (uint8_t)text[i];
}

/* a RoutineDescriptor of one 68k record (MixedMode.yaml): the trap word, version 7, no flags, count 0, procInfo, ISA 0, flags 4, proc */
static void put_descriptor(struct sc *s, uint32_t where, uint32_t proc_info)
{
	const uint16_t words[] = { 0xAAFE, 0x0700, 0, 0, 0, 0, HI(proc_info), LO(proc_info), 0x0000, 0x0004, 0, 0, 0, 0, 0, 0 };
	unsigned i;

	for (i = 0; i < sizeof words / sizeof words[0]; i++)
		wr16(s, where + 2 * i, words[i]);
}
#define DESC_PROC 20u  /* the proc field of the descriptor's record */

/* C procInfo: result 4 bytes (bits 4-5) and the parameters 4 bytes each from bit 6 */
enum { C_NONE_TO_LONG = 0x31, C_3_LONGS_TO_LONG = 0xFF1 };

/* the connection ID of the variable n, a Str63 and the like */
#define CID 0
#define MAIN 1
#define SAVED 2
#define ADDR 3
#define CLS 4
#define RES 5
#define TID 6
#define AGAIN 16
#define R0 8   /* the OSErr of call k is variable R0 + k */
#define DESC(s) (REGS(s) + 0x1800)
#define DESC2(s) (REGS(s) + 0x1840)
#define NAME(s) STR(s)
#define SYM(s) (STR(s) + 0x40)
#define LIB(s) (STR(s) + 0x80)

static uint32_t rd_var(struct sc *s, unsigned n) { return rd32(s, V(s, n)); }

/* the call as a Pascal routine of three longs would be called: a JSR to the descriptor, the caller popping 12 bytes; D0 is stored in var */
static void call_descriptor(struct code *c, uint32_t desc, uint32_t a, uint32_t b, uint32_t cc, unsigned var_n)
{
	w16(c, 0x2F3C); w32(c, cc);
	w16(c, 0x2F3C); w32(c, b);
	w16(c, 0x2F3C); w32(c, a);
	w16(c, 0x4EB9); w32(c, desc);
	w16(c, 0x4FEF); w16(c, 12);  /* LEA 12(A7),A7 */
	w16(c, 0x23C0); w32(c, V(c->s, var_n));
}

static void finish(struct code *c)
{
	w16(c, 0x4E75);
}

/* ---- the library ---- */

static void check_library(void)
{
	static struct sc s;
	uint8_t file[FX68_MAX];
	size_t len = fx68_build(file, sizeof file, FX68_LIBRARY);
	struct code c;
	uint32_t data;
	FILE *err;
	char *msg = NULL;
	size_t msglen = 0;
	int rc;

	if (!setup(&s))
		return;
	memcpy(at(&s, CONT(&s), (uint32_t)len), file, len);
	put_pstring(&s, NAME(&s), "FixLib");
	put_pstring(&s, SYM(&s), "sub3");
	put_pstring(&s, SYM(&s) + 0x20, "geta5");
	put_pstring(&s, LIB(&s), "QuickTimeLib");
	put_pstring(&s, LIB(&s) + 0x20, "InterfaceLib");
	put_pstring(&s, LIB(&s) + 0x40, "NavigationLib");
	put_pstring(&s, SYM(&s) + 0x10, "nosuch");
	put_descriptor(&s, DESC(&s), C_3_LONGS_TO_LONG);
	put_descriptor(&s, DESC2(&s), C_NONE_TO_LONG);
	c = (struct code){ &s, APP(&s) };
	{
		const struct arg get[] = { { IMM, CONT(&s) }, { IMM, (uint32_t)len }, { IMM, NAME(&s) }, { IMM, CFM_LOAD_REFERENCE }, { PTR, V(&s, CID) },
			{ PTR, V(&s, MAIN) }, { IMM, 0 } };
		const struct arg again[] = { { IMM, NAME(&s) }, { IMM, M68K }, { IMM, CFM_LOAD_FIND }, { PTR, V(&s, AGAIN) }, { IMM, 0 }, { IMM, 0 } };
		const struct arg find[] = { { VAL, V(&s, CID) }, { IMM, SYM(&s) }, { PTR, V(&s, ADDR) }, { PTR, V(&s, CLS) } };
		const struct arg close_[] = { { PTR, V(&s, CID) } };
		const struct arg gone[] = { { VAL, V(&s, SAVED) }, { IMM, SYM(&s) }, { PTR, V(&s, ADDR) }, { PTR, V(&s, CLS) } };
		const struct arg table[] = { { IMM, LIB(&s) }, { IMM, M68K }, { IMM, CFM_LOAD_REFERENCE }, { PTR, V(&s, TID) }, { IMM, 0 }, { IMM, 0 } };
		const struct arg ppc[] = { { IMM, LIB(&s) }, { IMM, PWPC }, { IMM, CFM_LOAD_REFERENCE }, { PTR, V(&s, TID) }, { IMM, 0 }, { IMM, 0 } };
		const struct arg missing[] = { { VAL, V(&s, CID) }, { IMM, SYM(&s) + 0x10 }, { PTR, V(&s, ADDR) }, { PTR, V(&s, CLS) } };
		const struct arg iface[] = { { IMM, LIB(&s) + 0x20 }, { IMM, M68K }, { IMM, CFM_LOAD_REFERENCE }, { PTR, V(&s, 18) }, { IMM, 0 }, { IMM, 0 } };
		const struct arg iface_find[] = { { VAL, V(&s, 18) }, { IMM, SYM(&s) }, { PTR, V(&s, ADDR) }, { PTR, V(&s, CLS) } };
		const struct arg navlib[] = { { IMM, LIB(&s) + 0x40 }, { IMM, M68K }, { IMM, CFM_LOAD_REFERENCE }, { PTR, V(&s, 22) }, { IMM, 0 }, { IMM, 0 } };
		const struct arg nav_find[] = { { VAL, V(&s, 22) }, { IMM, SYM(&s) }, { PTR, V(&s, ADDR) }, { PTR, V(&s, CLS) } };
		const struct arg geta5[] = { { VAL, V(&s, CID) }, { IMM, SYM(&s) + 0x20 }, { PTR, V(&s, ADDR) }, { PTR, V(&s, CLS) } };

		cfm_call(&c, 3, get, 7, V(&s, R0));            /* GetMemFragment */
		cfm_call(&c, 1, again, 6, V(&s, R0 + 1));      /* GetSharedLibrary of the same name, kFindCFrag */
		cfm_call(&c, 5, find, 4, V(&s, R0 + 2));       /* FindSymbol sub3 */
		cfm_call(&c, 5, missing, 4, V(&s, 17));        /* FindSymbol of a name the library does not export */
		copy_long(&c, V(&s, ADDR), DESC(&s) + DESC_PROC);
		call_descriptor(&c, DESC(&s), 10, 4, 2, RES);
		cfm_call(&c, 5, geta5, 4, V(&s, R0 + 3));
		copy_long(&c, V(&s, ADDR), DESC2(&s) + DESC_PROC);
		w16(&c, 0x4EB9); w32(&c, DESC2(&s));
		w16(&c, 0x23C0); w32(&c, V(&s, 7));
		copy_long(&c, V(&s, CID), V(&s, SAVED));
		cfm_call(&c, 4, close_, 1, V(&s, R0 + 4));     /* CloseConnection */
		cfm_call(&c, 5, gone, 4, V(&s, R0 + 5));       /* FindSymbol of the closed ID */
		cfm_call(&c, 1, table, 6, V(&s, R0 + 6));      /* GetSharedLibrary of a library of the table */
		cfm_call(&c, 1, ppc, 6, V(&s, R0 + 7));        /* and for 'pwpc' */
		cfm_call(&c, 1, iface, 6, V(&s, 19));          /* GetSharedLibrary of a library with import-table names */
		cfm_call(&c, 5, iface_find, 4, V(&s, 20));     /* and FindSymbol of a name in it */
		cfm_call(&c, 1, navlib, 6, V(&s, 23));         /* GetSharedLibrary of NavigationLib, which serves imports since the first Navigation row (C94) */
		cfm_call(&c, 5, nav_find, 4, V(&s, 24));       /* and FindSymbol of a name in it */
		w16(&c, 0x23FC); w32(&c, 0x600D); w32(&c, V(&s, 21));   /* the program went on to its end */
		finish(&c);
	}
	err = open_memstream(&msg, &msglen);
	rc = run_at(&s, err);
	fclose(err);
	CHECK("the run ends with status 0 and says nothing", rc == 0 && msglen == 0);
	if (msglen != 0)
		printf("  the run said: %s\n", msg);
	free(msg);
	CHECK("GetMemFragment of the library gives an ID and no main, and CloseConnection zeroes the variable", rd_var(&s, R0) == 0
		&& rd_var(&s, SAVED) != 0 && rd_var(&s, MAIN) == 0 && rd_var(&s, CID) == 0);
	CHECK("GetSharedLibrary of its name with kFindCFrag finds the same connection", rd_var(&s, R0 + 1) == 0 && rd_var(&s, AGAIN) == rd_var(&s, SAVED));
	CHECK("sub3 is found", rd_var(&s, R0 + 2) == 0);
	CHECK("a descriptor over its vector runs it: (10 - 4) + (2 << 16)", rd_var(&s, RES) == 6u + (2u << 16));
	CHECK("FindSymbol, then the closed ID: fragConnectionIDNotFound", (uint16_t)rd_var(&s, R0 + 5) == (uint16_t)CFM_FRAG_CONNECTION);
	CHECK("CloseConnection of the library is noErr", rd_var(&s, R0 + 4) == 0);
	CHECK("FindSymbol of a name the library does not export is cfragNoSymbolErr", (uint16_t)rd_var(&s, 17) == (uint16_t)CFM_FRAG_NO_SYMBOL);
	CHECK("a library of the table that no stub could serve is fragLibNotFound, and the ID is not written (GUESS C94)",
		(uint16_t)rd_var(&s, R0 + 6) == (uint16_t)CFM_FRAG_NO_LIBRARY && rd_var(&s, TID) == 0);
	CHECK("a library with names in the import table connects, and FindSymbol of a name in it is cfragNoSymbolErr", rd_var(&s, 19) == 0
		&& rd_var(&s, 18) != 0 && (uint16_t)rd_var(&s, 20) == (uint16_t)CFM_FRAG_NO_SYMBOL);
	CHECK("NavigationLib has import stubs now: it connects, and FindSymbol of a name in it is cfragNoSymbolErr (GUESS C94)", rd_var(&s, 23) == 0
		&& rd_var(&s, 22) != 0 && (uint16_t)rd_var(&s, 24) == (uint16_t)CFM_FRAG_NO_SYMBOL);
	CHECK("the program went on past the failed calls", rd_var(&s, 21) == 0x600D);
	CHECK("and is not found for 'pwpc': fragLibNotFound", (uint16_t)rd_var(&s, R0 + 7) == (uint16_t)CFM_FRAG_NO_LIBRARY);
	data = rd_var(&s, ADDR) - FX68_V(FX68_GETA5);
	CHECK("and so does geta5, which returns the A5 its vector names (MOVE.L (A1),A5 with A1 the vector + 4)", rd_var(&s, R0 + 3) == 0
		&& rd_var(&s, 7) == data + FX68_A5_OFF);
	CHECK("the closed library's worlds are gone: its data section can be registered again", classic_mm_register_world(data, 8, 0) == 1);
	classic_mm_unregister_world(data);
	teardown(&s);
}

/* ---- GetDiskFragment ---- */

#define DISK_JUNK 0x40u
static struct { uint8_t data[FX68_MAX + DISK_JUNK]; uint32_t size; int calls, world_gone; uint8_t spec[70]; struct sc *sc; } disk_fork;

/* the engine's fork reader for this test: a fork in memory (junk, then a library image); the second call answers fnfErr, as a file that went away */
static int16_t fake_fork_read(const void *spec, uint32_t offset, uint32_t length, uint8_t **buf, uint32_t *got)
{
	const uint64_t end = length == 0 ? disk_fork.size : (uint64_t)offset + length;

	*buf = NULL;
	*got = 0;
	if (disk_fork.calls++ == 0)
		memcpy(disk_fork.spec, spec, 70);
	else {
		/* the connection was closed between the two calls, inside the run (the table is destroyed, and its worlds with it, when the run ends) */
		const uint32_t data = rd_var(disk_fork.sc, ADDR) - FX68_V(FX68_SUB3);

		disk_fork.world_gone = classic_mm_register_world(data, 8, 0);
		if (disk_fork.world_gone)
			classic_mm_unregister_world(data);
		return -43;
	}
	if (offset > disk_fork.size || end > disk_fork.size || (*buf = malloc((size_t)(end - offset))) == NULL)
		return -39;
	memcpy(*buf, disk_fork.data + offset, (size_t)(end - offset));
	*got = (uint32_t)(end - offset);
	return 0;
}

#define SPEC(s) (STR(s) + 0x100)

static void check_disk(void)
{
	static struct sc s;
	uint8_t file[FX68_MAX];
	size_t len = fx68_build(file, sizeof file, FX68_LIBRARY);
	struct code c;
	uint32_t data;
	unsigned i;
	FILE *err;
	char *msg = NULL;
	size_t msglen = 0;
	int rc;

	if (!setup(&s))
		return;
	memset(&disk_fork, 0, sizeof disk_fork);
	memset(disk_fork.data, 0xA5, DISK_JUNK);
	memcpy(disk_fork.data + DISK_JUNK, file, len);
	disk_fork.size = (uint32_t)(DISK_JUNK + len);
	s.l.fork_read = fake_fork_read;
	disk_fork.sc = &s;
	for (i = 0; i < 70; i++)
		at(&s, SPEC(&s) + i, 1)[0] = (uint8_t)(i + 1);
	put_pstring(&s, NAME(&s), "DiskLib");
	put_pstring(&s, SYM(&s), "sub3");
	put_descriptor(&s, DESC(&s), C_3_LONGS_TO_LONG);
	c = (struct code){ &s, APP(&s) };
	{
		const struct arg get[] = { { IMM, SPEC(&s) }, { IMM, DISK_JUNK }, { IMM, 0 }, { IMM, NAME(&s) }, { IMM, CFM_LOAD_REFERENCE }, { PTR, V(&s, CID) },
			{ PTR, V(&s, MAIN) }, { IMM, 0 } };
		const struct arg find[] = { { VAL, V(&s, CID) }, { IMM, SYM(&s) }, { PTR, V(&s, ADDR) }, { PTR, V(&s, CLS) } };
		const struct arg close_[] = { { PTR, V(&s, CID) } };
		const struct arg again[] = { { IMM, SPEC(&s) }, { IMM, DISK_JUNK }, { IMM, 0 }, { IMM, NAME(&s) }, { IMM, CFM_LOAD_REFERENCE }, { PTR, V(&s, AGAIN) },
			{ IMM, 0 }, { IMM, 0 } };

		cfm_call(&c, 2, get, 8, V(&s, R0));            /* GetDiskFragment */
		cfm_call(&c, 5, find, 4, V(&s, R0 + 1));       /* FindSymbol sub3 */
		copy_long(&c, V(&s, ADDR), DESC(&s) + DESC_PROC);
		call_descriptor(&c, DESC(&s), 10, 4, 2, RES);
		copy_long(&c, V(&s, CID), V(&s, SAVED));
		cfm_call(&c, 4, close_, 1, V(&s, R0 + 2));     /* CloseConnection */
		w16(&c, 0x23FC); w32(&c, 0xDEADBEEFu); w32(&c, V(&s, AGAIN));   /* a mark that the failed call must zero */
		cfm_call(&c, 2, again, 8, V(&s, R0 + 3));      /* GetDiskFragment again: the reader answers fnfErr */
		w16(&c, 0x23FC); w32(&c, 0x600D); w32(&c, V(&s, 21));   /* the program went on to its end */
		finish(&c);
	}
	err = open_memstream(&msg, &msglen);
	rc = run_at(&s, err);
	fclose(err);
	CHECK("the run ends with status 0 and says nothing", rc == 0 && msglen == 0);
	if (msglen != 0)
		printf("  the run said: %s\n", msg);
	free(msg);
	CHECK("GetDiskFragment gives an ID and no main, and the reader got the 70 bytes of the specification", rd_var(&s, R0) == 0 && rd_var(&s, SAVED) != 0
		&& rd_var(&s, MAIN) == 0 && !memcmp(disk_fork.spec, at(&s, SPEC(&s), 70), 70));
	CHECK("FindSymbol through the ID finds sub3 and a descriptor over it runs: (10 - 4) + (2 << 16)", rd_var(&s, R0 + 1) == 0 && rd_var(&s, RES) == 6u + (2u << 16));
	CHECK("CloseConnection is noErr and zeroes the variable", rd_var(&s, R0 + 2) == 0 && rd_var(&s, CID) == 0);
	CHECK("a read that fails is fnfErr in the result and the program goes on", (uint16_t)rd_var(&s, R0 + 3) == (uint16_t)-43 && rd_var(&s, AGAIN) == 0
		&& rd_var(&s, 21) == 0x600D);
	data = rd_var(&s, ADDR) - FX68_V(FX68_SUB3);
	CHECK("the closed library's worlds are gone by the next call, inside the run: its data section could be registered again", disk_fork.world_gone == 1);
	CHECK("and after the run", classic_mm_register_world(data, 8, 0) == 1);
	classic_mm_unregister_world(data);
	teardown(&s);
}

/* ---- the initialization and termination routines ---- */

/* An application fragment with a term routine: init stores its argument (the init block, not 0) at A5 + 8 and term, which takes none, stores
   FX68_TERM_MARK there, in the fragment's data section, 8 bytes below its main vector. The program reads that long after GetMemFragment and after CloseConnection. */
static void check_init_term(void)
{
	static struct sc s;
	uint8_t file[FX68_MAX];
	size_t len = fx68_build(file, sizeof file, FX68_APP | FX68_TERM);
	struct code c;
	FILE *err;
	char *msg = NULL;
	size_t msglen = 0;
	int rc;

	if (!setup(&s))
		return;
	memcpy(at(&s, CONT(&s), (uint32_t)len), file, len);
	put_pstring(&s, NAME(&s), "AppFrag");
	c = (struct code){ &s, APP(&s) };
	{
		const struct arg get[] = { { IMM, CONT(&s) }, { IMM, (uint32_t)len }, { IMM, NAME(&s) }, { IMM, CFM_LOAD_REFERENCE }, { PTR, V(&s, CID) },
			{ PTR, V(&s, MAIN) }, { IMM, 0 } };
		const struct arg close_[] = { { PTR, V(&s, CID) } };

		cfm_call(&c, 3, get, 7, V(&s, R0));
		w16(&c, 0x2079); w32(&c, V(&s, MAIN));          /* MOVEA.L MAIN,A0 */
		w16(&c, 0x2828); w16(&c, 0xFFF8);               /* MOVE.L -8(A0),D4: the long init stores */
		w16(&c, 0x23C4); w32(&c, V(&s, 10));
		cfm_call(&c, 4, close_, 1, V(&s, R0 + 1));
		w16(&c, 0x2079); w32(&c, V(&s, MAIN));
		w16(&c, 0x2828); w16(&c, 0xFFF8);
		w16(&c, 0x23C4); w32(&c, V(&s, 11));
		finish(&c);
	}
	err = open_memstream(&msg, &msglen);
	rc = run_at(&s, err);
	fclose(err);
	CHECK("the run ends with status 0 and says nothing", rc == 0 && msglen == 0);
	if (msglen != 0)
		printf("  the run said: %s\n", msg);
	free(msg);
	CHECK("GetMemFragment of an application fragment gives its main vector", rd_var(&s, R0) == 0 && rd_var(&s, MAIN) != 0);
	CHECK("its initialization routine ran at the load, with the init block", rd_var(&s, 10) != 0);
	CHECK("CloseConnection ran its termination routine, which stored its marker", rd_var(&s, R0 + 1) == 0 && rd_var(&s, 11) == FX68_TERM_MARK);
	teardown(&s);
}

/* ---- an initialization routine that calls the API ---- */

#define FOREIGN(s) (REGS(s) + 0x2000)  /* 68k code that is not the program's entry point: a routine of a thread, the body of an init routine */
#define CONT2(s) (CONT(s) + FX68_MAX)
#define NOP 0x4E71

/* The fixture's init routine becomes the glue and a jump to code in the program's memory, which returns for it. Zero if the routine is not found. */
static int init_jumps_to(uint8_t *file, size_t len, uint32_t to)
{
	const uint16_t init_new[6] = { FX68_GLUE, 0x4EF9, HI(to), LO(to), NOP, NOP };
	size_t i, k;

	for (i = 0; i + 12 <= len; i++) {
		for (k = 0; k < 6 && file[i + 2 * k] == (fx68_init[k] >> 8) && file[i + 2 * k + 1] == (fx68_init[k] & 0xFF); k++)
			;
		if (k < 6)
			continue;
		for (k = 0; k < 6; k++) {
			file[i + 2 * k] = (uint8_t)(init_new[k] >> 8);
			file[i + 2 * k + 1] = (uint8_t)init_new[k];
		}
		return 1;
	}
	return 0;
}

enum { SELF = 30, IADDR, ICLS, ICOUNT, INNER, INNER_SAVED, IADDR2, SELF_COPY, IR0 };  /* variables of the init routine; its OSErrs from IR0 */
#define IND_NAME(s) (STR(s) + 0x100)

/* On a Mac an initialization routine calls the Code Fragment Manager like any other code (RT 1-35: the fragment's imports are resolved when it
   runs). Here the init routine of a fragment that GetMemFragment loads finds its own connection, a symbol of it, the count and the first
   symbol, loads a library, finds a symbol of that and closes it, and cannot close the load's own use; all on the engine's thread, nested in
   the trap that loads it. The program then calls the routine whose vector its init found. Before, the first of these calls ended the run. */
static void check_init_reentry(void)
{
	static struct sc s;
	uint8_t file[FX68_MAX], lib[FX68_MAX];
	size_t len = fx68_build(file, sizeof file, FX68_APP), lib_len = fx68_build(lib, sizeof lib, FX68_LIBRARY);
	struct code c;
	FILE *err;
	char *msg = NULL;
	size_t msglen = 0;
	int rc;

	if (!setup(&s))
		return;
	CHECK("the fixture's init routine is found and replaced", init_jumps_to(file, len, FOREIGN(&s)));
	memcpy(at(&s, CONT(&s), (uint32_t)len), file, len);
	memcpy(at(&s, CONT2(&s), (uint32_t)lib_len), lib, lib_len);
	put_pstring(&s, NAME(&s), "InitFrag");
	put_pstring(&s, NAME(&s) + 0x20, "FixLib");
	put_pstring(&s, SYM(&s), "sub3");
	put_descriptor(&s, DESC(&s), C_3_LONGS_TO_LONG);
	c = (struct code){ &s, FOREIGN(&s) };
	{
		const struct arg self[] = { { IMM, NAME(&s) }, { IMM, M68K }, { IMM, CFM_LOAD_FIND }, { PTR, V(&s, SELF) }, { IMM, 0 }, { IMM, 0 } };
		const struct arg find[] = { { VAL, V(&s, SELF) }, { IMM, SYM(&s) }, { PTR, V(&s, IADDR) }, { PTR, V(&s, ICLS) } };
		const struct arg count[] = { { VAL, V(&s, SELF) }, { PTR, V(&s, ICOUNT) } };
		const struct arg ind[] = { { VAL, V(&s, SELF) }, { IMM, 0 }, { IMM, IND_NAME(&s) }, { IMM, 0 }, { IMM, 0 } };
		const struct arg load[] = { { IMM, CONT2(&s) }, { IMM, (uint32_t)lib_len }, { IMM, NAME(&s) + 0x20 }, { IMM, CFM_LOAD_REFERENCE },
			{ PTR, V(&s, INNER) }, { IMM, 0 }, { IMM, 0 } };
		const struct arg find2[] = { { VAL, V(&s, INNER) }, { IMM, SYM(&s) }, { PTR, V(&s, IADDR2) }, { PTR, V(&s, ICLS) } };
		const struct arg close2[] = { { PTR, V(&s, INNER) } };
		const struct arg close_self[] = { { PTR, V(&s, SELF_COPY) } };

		cfm_call(&c, 1, self, 6, V(&s, IR0));            /* GetSharedLibrary of its own name, kFindCFrag */
		cfm_call(&c, 5, find, 4, V(&s, IR0 + 1));        /* FindSymbol sub3 of itself */
		cfm_call(&c, 6, count, 2, V(&s, IR0 + 2));       /* CountSymbols */
		cfm_call(&c, 7, ind, 5, V(&s, IR0 + 3));         /* GetIndSymbol 0 */
		cfm_call(&c, 3, load, 7, V(&s, IR0 + 4));        /* GetMemFragment of a library */
		cfm_call(&c, 5, find2, 4, V(&s, IR0 + 5));       /* FindSymbol sub3 of the library */
		copy_long(&c, V(&s, INNER), V(&s, INNER_SAVED));
		cfm_call(&c, 4, close2, 1, V(&s, IR0 + 6));      /* CloseConnection of the library */
		copy_long(&c, V(&s, SELF), V(&s, SELF_COPY));
		cfm_call(&c, 4, close_self, 1, V(&s, IR0 + 7));  /* CloseConnection of itself: the load's own use */
		w16(&c, 0x7000);                                 /* MOVEQ #0,D0: noErr */
		finish(&c);
	}
	c = (struct code){ &s, APP(&s) };
	{
		const struct arg get[] = { { IMM, CONT(&s) }, { IMM, (uint32_t)len }, { IMM, NAME(&s) }, { IMM, CFM_LOAD_REFERENCE }, { PTR, V(&s, CID) },
			{ PTR, V(&s, MAIN) }, { IMM, 0 } };

		cfm_call(&c, 3, get, 7, V(&s, R0));
		copy_long(&c, V(&s, IADDR), DESC(&s) + DESC_PROC);
		call_descriptor(&c, DESC(&s), 10, 4, 2, RES);
		finish(&c);
	}
	err = open_memstream(&msg, &msglen);
	rc = run_at(&s, err);
	fclose(err);
	CHECK("a program whose fragment's init calls the API ends with status 0 and says nothing", rc == 0 && msglen == 0);
	if (msglen != 0)
		printf("  the run said: %s\n", msg);
	free(msg);
	CHECK("the load succeeds", rd_var(&s, R0) == 0 && rd_var(&s, CID) != 0);
	CHECK("its init found its own connection by name: the ID the load then gives", rd_var(&s, IR0) == 0 && rd_var(&s, SELF) != 0
		&& rd_var(&s, SELF) == rd_var(&s, CID));
	CHECK("and a symbol of its own, which the program then calls: (10 - 4) + (2 << 16)", rd_var(&s, IR0 + 1) == 0 && rd_var(&s, IADDR) != 0
		&& rd_var(&s, RES) == 6u + (2u << 16));
	CHECK("CountSymbols and GetIndSymbol of itself are served", rd_var(&s, IR0 + 2) == 0 && rd_var(&s, ICOUNT) == FX68_COUNT + 1
		&& rd_var(&s, IR0 + 3) == 0 && at(&s, IND_NAME(&s), 1)[0] != 0);
	CHECK("it loaded a library, found a symbol of it and closed it", rd_var(&s, IR0 + 4) == 0 && rd_var(&s, INNER_SAVED) != 0
		&& rd_var(&s, INNER_SAVED) != rd_var(&s, SELF) && rd_var(&s, IR0 + 5) == 0 && rd_var(&s, IADDR2) != 0 && rd_var(&s, IR0 + 6) == 0
		&& rd_var(&s, INNER) == 0);
	CHECK("it could not end the load's own use: fragConnectionIDNotFound, the ID not zeroed", (uint16_t)rd_var(&s, IR0 + 7)
		== (uint16_t)CFM_FRAG_CONNECTION && rd_var(&s, SELF_COPY) == rd_var(&s, CID));
	teardown(&s);
}

/* ---- a callback thread inside an initialization routine ---- */

#define STARTED 20  /* variables: init sets the first, the thread the second */
#define STOP 21

static void *foreign_thread(void *arg)
{
	struct sc *s = arg;
	volatile uint32_t *started = (volatile uint32_t *)at(s, V(s, STARTED), 4);
	uint32_t result = 0;

	while (!*started || s->l.env.call68k == NULL)
		usleep(1000);
	s->l.env.call68k(s->l.env.call_ctx, FOREIGN(s), 0x01, NULL, NULL, 0, &result);
	wr32(s, V(s, STOP), 1);  /* only reached when the call was served: the init routine can end */
	return NULL;
}

/* In a child: the fragment's init routine (patched into a spin) is entered by GetMemFragment; a thread then runs a 68k routine that calls
   GetSharedLibrary. The call must be refused with the message and end the process; it must not wait in the core for the end of the routine,
   with the engine lock that the routine's thread needs. The child dies of an alarm if it does wait, and so does the test then. */
static void foreign_child(int fd)
{
	static struct sc s;
	uint8_t file[FX68_MAX];
	size_t len = fx68_build(file, sizeof file, FX68_APP), i;
	const uint16_t init_words[] = { 0x2A51, 0x2B6F, 0x0004, 0x0008, 0x7000, 0x4E75 };
	uint8_t pattern[12], *init_at = NULL;
	struct code c;
	pthread_t thread;
	FILE *err = fdopen(fd, "w");

	alarm(20);
	for (i = 0; i < 6; i++) {
		pattern[2 * i] = (uint8_t)(init_words[i] >> 8);
		pattern[2 * i + 1] = (uint8_t)init_words[i];
	}
	for (i = 0; i + sizeof pattern <= len && init_at == NULL; i++)
		if (memcmp(file + i, pattern, sizeof pattern) == 0)
			init_at = file + i;
	if (init_at == NULL || !setup(&s))
		_exit(99);
	/* the init routine: glue; STARTED = 1; spin until STOP is set; D0 = 0; RTS (22 bytes, over init and the start of the routine after it) */
	{
		uint32_t at_v = V(&s, STARTED), stop = V(&s, STOP);
		const uint16_t code[] = { 0x2A51, 0x23FC, 0, 1, HI(at_v), LO(at_v), 0x4AB9, HI(stop), LO(stop), 0x67F8, 0x7000, 0x4E75 };

		for (i = 0; i < sizeof code / sizeof code[0]; i++) {
			init_at[2 * i] = (uint8_t)(code[i] >> 8);
			init_at[2 * i + 1] = (uint8_t)code[i];
		}
	}
	memcpy(at(&s, CONT(&s), (uint32_t)len), file, len);
	put_pstring(&s, NAME(&s), "AppFrag");
	put_pstring(&s, LIB(&s), "QuickTimeLib");
	c = (struct code){ &s, FOREIGN(&s) };
	{
		const struct arg table[] = { { IMM, LIB(&s) }, { IMM, M68K }, { IMM, CFM_LOAD_REFERENCE }, { PTR, V(&s, TID) }, { IMM, 0 }, { IMM, 0 } };

		cfm_call(&c, 1, table, 6, V(&s, R0 + 4));
		finish(&c);
	}
	c = (struct code){ &s, APP(&s) };
	{
		const struct arg get[] = { { IMM, CONT(&s) }, { IMM, (uint32_t)len }, { IMM, NAME(&s) }, { IMM, CFM_LOAD_REFERENCE }, { PTR, V(&s, CID) },
			{ PTR, V(&s, MAIN) }, { IMM, 0 } };

		cfm_call(&c, 3, get, 7, V(&s, R0));
		finish(&c);
	}
	if (pthread_create(&thread, NULL, foreign_thread, &s) != 0)
		_exit(98);
	run_at(&s, err);
	/* the run ended without the thread's call being refused */
	fflush(err);
	_exit(0);
}

static void check_foreign_thread(void)
{
	int fds[2], status = 0;
	char text[512] = "";
	ssize_t n, got = 0;
	pid_t pid;

	if (pipe(fds) != 0) {
		CHECK("the pipe for the child's message is made", 0);
		return;
	}
	fflush(stdout);
	if ((pid = fork()) < 0) {
		CHECK("the child is forked", 0);
		return;
	}
	if (pid == 0) {
		close(fds[0]);
		foreign_child(fds[1]);
	}
	close(fds[1]);
	while ((n = read(fds[0], text + got, sizeof text - 1 - (size_t)got)) > 0)
		got += n;
	close(fds[0]);
	waitpid(pid, &status, 0);
	CHECK("a callback thread's call of the API during an init routine ends the run with a message, and does not wait for the routine's end",
		WIFEXITED(status) && WEXITSTATUS(status) == CLASSIC_EXIT_FAILURE && strstr(text, "not reentrant") != NULL);
	if (!WIFEXITED(status) || WEXITSTATUS(status) != CLASSIC_EXIT_FAILURE)
		printf("  the child's status 0x%x, it said: %s\n", (unsigned)status, text);
}

/* ---- the quit of a CODE application ---- */

#define EXIT_TO_SHELL 0xA9F4
#define QUIT_TERMS 12  /* variable: what the library's patched term routine counts */
static struct sc quit_sc;
static int quit_fd;

static void quit_report(void)
{
	char line[32];
	int n = snprintf(line, sizeof line, "T=%u\n", rd_var(&quit_sc, QUIT_TERMS));

	if (write(quit_fd, line, (size_t)n) < 0)
		_exit(99);
}

/* In a child: a CODE application opens a library with GetMemFragment (its term routine replaced by one that adds 1 to a variable) and quits by
   ending: 0 its entry point returns, 1 ExitToShell, 2 a jump to 0 (a crash), 3 a second fragment with the same term routine is loaded and its
   init routine calls ExitToShell. The child reports the count when the process ends, however it ends. */
static void quit_child(int fd, unsigned ending)
{
	uint8_t file[FX68_MAX];
	size_t len = fx68_build(file, sizeof file, FX68_APP | FX68_TERM), i;
	const uint16_t term_old[6] = { 0x2A51, 0x2B7C, 0x7E57, 0xC0DE, 0x0008, 0x2B4F };  /* its first six words: the replacement ends in RTS */
	uint16_t term_new[6] = { 0x52B9, 0, 0, 0x4E75, NOP, NOP };
	uint8_t *term_at = NULL;
	struct code c;
	FILE *err = fdopen(fd, "w");

	alarm(20);
	if (!setup(&quit_sc))
		_exit(98);
	term_new[1] = HI(V(&quit_sc, QUIT_TERMS));  /* the address is known only now */
	term_new[2] = LO(V(&quit_sc, QUIT_TERMS));
	for (i = 0; i + 12 <= len && term_at == NULL; i++) {
		unsigned k;

		for (k = 0; k < 6 && file[i + 2 * k] == (term_old[k] >> 8) && file[i + 2 * k + 1] == (term_old[k] & 0xFF); k++)
			;
		if (k == 6)
			term_at = file + i;
	}
	if (term_at == NULL)
		_exit(97);
	for (i = 0; i < 6; i++) {
		term_at[2 * i] = (uint8_t)(term_new[i] >> 8);
		term_at[2 * i + 1] = (uint8_t)term_new[i];
	}
	memcpy(at(&quit_sc, CONT(&quit_sc), (uint32_t)len), file, len);
	put_pstring(&quit_sc, NAME(&quit_sc), "AppFrag");
	c = (struct code){ &quit_sc, APP(&quit_sc) };
	{
		const struct arg get[] = { { IMM, CONT(&quit_sc) }, { IMM, (uint32_t)len }, { IMM, NAME(&quit_sc) }, { IMM, CFM_LOAD_REFERENCE },
			{ PTR, V(&quit_sc, CID) }, { PTR, V(&quit_sc, MAIN) }, { IMM, 0 } };

		cfm_call(&c, 3, get, 7, V(&quit_sc, R0));
	}
	if (ending == 3) {
		const struct arg second[] = { { IMM, CONT2(&quit_sc) }, { IMM, (uint32_t)len }, { IMM, NAME(&quit_sc) + 0x20 }, { IMM, CFM_LOAD_REFERENCE },
			{ PTR, V(&quit_sc, CID + 1) }, { IMM, 0 }, { IMM, 0 } };

		if (!init_jumps_to(file, len, FOREIGN(&quit_sc)))
			_exit(96);
		memcpy(at(&quit_sc, CONT2(&quit_sc), (uint32_t)len), file, len);
		put_pstring(&quit_sc, NAME(&quit_sc) + 0x20, "InitQuit");
		wr16(&quit_sc, FOREIGN(&quit_sc), EXIT_TO_SHELL);
		cfm_call(&c, 3, second, 7, V(&quit_sc, R0 + 1));
		finish(&c);
	} else if (ending == 1) {
		w16(&c, EXIT_TO_SHELL);
	} else if (ending == 2) {
		w16(&c, 0x4EF9);  /* JMP 0 */
		w32(&c, 0);
	} else {
		finish(&c);
	}
	quit_fd = fd;
	setvbuf(err, NULL, _IONBF, 0);
	atexit(quit_report);
	exit(run_at(&quit_sc, err));
}

/* the child's exit status, or -1; *terms is the library's term count it reported, 99 if it reported none */
static int quit_by(unsigned ending, unsigned *terms)
{
	int fds[2], status = 0;
	char text[8192] = "";  /* the whole report of a crash, then the term count */
	ssize_t n, got = 0;
	pid_t pid;

	*terms = 99;
	if (pipe(fds) != 0)
		return -1;
	fflush(stdout);
	if ((pid = fork()) < 0)
		return -1;
	if (pid == 0) {
		close(fds[0]);
		quit_child(fds[1], ending);
	}
	close(fds[1]);
	while ((n = read(fds[0], text + got, sizeof text - 1 - (size_t)got)) > 0)
		got += n;
	close(fds[0]);
	waitpid(pid, &status, 0);
	if (strstr(text, "T=") != NULL)
		sscanf(strstr(text, "T="), "T=%u", terms);
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* Every quit of a process releases its connections, each with its term (RT 1-36), CODE applications included; a crash releases nothing. Once each:
   classic_cfm_destroy, which runs at the end of classic_run, runs no term, so a count of 1 also shows that nothing is released twice. */
static void check_quit(void)
{
	unsigned terms;

	CHECK("the entry point returns with a library open: its term ran once", quit_by(0, &terms) == 0 && terms == 1);
	CHECK("ExitToShell from the entry point with a library open: its term ran once", quit_by(1, &terms) == 0 && terms == 1);
	CHECK("a crash with a library open: no term ran", quit_by(2, &terms) == CLASSIC_EXIT_FAILURE && terms == 0);
	CHECK("ExitToShell from a second fragment's init: the library's term ran once, and not the term of the fragment whose init is running "
		"(GUESS C107)", quit_by(3, &terms) == 0 && terms == 1);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(50);   /* a call that waits where it should be served or refused ends the test, it does not hang it */
	check_library();
	check_disk();
	check_init_term();
	check_init_reentry();
	check_foreign_thread();
	check_quit();
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
