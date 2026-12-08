/* SPDX-License-Identifier: GPL-3.0-only */
/* The Segment Loader (classic_segload.c) on the real engine, through the trap dispatcher: a fixture application of CODE
   segments in hand-encoded 68k code, called through its jump table the way an application's own code calls it. The routines
   are served from here the way Launch68kApp's run loop will serve them. Run for a 68000 (6-byte exception frame) and a 68030
   (8-byte frames).

   Mac OS Runtime Architectures chapter 10 (Figure 10-5) and Inside Macintosh: Processes, Segment Manager (chapter 7) are the
   specification: the jump table entry forms, the segment header, _LoadSeg's stack, UnloadSeg; Inside Macintosh: Files
   (GetAppParms) and Memory (_HWPriv) for the rest. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stddef.h>

#include "classic_engine_test.h"
#include "classic_internal.h"
#include "classic_segload.h"

_Static_assert(CLASSIC_REG_D0 == offsetof(struct m68k_regs, d) && CLASSIC_REG_A7 == offsetof(struct m68k_regs, a) + 28
	&& CLASSIC_REG_PC == offsetof(struct m68k_regs, pc), "the loader's register offsets are the engine's");

/* ---- the fixture application: CODE 0 with eleven jump table entries, and the segments they lead to ---- */

#define NENTRIES 11
#define FIXTURE_JT_OFFSET 32u
static const struct { int16_t seg; uint16_t offset; } entries[NENTRIES] = {
	{ 1, 0 }, { 2, 0 }, { 3, 0 }, { 3, 4 },  /* segment 3 owns two entries: one at offset 0, one at offset 4 */
	{ 4, 0 }, { 5, 0 }, { 9, 0 }, { 6, 0x100 },  /* CFM-68K header, far header, no such resource, an offset past the end */
	{ 7, 0 }, { 7, 0x100 },  /* a segment of two entries, the second with an offset past the end */
	{ 8, 0 },  /* a routine that calls UnloadSeg on its own segment */
};
enum { E_SEG1, E_SEG2, E_SEG3A, E_SEG3B, E_CFM68K, E_FAR, E_MISSING, E_BADOFF, E_TWO_A, E_TWO_B, E_SELF };

#define MOVEQ(n, d) (0x7000 | ((d) << 9) | (n))
#define RTS 0x4E75
#define UNLOADSEG 0xA9F1
/* a segment: the 4-byte header (first entry's offset in the table, number of entries), then code of 16-bit words */
#define SEG(first, count, ...) { first, count, __VA_ARGS__ }
static const uint16_t code1[] = SEG(0, 1, MOVEQ(1, 0), RTS);
static const uint16_t code2[] = SEG(8, 1, MOVEQ(2, 0), RTS);
static const uint16_t code3[] = SEG(16, 2, MOVEQ(3, 0), RTS, MOVEQ(4, 0), RTS);
static const uint16_t code4[] = SEG(0xFFFD, 0, 0, 0);
static const uint16_t code5[] = SEG(0xFFFF, 0, 0, 0);
static const uint16_t code6[] = SEG(56, 1, RTS);
static const uint16_t code7[] = SEG(64, 2, RTS, RTS);
static const uint16_t code8[] = SEG(80, 1, 0x2F3C, 0, 0, UNLOADSEG, RTS);  /* move.l #entry,-(sp) (patched); UnloadSeg; rts */
#define CODE8_ENTRY_AT 6u  /* byte offset of the patched long in CODE 8 */

static const struct { int16_t id; const uint16_t *words; unsigned n; } codes[] = {
	{ 1, code1, sizeof code1 / 2 }, { 2, code2, sizeof code2 / 2 }, { 3, code3, sizeof code3 / 2 },
	{ 4, code4, sizeof code4 / 2 }, { 5, code5, sizeof code5 / 2 }, { 6, code6, sizeof code6 / 2 },
	{ 7, code7, sizeof code7 / 2 }, { 8, code8, sizeof code8 / 2 },
};
#define NCODES (sizeof codes / sizeof codes[0])

struct fixture {
	struct fx x;
	uint8_t code0[16 + 8 * NENTRIES];
	uint8_t seg[NCODES][32];
};

static void fixture_init(struct fixture *f)
{
	unsigned i, j;

	fx_init(&f->x);
	memset(f->code0, 0, sizeof f->code0);
	classic_put32(f->code0, FIXTURE_JT_OFFSET + 8 * NENTRIES);
	classic_put32(f->code0 + 4, FBELOW);
	classic_put32(f->code0 + 8, 8 * NENTRIES);
	classic_put32(f->code0 + 12, FIXTURE_JT_OFFSET);
	for (i = 0; i < NENTRIES; i++) {  /* the unloaded form, IM Figure 7-3 */
		classic_put16(f->code0 + 16 + 8 * i, entries[i].offset);
		classic_put16(f->code0 + 18 + 8 * i, 0x3F3C);
		classic_put16(f->code0 + 20 + 8 * i, (uint16_t)entries[i].seg);
		classic_put16(f->code0 + 22 + 8 * i, 0xA9F0);
	}
	res_set(&f->x.res, CLASSIC_RES_CODE, 0, f->code0, sizeof f->code0);
	for (i = 0; i < NCODES; i++) {
		memset(f->seg[i], 0, sizeof f->seg[i]);
		for (j = 0; j < codes[i].n; j++)
			classic_put16(f->seg[i] + 2 * j, codes[i].words[j]);
		res_add(&f->x.res, CLASSIC_RES_CODE, codes[i].id, f->seg[i], 2 * codes[i].n);
	}
}

/* ---- one scenario: a fresh image, loader, engine and work region ---- */

struct sc {
	struct eng e;
	struct fixture f;
	struct classic_segloader sl;
	unsigned loads, releases, seg_loads[16];  /* io.load and io.release calls, and the _LoadSeg traps served per segment */
	uint32_t seg_at[16];                      /* where io.load last put each CODE */
	struct classic_error err;
	enum classic_native last;
};

#define APP(s) (REGS(s) + 0x1000)

static uint8_t *io_at(void *ctx, uint32_t address, uint32_t length) { return eng_at(ctx, address, length); }

static int io_load(void *ctx, int16_t id, uint8_t **host, uint32_t *address, uint32_t *length)
{
	struct sc *s = ctx;
	struct classic_res seam = fake_res_seam(&s->f.x.res);
	const uint8_t *bytes;

	if (!seam.get(seam.ctx, CLASSIC_RES_CODE, id, &bytes, length))
		return 0;
	if (!real_map(&s->e.host, *length, host, address))
		return 0;
	memcpy(*host, bytes, *length);
	s->loads++;
	s->seg_at[id & 15] = *address;
	return 1;
}

static void io_release(void *ctx, int16_t id)
{
	struct sc *s = ctx;

	(void)id;
	s->releases++;
}

static void teardown(struct sc *s)
{
	classic_segload_free(&s->sl);
	eng_release(s);
	memset(s, 0, sizeof *s);
}

static int setup(struct sc *s, enum classic_model model)
{
	struct classic_host h = { &s->e.host, real_map, real_warn };
	struct classic_segio io = { s, io_at, io_load, io_release };

	memset(s, 0, sizeof *s);
	s->e.host.next = 0x00800000u;
	fixture_init(&s->f);
	s->f.x.opt.model = model;
	s->f.x.opt.stack_size = 64 * KB;
	if (classic_build_image(&h, &s->f.x.opt, &s->e.img, &s->err) != CLASSIC_OK
		|| classic_segload_init(&s->sl, &h, &s->e.img, &io, &s->err) != CLASSIC_OK) {
		printf("FAIL: build for %d: %s\n", (int)model, s->err.message);
		failures++;
		return 0;
	}
	return eng_create(s, model);
}

/* Runs until the application returns to stub 0, a native routine ends the run, or a stub is not the loader's. */
static void run(struct sc *s)
{
	for (;;) {
		s->e.event = m68k_run(s->e.ctx, REGS(s), 100000);
		s->e.stopped = 0;
		if (M68K_EVENT_KIND(s->e.event) == M68K_EVENT_NATIVE) {
			const struct classic_stub *st = &s->e.img.stubs[M68K_EVENT_ARG(s->e.event)];

			s->e.stopped = M68K_EVENT_ARG(s->e.event);
			if (st->kind == CLASSIC_STUB_TOOLBOX && !strcmp(st->name, "LoadSeg")) {
				uint32_t ret = rd32(s, reg32(s, R_A(7)));
				uint32_t jt_base = s->e.img.a5 + s->e.img.jt_offset;
				uint32_t id = (ret >= jt_base + 4 && ret < jt_base + s->e.img.jt_length && (ret - jt_base) % 8 == 4)
					? rd16(s, ret - 4) : rd16(s, reg32(s, R_A(7)) + 4);

				if (id < 16)
					s->seg_loads[id]++;
			}
			s->last = classic_segload_serve(&s->sl, st, at(s, REGS(s), sizeof(struct m68k_regs)), &s->err);
			if (s->last == CLASSIC_NATIVE_DONE)
				continue;
		}
		return;
	}
}

static uint32_t jt(struct sc *s) { return s->e.img.a5 + s->e.img.jt_offset; }
static uint32_t entry(struct sc *s, unsigned i) { return jt(s) + 8 * i; }

/* the A7 and every register but D0 as start() set them */
static int regs_kept(struct sc *s)
{
	unsigned i;

	for (i = 0; i < 8; i++)
		if ((i && reg32(s, R_D(i)) != s->e.init_d[i]) || reg32(s, R_A(i)) != (i == 7 ? s->e.img.a7 : s->e.init_a[i]))
			return 0;
	return 1;
}

/* A program: JSR to each entry (2 bytes in, where a call enters), each followed by a store of D0 in the next cell. */
static void app_calls(struct sc *s, const unsigned *which, unsigned n)
{
	uint32_t pc = APP(s);
	unsigned i;

	eng_start(s, APP(s), 0);
	for (i = 0; i < n; i++, pc += 12)
		PUT(s, pc, 0x4EB9, HI(entry(s, which[i]) + 2), LO(entry(s, which[i]) + 2), 0x23C0, HI(CELL(s, i)), LO(CELL(s, i)));
	PUT(s, pc, RTS);
}

static void call_entry(struct sc *s, unsigned e)
{
	app_calls(s, &e, 1);
	run(s);
}

/* UnloadSeg(routine) from the application's own code */
static void unload_from_app(struct sc *s, uint32_t routine)
{
	eng_start(s, APP(s), 0);
	PUT(s, APP(s), 0x2F3C, HI(routine), LO(routine), UNLOADSEG, RTS);
	run(s);
}

static int entry_is_unloaded(struct sc *s, unsigned i)
{
	return rd16(s, entry(s, i)) == entries[i].offset && rd16(s, entry(s, i) + 2) == 0x3F3C
		&& rd16(s, entry(s, i) + 4) == (uint16_t)entries[i].seg && rd16(s, entry(s, i) + 6) == 0xA9F0;
}

/* loaded: the segment number, JMP abs.L, and the routine's address */
static int entry_jumps_to(struct sc *s, unsigned i, uint32_t address)
{
	return rd16(s, entry(s, i)) == (uint16_t)entries[i].seg && rd16(s, entry(s, i) + 2) == 0x4EF9 && rd32(s, entry(s, i) + 4) == address;
}

static int table_is(struct sc *s, const uint8_t *bytes) { return !memcmp(at(s, jt(s), 8 * NENTRIES), bytes, 8 * NENTRIES); }

/* ---- _LoadSeg ---- */

/* An application calls into segment 3 through its jump table: the segment loads once, both of its entries turn into jumps
   to the routines (4 + the entry's offset into the segment), the other segments' entries stay, and the second call goes
   straight to the code. */
static void loadseg_through_jump_table(struct sc *s)
{
	static const unsigned calls[] = { E_SEG3A, E_SEG3A, E_SEG3B };
	uint32_t base;

	app_calls(s, calls, 3);
	run(s);
	base = s->seg_at[3];
	CHECK("a call through a jump table entry loads the segment and runs the routine", returned(s) && rd32(s, CELL(s, 0)) == 3);
	CHECK("the second call runs the same routine and the other entry of the segment runs its own", rd32(s, CELL(s, 1)) == 3 && rd32(s, CELL(s, 2)) == 4);
	CHECK("_LoadSeg was served once, CODE 3 loaded once and still locked", s->seg_loads[3] == 1 && s->loads == 1 && s->releases == 0);
	CHECK("the called entry is now: segment number, JMP abs.L, address of the code after the 4-byte header", entry_jumps_to(s, E_SEG3A, base + 4));
	CHECK("every other entry of the segment was rewritten too, with its own offset (4) after the header", entry_jumps_to(s, E_SEG3B, base + 4 + 4));
	CHECK("the entries of the other segments are untouched", entry_is_unloaded(s, E_SEG1) && entry_is_unloaded(s, E_SEG2));
	CHECK("the stack and the registers are as the caller had them", regs_kept(s));
}

/* A routine of segment 1 and one of segment 2: each segment loads on its first call. */
static void loadseg_each_segment(struct sc *s)
{
	static const unsigned calls[] = { E_SEG1, E_SEG2, E_SEG1 };

	app_calls(s, calls, 3);
	run(s);
	CHECK("segments 1 and 2 both load on their first call and return their values", returned(s) && rd32(s, CELL(s, 0)) == 1
		&& rd32(s, CELL(s, 1)) == 2 && rd32(s, CELL(s, 2)) == 1);
	CHECK("one load each", s->seg_loads[1] == 1 && s->seg_loads[2] == 1 && s->loads == 2);
	CHECK("segment 2's header said its entry is the second: that one is rewritten, the third is not", entry_jumps_to(s, E_SEG2, s->seg_at[2] + 4)
		&& entry_is_unloaded(s, E_SEG3A));
}

/* The loader reads where the table is from CurJTOffset, as the Segment Manager does (IM 7-11): moved by 2, no entry is one. */
static void curjtoffset_is_read(struct sc *s)
{
	uint8_t *word = classic_lowmem_at(&s->e.img, "CurJTOffset", 2, &s->err);

	CHECK("CurJTOffset is a low-memory global", word != NULL);
	classic_put16(word, (uint16_t)(classic_get16(word) + 2));
	call_entry(s, E_SEG1);
	CHECK("with CurJTOffset moved, the entry the application called is not a jump table entry", s->last == CLASSIC_NATIVE_FAILED
		&& strstr(s->err.message, "not a jump table entry") && s->loads == 0);
}

/* ---- UnloadSeg ---- */

/* UnloadSeg puts all of the segment's entries back as the linker made them, the segment is released, and the next call loads it
   again (the segment may land elsewhere, and the entries follow). Called with the address of the second entry's routine it unloads
   the same segment. */
static void unloadseg_restores(struct sc *s)
{
	call_entry(s, E_SEG3A);
	unload_from_app(s, entry(s, E_SEG3B) + 2);
	CHECK("UnloadSeg returns to its caller with the stack as it was", returned(s) && regs_kept(s));
	CHECK("both entries of segment 3 are back in the unloaded form, byte for byte as the linker wrote them", table_is(s, s->f.code0 + 16));
	CHECK("the segment was released once", s->releases == 1 && s->loads == 1);
	call_entry(s, E_SEG3B);
	CHECK("calling it again loads the segment again and runs the routine", returned(s) && rd32(s, CELL(s, 0)) == 4
		&& s->seg_loads[3] == 2 && s->loads == 2);
	CHECK("and the entry jumps to where it was put this time", entry_jumps_to(s, E_SEG3B, s->seg_at[3] + 4 + 4)
		&& entry_jumps_to(s, E_SEG3A, s->seg_at[3] + 4));
}

/* UnloadSeg of a routine whose segment is not loaded changes nothing; of an address that is not in the jump table, it refuses. */
static void unloadseg_edges(struct sc *s)
{
	unload_from_app(s, entry(s, E_SEG1) + 2);
	CHECK("UnloadSeg of a segment that is not loaded is a no-op", returned(s) && regs_kept(s) && s->releases == 0 && entry_is_unloaded(s, E_SEG1));
	unload_from_app(s, APP(s));
	CHECK("UnloadSeg of an address outside the jump table is refused, saying so", s->last == CLASSIC_NATIVE_FAILED
		&& s->err.status == CLASSIC_ERR_RESOURCE && strstr(s->err.message, "not a jump table entry"));
}

/* A loaded entry that somebody changed to jump outside its segment: UnloadSeg cannot compute its offset, refuses, and the entries
   before it, which are fine, stay loaded too (the table is checked before it is written). */
static void unloadseg_atomic(struct sc *s)
{
	uint8_t before[8 * NENTRIES];

	call_entry(s, E_SEG3A);
	wr32(s, entry(s, E_SEG3B) + 4, s->seg_at[3] + 0x2000);  /* a hand-written loaded entry: JMP past the end of CODE 3 */
	memcpy(before, at(s, jt(s), sizeof before), sizeof before);
	unload_from_app(s, entry(s, E_SEG3A) + 2);
	CHECK("UnloadSeg refuses a loaded entry that jumps outside its segment, saying where", s->last == CLASSIC_NATIVE_FAILED
		&& s->err.status == CLASSIC_ERR_RESOURCE && strstr(s->err.message, "outside its CODE"));
	CHECK("the jump table is byte for byte as it was, the good entry too, and the segment is not released", table_is(s, before) && s->releases == 0);
}

/* UnloadSeg from the segment's own code: its return address is inside it. */
static void unloadseg_from_inside(struct sc *s)
{
	classic_put32(s->f.seg[7] + CODE8_ENTRY_AT, entry(s, E_SELF) + 2);  /* the routine unloads its own segment */
	call_entry(s, E_SELF);
	CHECK("UnloadSeg called from inside the segment it unloads is refused, saying so", s->last == CLASSIC_NATIVE_FAILED
		&& s->err.status == CLASSIC_ERR_RESOURCE && strstr(s->err.message, "called from inside segment 8"));
	CHECK("the segment stays loaded and locked", rd16(s, entry(s, E_SELF) + 2) == 0x4EF9 && s->loads == 1 && s->releases == 0);
}

/* ---- refusals: the jump table stays as it was and nothing stays locked ---- */

static void refuse(struct sc *s, unsigned e, enum classic_status status, const char *needle)
{
	call_entry(s, e);
	CHECK("the call stops at the loader, which refuses", s->last == CLASSIC_NATIVE_FAILED && !returned(s));
	CHECK("with the status of the cause", s->err.status == status);
	if (!strstr(s->err.message, needle))
		printf("  message: %s\n", s->err.message);
	CHECK("and a message that names it", strstr(s->err.message, needle) != NULL);
	CHECK("the entry is still unloaded", entry_is_unloaded(s, e));
	CHECK("whatever was loaded was released", s->loads == s->releases);
}

static void refuse_cfm68k(struct sc *s) { refuse(s, E_CFM68K, CLASSIC_ERR_UNSUPPORTED, "CFM-68K segment (header 0xFFFD)"); }
static void refuse_far_short(struct sc *s) { refuse(s, E_FAR, CLASSIC_ERR_RESOURCE, "shorter than its 40-byte far header"); }
static void refuse_missing(struct sc *s) { refuse(s, E_MISSING, CLASSIC_ERR_RESOURCE, "no CODE 9 resource"); }
static void refuse_offset(struct sc *s) { refuse(s, E_BADOFF, CLASSIC_ERR_RESOURCE, "offset 0x100 is outside the 6 bytes of CODE 6"); }

/* A segment of two entries whose second offset is past the end, called through the first, which is fine: refused, and the first
   entry is not rewritten either. */
static void refuse_two_entries_atomic(struct sc *s)
{
	refuse(s, E_TWO_A, CLASSIC_ERR_RESOURCE, "offset 0x100 is outside the 8 bytes of CODE 7");
	CHECK("the second entry is untouched too: the table is byte for byte as the linker wrote it", table_is(s, s->f.code0 + 16));
}

/* A segment that is loaded stays so, and locked, when a later call into it is refused: only a load that just happened is undone. */
static void refuse_keeps_loaded_segment(struct sc *s)
{
	call_entry(s, E_SEG3A);
	PUT(s, entry(s, E_SEG3B), 0x0100, 0x3F3C, 3, 0xA9F0);  /* entry 3B put back to unloaded, with an offset past the end of CODE 3 */
	call_entry(s, E_SEG3B);
	CHECK("a call through a corrupt unloaded entry of a loaded segment is refused", s->last == CLASSIC_NATIVE_FAILED
		&& strstr(s->err.message, "outside the 12 bytes of CODE 3"));
	CHECK("the segment was not released, and the good entry still jumps", s->loads == 1 && s->releases == 0
		&& entry_jumps_to(s, E_SEG3A, s->seg_at[3] + 4) && s->sl.segs[0].loaded);
}

/* ---- GetAppParms, ExitToShell, _HWPriv ---- */

#define NAME_BUF(s) (REGS(s) + 0x200)
#define PEA(a) 0x4879, HI(a), LO(a)  /* PEA abs.L */
#define CUR_AP_NAME 0x910u

static void get_app_parms_call(struct sc *s)
{
	eng_start(s, APP(s), 0);
	PUT(s, APP(s), PEA(NAME_BUF(s)), PEA(CELL(s, 0)), PEA(CELL(s, 1)), 0xA9F5, RTS);
	run(s);
}

/* GetAppParms(name, refnum, handle): the name is a Pascal string, the reference number is the one the image was built with, and
   the handle is AppParmHandle's, which leads to the Finder information of an empty list: message appOpen (0), count 0. */
static void getappparms(struct sc *s)
{
	uint8_t *name = at(s, NAME_BUF(s), 40), *apparm = at(s, 0x0AEC, 4);
	uint32_t block;

	memset(name, 0xEE, 40);
	get_app_parms_call(s);
	CHECK("GetAppParms returns to its caller with the stack popped", returned(s) && regs_kept(s));
	CHECK("apName is CurApName, a Pascal string of the application's file name", name[0] == 11 && !memcmp(name + 1, "Fixture App", 11) && name[12] == 0xEE);
	CHECK("apRefNum is the application's resource file reference number", rd16(s, CELL(s, 0)) == 2);
	CHECK("apParam is AppParmHandle, which is set", rd32(s, CELL(s, 1)) == classic_get32(apparm) && classic_get32(apparm) != 0);
	block = rd32(s, rd32(s, CELL(s, 1)));
	CHECK("the handle leads to message appOpen and no files, which is what CountAppFiles reads", rd16(s, block) == 0 && rd16(s, block + 2) == 0);
	CHECK("the Finder information is in the image's own page", classic_image_at(&s->e.img, block, 4) != NULL);
}

/* The application can write CurApName: a length over the 33 characters the global holds is cut, never read past it. */
static void getappparms_clamps_the_name(struct sc *s)
{
	uint8_t *name = at(s, NAME_BUF(s), 40);

	memset(name, 0xEE, 40);
	at(s, CUR_AP_NAME, 1)[0] = 200;
	get_app_parms_call(s);
	CHECK("a CurApName length of 200 gives a name of 33 characters, and nothing beyond", returned(s) && name[0] == 33 && name[34] == 0xEE);
}

/* ExitToShell ends the run with its own result, before the next instruction. */
static void exit_to_shell(struct sc *s)
{
	eng_start(s, APP(s), 0);
	PUT(s, APP(s), 0xA9F4, MOVEQ(7, 0), RTS);
	run(s);
	CHECK("ExitToShell ends the run with the exit result", s->last == CLASSIC_NATIVE_EXIT && !returned(s));
	CHECK("no instruction of the application ran after it", reg32(s, R_D(0)) == s->e.init_d[0]);
}

static void hwpriv_call(struct sc *s, uint32_t selector)
{
	eng_start(s, APP(s), 0);
	PUT(s, APP(s), 0x203C, HI(selector), LO(selector), 0xA198, 0x40F9, HI(CELL(s, 1)), LO(CELL(s, 1)),
		0x23C0, HI(CELL(s, 0)), LO(CELL(s, 0)), RTS);  /* move.l #sel,d0; _HWPriv; move sr,c1; move.l d0,c0 */
	run(s);
}

/* _HWPriv with the documented cache selectors (the selector is the low word of D0) succeeds: D0 is 0 (FALSE for the two that
   return the previous cache state, noErr for the rest), Z set, N V C clear, every other register and the stack as they were. */
static void hw_priv(struct sc *s)
{
	static const uint32_t selectors[] = { 0, 1, 2, 3, 9, 0xFFFF0001u };
	unsigned i, bad = 0;

	for (i = 0; i < sizeof selectors / sizeof selectors[0]; i++) {
		hwpriv_call(s, selectors[i]);
		bad += !(returned(s) && rd32(s, CELL(s, 0)) == 0 && (rd16(s, CELL(s, 1)) & 0x0F) == 0x04 && regs_kept(s));
	}
	CHECK("_HWPriv returns D0 = 0 for selectors 0, 1, 2, 3 and 9 (and ignores D0's high word), Z set, registers and stack as they were", bad == 0);
}

/* Any other selector is refused, naming it. */
static void hw_priv_refuses(struct sc *s)
{
	static const uint32_t selectors[] = { 4, 0x10, 0x8000 };
	unsigned i, bad = 0;

	for (i = 0; i < sizeof selectors / sizeof selectors[0]; i++) {
		char want[40];

		snprintf(want, sizeof want, "selector %u ", selectors[i]);
		hwpriv_call(s, selectors[i]);
		bad += !(s->last == CLASSIC_NATIVE_FAILED && !returned(s) && strstr(s->err.message, want));
	}
	CHECK("_HWPriv with a selector the manual does not document stops the run and names the selector", bad == 0);
}

static void (*const scenarios[])(struct sc *) = {
	loadseg_through_jump_table, loadseg_each_segment, curjtoffset_is_read,
	unloadseg_restores, unloadseg_edges, unloadseg_atomic, unloadseg_from_inside,
	refuse_cfm68k, refuse_far_short, refuse_missing, refuse_offset, refuse_two_entries_atomic, refuse_keeps_loaded_segment,
	getappparms, getappparms_clamps_the_name, exit_to_shell, hw_priv, hw_priv_refuses,
};

int main(void)
{
	static const enum classic_model models[] = { CLASSIC_MODEL_68000, CLASSIC_MODEL_68030 };
	static struct sc s;
	unsigned m, i;
	int before = 0;

	setvbuf(stdout, NULL, _IONBF, 0);
	for (m = 0; m < sizeof models / sizeof models[0]; m++)
		for (i = 0; i < sizeof scenarios / sizeof scenarios[0]; i++) {
			if (!setup(&s, models[m]))
				return 1;
			scenarios[i](&s);
			if (failures != before)
				printf("  (CPU model %d, scenario %u)\n", (int)models[m], i);
			before = failures;
			teardown(&s);
		}
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
