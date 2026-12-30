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
	void *allocs[4];
	unsigned nallocs;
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
	for (unsigned i = 0; i < s->nallocs; i++)
		free(s->allocs[i]);
	memset(s, 0, sizeof *s);
}

static int setup(struct sc *s, enum classic_model model)
{
	struct classic_host h = { &s->e.host, real_map, real_warn };
	struct classic_segio io = { s, io_at, NULL, io_load, io_release };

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

/* The address of the loader's _LoadSeg routine, which a program that patches the trap jumps to */
static uint32_t loadseg_routine(struct sc *s)
{
	uint32_t i;

	for (i = 0; i < s->e.img.nstubs; i++)
		if (s->e.img.stubs[i].name != NULL && !strcmp(s->e.img.stubs[i].name, "LoadSeg"))
			return classic_stub_address(&s->e.img, i);
	return 0;
}

/* A patch that hands on to the original routine: the stack as the entry of segment 3 leaves it, and a jump */
static void loadseg_patch_tail_jump(struct sc *s)
{
	uint32_t a = APP(s), done = a + 22, old = loadseg_routine(s), ret = entry(s, E_SEG3A) + 8;

	eng_start(s, a, 0);
	PUT(s, a, 0x4879, HI(done), LO(done), 0x3F3C, 3, 0x4879, HI(ret), LO(ret), 0x4EF9, HI(old), LO(old),
		0x23C0, HI(CELL(s, 0)), LO(CELL(s, 0)), RTS);
	run(s);
	CHECK("with the entry's return address the routine is entered through the entry", old != 0 && returned(s) && regs_kept(s)
		&& rd32(s, CELL(s, 0)) == 3 && entry_jumps_to(s, E_SEG3A, s->seg_at[3] + 4));
}

/* A patch that wants control back: its own return address, 6 bytes after the instruction to go on with */
static void loadseg_patch_own_return(struct sc *s)
{
	uint32_t a = APP(s), x = a + 16, done = x + 6, old = loadseg_routine(s);

	eng_start(s, a, 0);
	PUT(s, a, 0x3F3C, 3, 0x4879, HI(x + 6), LO(x + 6), 0x4EF9, HI(old), LO(old), 0x4EF9, HI(done), LO(done),
		MOVEQ(9, 0), 0x23C0, HI(CELL(s, 0)), LO(CELL(s, 0)), RTS);
	run(s);
	CHECK("the patch goes on at its return address less 6, with the segment loaded", returned(s) && regs_kept(s)
		&& rd32(s, CELL(s, 0)) == 9 && s->loads == 1 && entry_jumps_to(s, E_SEG3A, s->seg_at[3] + 4)
		&& entry_jumps_to(s, E_SEG3B, s->seg_at[3] + 4 + 4));
}

/* A patch that calls the original by JSR abs.L: the return address less 6 is the JSR, which runs again, and the second time the stack
   no longer holds a segment number. The run ends, with a message. */
static void loadseg_patch_jsr(struct sc *s)
{
	uint32_t a = APP(s), old = loadseg_routine(s);

	eng_start(s, a, 0);
	PUT(s, a, 0x3F3C, 3, 0x4EB9, HI(old), LO(old), RTS);
	run(s);
	CHECK("a JSR to the original runs again and the loader then refuses", s->last == CLASSIC_NATIVE_FAILED && !returned(s)
		&& s->loads == 1);
}

/* Return addresses with nothing to continue at: below 6, odd, and outside the program's memory */
static void loadseg_bad_return(struct sc *s)
{
	static const uint32_t bad[] = { 0, 4, 0x00200001u, 0xFFFF0000u };
	uint32_t a = APP(s), old = loadseg_routine(s);
	unsigned i;

	for (i = 0; i < sizeof bad / sizeof bad[0]; i++) {
		eng_start(s, a, 0);
		PUT(s, a, 0x3F3C, 3, 0x4879, HI(bad[i]), LO(bad[i]), 0x4EF9, HI(old), LO(old));
		run(s);
		CHECK("a return address that cannot be continued at is refused before anything is loaded",
			s->last == CLASSIC_NATIVE_FAILED && s->loads == 0 && strstr(s->err.message, "nothing to continue at"));
	}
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
	CHECK("UnloadSeg of an address outside the jump table returns and unloads nothing", returned(s) && regs_kept(s) && s->releases == 0);
	call_entry(s, E_SEG3A);
	unload_from_app(s, entry(s, E_SEG3A) + 4);
	CHECK("so does an address inside an entry that is not the routine's", returned(s) && regs_kept(s) && s->releases == 0
		&& entry_jumps_to(s, E_SEG3A, s->seg_at[3] + 4));
	unload_from_app(s, 0);
	CHECK("and a NULL address", returned(s) && regs_kept(s) && s->releases == 0);
	unload_from_app(s, 1);
	CHECK("and an address below 2, whose entry would lie below 0", returned(s) && regs_kept(s) && s->releases == 0);
}

/* UnloadSeg of the address of a routine in a loaded segment's code, not of its jump table entry (what a routine gets for another
   routine of its own segment): the Segment Manager documents only the entry; nothing is unloaded, and the call returns. */
static void unloadseg_code_address(struct sc *s)
{
	call_entry(s, E_SEG3A);
	unload_from_app(s, s->seg_at[3] + 4 + 4);
	CHECK("UnloadSeg of an address in a loaded segment's code returns and unloads nothing", returned(s) && regs_kept(s) && s->releases == 0
		&& entry_jumps_to(s, E_SEG3A, s->seg_at[3] + 4) && entry_jumps_to(s, E_SEG3B, s->seg_at[3] + 4 + 4));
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
	CHECK("UnloadSeg called from inside the segment it unloads returns and leaves it loaded", s->last == CLASSIC_NATIVE_DONE);
	CHECK("the segment stays loaded and locked", rd16(s, entry(s, E_SELF) + 2) == 0x4EF9 && s->loads == 1 && s->releases == 0);
}

/* A jump table has no entry that is the segment's alone: the entries a segment's header names may be the same ones other segments
   named (a program whose first segment only starts the others does this), and every _LoadSeg just rewrites them. Twelve more
   segments than the fixture's eleven entries are loaded, one after the other, each through entry 0 put back to its unloaded
   form. */
#define MANY_SEGS 12
static uint8_t many_code[MANY_SEGS][8];

static void more_segments_than_entries(struct sc *s)
{
	unsigned k, ok = 0;

	for (k = 0; k < MANY_SEGS; k++) {
		int16_t id = (int16_t)(20 + k);

		classic_put16(many_code[k], 0);
		classic_put16(many_code[k] + 2, 1);
		classic_put16(many_code[k] + 4, MOVEQ(id, 0));
		classic_put16(many_code[k] + 6, RTS);
		res_add(&s->f.x.res, CLASSIC_RES_CODE, id, many_code[k], sizeof many_code[k]);
		PUT(s, entry(s, E_SEG1), 0, 0x3F3C, (uint16_t)id, 0xA9F0);
		call_entry(s, E_SEG1);
		if (returned(s) && s->last == CLASSIC_NATIVE_DONE && rd32(s, CELL(s, 0)) == (uint32_t)id)
			ok++;
	}
	CHECK("more segments than the table has entries load, each through the one entry, and run its routine", ok == MANY_SEGS);
	CHECK("every one of them is loaded and locked", s->loads == MANY_SEGS && s->releases == 0 && s->sl.nsegs == MANY_SEGS);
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

/* The documents the application is opened with are in the Finder information as AppFile records (Inside Macintosh: Files, "Finder
   Information"): the message appOpen, the count, then per file the volume, type, version and the name, padded to an even length. */
static void app_files_list(struct sc *s)
{
	struct classic_app_file files[2] = { { 0, 0x54455854u, 1, { 5, 'a', '.', 't', 'x', 't' } }, { 0, 0, 0, { 2, 'b', 'c' } } };
	struct classic_app_file many[CLASSIC_MAX_APP_FILES + 1] = { 0 };
	struct classic_app_file longname = { 0, 0, 0, { 32 } };
	uint32_t block;

	CHECK("two documents are accepted", classic_segload_set_files(&s->sl, files, 2, &s->err) == CLASSIC_OK);
	block = rd32(s, rd32(s, 0x0AEC));
	CHECK("the message is appOpen and the count is 2", rd16(s, block) == 0 && rd16(s, block + 2) == 2);
	CHECK("the first record has the volume, type, version and name", rd16(s, block + 4) == 0 && rd32(s, block + 6) == 0x54455854u
		&& rd16(s, block + 10) == 1 && rd16(s, block + 12) == 0x0561u && !memcmp(at(s, block + 14, 4), ".txt", 4));
	CHECK("the second record follows the first, whose 6-byte name needs no padding", rd16(s, block + 18) == 0 && rd32(s, block + 20) == 0
		&& rd16(s, block + 24) == 0 && rd16(s, block + 26) == 0x0262u);
	CHECK("more documents than the page holds are refused", classic_segload_set_files(&s->sl, many, CLASSIC_MAX_APP_FILES + 1, &s->err) == CLASSIC_ERR_ARG);
	CHECK("a name over 31 characters is refused", classic_segload_set_files(&s->sl, &longname, 1, &s->err) == CLASSIC_ERR_ARG);
	CHECK("a refusal leaves the list as it was", rd16(s, block + 2) == 2);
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

/* SysError takes its code in D0 and ends the program. */
static void sys_error(struct sc *s)
{
	uint8_t *text = at(s, NAME_BUF(s), 16);

	memcpy(text, "\013Range Check", 12);
	eng_start(s, APP(s), 0);
	PUT(s, APP(s), 0x303C, 0x0019, 0xA9C9, 0x2E3C, 0x0000, 0x0001, RTS);  /* move.w #25,d0; _SysError; move.l #1,d7; rts */
	run(s);
	CHECK("SysError ends the program", s->last == CLASSIC_NATIVE_FAILED && !returned(s));
	CHECK("... and the report names the code in D0", strstr(s->err.message, "system error 25") != NULL);

	eng_start(s, APP(s), 0);
	PUT(s, APP(s), 0x2F3C, HI(NAME_BUF(s)), LO(NAME_BUF(s)), 0x303C, 0xFE15, 0xA9C9, RTS);  /* move.l #text,-(sp); SysError(-491) */
	run(s);
	CHECK("SysError(strUserBreak) ends the program", s->last == CLASSIC_NATIVE_FAILED);
	CHECK("... and the report repeats the message", strstr(s->err.message, "system error -491 (SysError): Range Check") != NULL);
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

/* _InitUtil (0xA03F) succeeds with D0 = 0, Z set, N V C clear, every other register and the stack as they were: the parameter RAM of the process is valid. */
static void init_util(struct sc *s)
{
	eng_start(s, APP(s), 0);
	PUT(s, APP(s), 0x203C, 0x0000, 0x7777, 0xA03F, 0x40F9, HI(CELL(s, 1)), LO(CELL(s, 1)),
		0x23C0, HI(CELL(s, 0)), LO(CELL(s, 0)), RTS);  /* move.l #0x7777,d0; _InitUtil; move sr,c1; move.l d0,c0 */
	run(s);
	CHECK("_InitUtil returns D0 = 0, Z set, registers and stack as they were", returned(s) && rd32(s, CELL(s, 0)) == 0
		&& (rd16(s, CELL(s, 1)) & 0x0F) == 0x04 && regs_kept(s));
}

/* _SetDateTime (0xA03A) and _WriteParam (0xA038) succeed with D0 = 0 and change nothing (GUESS PM3), registers and stack as they were. */
static void host_owned_writes(struct sc *s)
{
	static const uint16_t words[] = { 0xA03A, 0xA038 };
	unsigned i, bad = 0;

	for (i = 0; i < 2; i++) {
		eng_start(s, APP(s), 0);
		PUT(s, APP(s), 0x203C, 0x0000, 0x7777, words[i], 0x40F9, HI(CELL(s, 1)), LO(CELL(s, 1)),
			0x23C0, HI(CELL(s, 0)), LO(CELL(s, 0)), RTS);  /* move.l #0x7777,d0; trap; move sr,c1; move.l d0,c0 */
		run(s);
		bad += !(returned(s) && rd32(s, CELL(s, 0)) == 0 && regs_kept(s));
	}
	CHECK("_SetDateTime and _WriteParam return D0 = 0, registers and stack as they were", bad == 0);
}

/* _Enqueue (0xA96F) and _Dequeue (0xA96E): A0 the element, A1 the queue header (qFlags word, qHead long, qTail long); the element's qLink is its first long. */
#define QH(s) (APP(s) + 0x400)
#define QE0(s) (APP(s) + 0x440)
#define QE1(s) (APP(s) + 0x450)
#define QE2(s) (APP(s) + 0x460)

static uint32_t qlink(struct sc *s, uint32_t e) { return rd32(s, e); }

static void queue_trap(struct sc *s, uint32_t word, uint32_t elem)
{
	eng_start(s, APP(s), 0);
	PUT(s, APP(s), 0x207C, HI(elem), LO(elem), 0x227C, HI(QH(s)), LO(QH(s)), word, 0x23C0, HI(CELL(s, 0)), LO(CELL(s, 0)), RTS);  /* move.l #elem,a0; move.l #QH(s),a1; trap; move.l d0,c0 */
	run(s);
}

static void queues(struct sc *s)
{
	unsigned bad = 0;

	wr32(s, QH(s) + 2, 0);
	wr32(s, QH(s) + 6, 0);
	queue_trap(s, 0xA96F, QE0(s));     /* Enqueue into the empty queue */
	bad += !(returned(s) && rd32(s, CELL(s, 0)) == 0 && rd32(s, QH(s) + 2) == QE0(s) && rd32(s, QH(s) + 6) == QE0(s) && qlink(s, QE0(s)) == 0);
	queue_trap(s, 0xA96F, QE1(s));     /* at the end */
	queue_trap(s, 0xA96F, QE2(s));
	bad += !(rd32(s, QH(s) + 2) == QE0(s) && rd32(s, QH(s) + 6) == QE2(s) && qlink(s, QE0(s)) == QE1(s) && qlink(s, QE1(s)) == QE2(s) && qlink(s, QE2(s)) == 0);
	queue_trap(s, 0xA96E, QE1(s));     /* Dequeue from the middle */
	bad += !(returned(s) && rd32(s, CELL(s, 0)) == 0 && qlink(s, QE0(s)) == QE2(s) && rd32(s, QH(s) + 2) == QE0(s) && rd32(s, QH(s) + 6) == QE2(s));
	queue_trap(s, 0xA96E, QE1(s));     /* no longer in the queue: qErr */
	bad += !(returned(s) && rd32(s, CELL(s, 0)) == 0xFFFFFFFFu);
	queue_trap(s, 0xA96E, QE2(s));     /* the last one: qTail is the one before */
	bad += !(rd32(s, QH(s) + 6) == QE0(s) && qlink(s, QE0(s)) == 0 && rd32(s, QH(s) + 2) == QE0(s));
	queue_trap(s, 0xA96E, QE0(s));     /* the only one: the queue is empty */
	bad += !(rd32(s, QH(s) + 2) == 0 && rd32(s, QH(s) + 6) == 0);
	CHECK("_Enqueue appends with qLink 0 and _Dequeue removes the first, a middle and the last element, qErr for one that is not queued", bad == 0);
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
	loadseg_patch_tail_jump, loadseg_patch_own_return, loadseg_patch_jsr, loadseg_bad_return,
	unloadseg_restores, unloadseg_edges, unloadseg_code_address, unloadseg_atomic, unloadseg_from_inside,
	refuse_cfm68k, refuse_far_short, refuse_missing, refuse_offset, refuse_two_entries_atomic, refuse_keeps_loaded_segment,
	getappparms, app_files_list, getappparms_clamps_the_name, exit_to_shell, sys_error, hw_priv, init_util, host_owned_writes, queues, hw_priv_refuses, more_segments_than_entries,
};

/* ---- far-model (0xFFFF) multi-segment fixture and bounds/relocation tests ---- */

#define FAR_JT_OFF 32u
#define FAR_NENTRIES 8u
enum { FE_NEAR1, FE_FLAG, FE_RESV, FE_SEG2_NEAR, FE_SEG2_FAR, FE_SEG3A, FE_SEG3B, FE_SEG4 };

static void put_far_hdr(uint8_t *b, uint32_t near_off, uint32_t near_cnt, uint32_t far_off, uint32_t far_cnt,
	uint32_t a5_rel, uint32_t a5_val, uint32_t pc_rel, uint32_t load_addr)
{
	memset(b, 0, 40);
	classic_put16(b, 0xFFFF);
	classic_put32(b + 4, near_off);
	classic_put32(b + 8, near_cnt);
	classic_put32(b + 12, far_off);
	classic_put32(b + 16, far_cnt);
	classic_put32(b + 20, a5_rel);
	classic_put32(b + 24, a5_val);
	classic_put32(b + 28, pc_rel);
	classic_put32(b + 32, load_addr);
}

static void put_jt_near(uint8_t *e, uint16_t off, int16_t seg)
{
	classic_put16(e, off);
	classic_put16(e + 2, 0x3F3C);
	classic_put16(e + 4, (uint16_t)seg);
	classic_put16(e + 6, 0xA9F0);
}

static void put_jt_far(uint8_t *e, int16_t seg, uint32_t off)
{
	classic_put16(e, (uint16_t)seg);
	classic_put16(e + 2, 0xA9F0);
	classic_put32(e + 4, off);
}

static void far_setup(struct sc *s, enum classic_model model)
{
	struct classic_host h = { &s->e.host, real_map, real_warn };
	struct classic_segio io = { s, io_at, NULL, io_load, io_release };
	uint8_t *code0_buf = s->f.code0;
	uint32_t i;

	memset(s, 0, sizeof *s);
	s->e.host.next = 0x00800000u;
	fx_init(&s->f.x);
	memset(code0_buf, 0, 16 + 8 * FAR_NENTRIES);
	classic_put32(code0_buf, FAR_JT_OFF + 8 * FAR_NENTRIES);
	classic_put32(code0_buf + 4, FBELOW);
	classic_put32(code0_buf + 8, 8 * FAR_NENTRIES);
	classic_put32(code0_buf + 12, FAR_JT_OFF);
	put_jt_near(code0_buf + 16 + 8 * FE_NEAR1, 0, 1);
	classic_put16(code0_buf + 16 + 8 * FE_FLAG + 2, 0xFFFF);
	put_jt_near(code0_buf + 16 + 8 * FE_SEG2_NEAR, 0x28, 2);
	put_jt_far(code0_buf + 16 + 8 * FE_SEG2_FAR, 2, 0x10040);
	put_jt_far(code0_buf + 16 + 8 * FE_SEG3A, 3, 0x28);
	put_jt_far(code0_buf + 16 + 8 * FE_SEG3B, 3, 0x2C);
	put_jt_far(code0_buf + 16 + 8 * FE_SEG4, 4, 0x28);
	res_set(&s->f.x.res, CLASSIC_RES_CODE, 0, code0_buf, 16 + 8 * FAR_NENTRIES);
	for (i = 0; i < 4; i++)
		classic_put16(s->f.seg[0] + 2 * i, code1[i]);
	res_add(&s->f.x.res, CLASSIC_RES_CODE, 1, s->f.seg[0], sizeof code1);
	s->f.x.opt.model = model;
	s->f.x.opt.stack_size = 64 * KB;
	if (classic_build_image(&h, &s->f.x.opt, &s->e.img, &s->err) != CLASSIC_OK
		|| classic_segload_init(&s->sl, &h, &s->e.img, &io, &s->err) != CLASSIC_OK
		|| !eng_create(s, model)) {
		printf("FAIL: far_setup %d: %s\n", (int)model, s->err.message);
		exit(1);
	}
}

static uint8_t *sc_alloc(struct sc *s, size_t n)
{
	uint8_t *p = calloc(1, n);

	s->allocs[s->nallocs++] = p;
	return p;
}

/* Builds CODE 2 (>64 KB far segment with near + far entries, A5 and segment relocations) and CODE 3. */
static void add_far_app_segs(struct sc *s)
{
	uint8_t *c2 = sc_alloc(s, 0x10080);
	uint8_t *c3 = sc_alloc(s, 0x40);
	static const uint16_t near_code[] = {
		0x2F08,                                    /* 0x28: move.l a0,-(sp) */
		0x207C, 0xFFFF, 0xFFF8,                    /* 0x2A: movea.l #-8,a0 (A5 reloc @0x2C) */
		0x20BC, 0xCAFE, 0xBABE,                    /* 0x30: move.l #0xCAFEBABE,(a0) */
		0x4EB9, 0x0001, 0x0040,                    /* 0x36: jsr 0x10040 (seg reloc @0x38) */
		0x2F00,                                    /* 0x3C: move.l d0,-(sp) */
		0x207C, 0, (uint16_t)(FAR_JT_OFF + 8 * FE_SEG3A + 2), /* 0x3E: movea.l #(jt3a+2),a0 (A5 reloc @0x40) */
		0x4E90,                                    /* 0x44: jsr (a0) */
		0x6100, 0x01B8,                            /* 0x46: bsr.w 0x200 */
		0xD09F,                                    /* 0x4A: add.l (sp)+,d0 */
		0x205F,                                    /* 0x4C: movea.l (sp)+,a0 */
		RTS,                                       /* 0x4E */
	};
	static const uint16_t helper_code[] = {
		0x207C, 0xFFFF, 0xFFFC,                    /* 0x200: movea.l #-4,a0 (A5 reloc @0x202, 2B delta 0x1C2) */
		0x20BC, 0x1122, 0x3344,                    /* 0x206: move.l #0x11223344,(a0) */
		RTS,                                       /* 0x20C */
	};
	static const uint16_t far_code[] = {
		0x2F08,                                    /* 0x10040: move.l a0,-(sp) */
		0x207C, 0x0001, 0x0052,                    /* 0x10042: movea.l #0x10052,a0 (seg reloc @0x10044, 5B delta) */
		0x2010,                                    /* 0x10048: move.l (a0),d0 */
		0x205F,                                    /* 0x1004A: movea.l (sp)+,a0 */
		RTS,                                       /* 0x1004C */
	};
	static const uint8_t a5_rel[] = { 0x16, 0x0A, 0x80, 0xE1, 0x00, 0x00 };       /* 0x2C, 0x40, 0x202 */
	static const uint8_t pc_rel[] = { 0x1C, 0x00, 0x80, 0x00, 0x80, 0x06, 0x00, 0x00 }; /* 0x38, 0x10044 */
	unsigned i;

	put_far_hdr(c2, FAR_JT_OFF + 8 * FE_SEG2_NEAR, 1, FAR_JT_OFF + 8 * FE_SEG2_FAR, 1, 0x10056, 0, 0x10060, 0);
	for (i = 0; i < sizeof near_code / 2; i++)
		classic_put16(c2 + 0x28 + 2 * i, near_code[i]);
	for (i = 0; i < sizeof helper_code / 2; i++)
		classic_put16(c2 + 0x200 + 2 * i, helper_code[i]);
	for (i = 0; i < sizeof far_code / 2; i++)
		classic_put16(c2 + 0x10040 + 2 * i, far_code[i]);
	classic_put32(c2 + 0x10052, 0x20);
	memcpy(c2 + 0x10056, a5_rel, sizeof a5_rel);
	memcpy(c2 + 0x10060, pc_rel, sizeof pc_rel);
	res_add(&s->f.x.res, CLASSIC_RES_CODE, 2, c2, 0x10080);

	put_far_hdr(c3, 0, 0, FAR_JT_OFF + 8 * FE_SEG3A, 2, 0, 0, 0, 0);
	classic_put16(c3 + 0x28, MOVEQ(0x30, 0));
	classic_put16(c3 + 0x2A, RTS);
	classic_put16(c3 + 0x2C, MOVEQ(0x31, 0));
	classic_put16(c3 + 0x2E, RTS);
	res_add(&s->f.x.res, CLASSIC_RES_CODE, 3, c3, 0x40);
}

static int far_entry_jumps_to(struct sc *s, unsigned i, int16_t seg, uint32_t address)
{
	return rd16(s, entry(s, i)) == (uint16_t)seg && rd16(s, entry(s, i) + 2) == 0x4EF9 && rd32(s, entry(s, i) + 4) == address;
}

static void far_cross_seg_and_reloc(struct sc *s, enum classic_model model)
{
	static const unsigned calls[] = { FE_NEAR1, FE_SEG2_NEAR, FE_SEG2_FAR, FE_SEG3B };

	far_setup(s, model);
	add_far_app_segs(s);
	app_calls(s, calls, 4);
	run(s);
	CHECK("mixed near + >64KB far segments run, relocate A5/segment refs and call across segments",
		returned(s) && rd32(s, CELL(s, 0)) == 1 && rd32(s, CELL(s, 1)) == 0x50
		&& rd32(s, CELL(s, 2)) == 0x20 && rd32(s, CELL(s, 3)) == 0x31);
	CHECK("A5-relocated 1B and 2B writes hit the A5 globals",
		rd32(s, s->e.img.a5 - 8) == 0xCAFEBABE && rd32(s, s->e.img.a5 - 4) == 0x11223344);
	CHECK("far segment 2 and 3 loaded once each, with near and far entries jumping to relocated targets",
		s->seg_loads[1] == 1 && s->seg_loads[2] == 1 && s->seg_loads[3] == 1 && s->loads == 3
		&& far_entry_jumps_to(s, FE_SEG2_NEAR, 2, s->seg_at[2] + 0x28)
		&& far_entry_jumps_to(s, FE_SEG2_FAR, 2, s->seg_at[2] + 0x10040)
		&& far_entry_jumps_to(s, FE_SEG3A, 3, s->seg_at[3] + 0x28));
	CHECK("far _LoadSeg keeps stack and non-D0 registers", regs_kept(s));
}

static void far_unload_reload_and_edges(struct sc *s, enum classic_model model)
{
	uint32_t first_addr;

	far_setup(s, model);
	add_far_app_segs(s);
	call_entry(s, FE_SEG2_FAR);
	first_addr = s->seg_at[2];
	unload_from_app(s, entry(s, FE_SEG2_NEAR) + 2);
	CHECK("UnloadSeg on a far segment restores both near and far entries byte for byte",
		returned(s) && regs_kept(s) && s->releases == 1 && !memcmp(at(s, jt(s), 8 * FAR_NENTRIES), s->f.code0 + 16, 8 * FAR_NENTRIES));
	unload_from_app(s, entry(s, FE_SEG2_FAR) + 2);
	CHECK("UnloadSeg on an already unloaded far entry is a no-op", returned(s) && s->releases == 1);
	call_entry(s, FE_SEG2_NEAR);
	CHECK("reloading far segment at a new address re-relocates and runs near + >64KB code",
		returned(s) && rd32(s, CELL(s, 0)) == 0x50 && s->seg_at[2] != first_addr && s->loads == 3
		&& far_entry_jumps_to(s, FE_SEG2_NEAR, 2, s->seg_at[2] + 0x28)
		&& far_entry_jumps_to(s, FE_SEG2_FAR, 2, s->seg_at[2] + 0x10040));

	/* Atomic UnloadSeg failure on a corrupt far loaded entry, then UnloadSeg from inside a far segment. */
	wr32(s, entry(s, FE_SEG2_FAR) + 4, s->seg_at[2] + 0x20000);
	unload_from_app(s, entry(s, FE_SEG2_NEAR) + 2);
	CHECK("UnloadSeg refuses a far loaded entry outside its segment atomically",
		s->last == CLASSIC_NATIVE_FAILED && s->err.status == CLASSIC_ERR_RESOURCE
		&& strstr(s->err.message, "outside its CODE") && s->releases == 1
		&& far_entry_jumps_to(s, FE_SEG2_NEAR, 2, s->seg_at[2] + 0x28));

	{
		uint8_t *c4 = sc_alloc(s, 0x40);
		put_far_hdr(c4, 0, 0, FAR_JT_OFF + 8 * FE_SEG4, 1, 0, 0, 0, 0);
		classic_put16(c4 + 0x28, 0x2F3C);
		classic_put32(c4 + 0x2A, entry(s, FE_SEG4) + 2);
		classic_put16(c4 + 0x2E, UNLOADSEG);
		classic_put16(c4 + 0x30, RTS);
		res_add(&s->f.x.res, CLASSIC_RES_CODE, 4, c4, 0x40);
		call_entry(s, FE_SEG4);
		CHECK("UnloadSeg from inside a far segment returns and leaves it loaded",
			s->last == CLASSIC_NATIVE_DONE && far_entry_jumps_to(s, FE_SEG4, 4, s->seg_at[4] + 0x28));
	}
}

/* Reused segment buffer with non-zero hdr.a5_value and hdr.load_addr shifts relocations by (new - recorded),
   including reloading an in-memory relocated buffer across UnloadSeg at a lower guest address (a5_delta == 0). */
static void far_reused_buffer_delta(struct sc *s, enum classic_model model)
{
	uint8_t *c4;
	uint32_t old_base = 0x00400000u, old_a5 = 0x00410000u, addr1, addr2, free_at;

	far_setup(s, model);
	c4 = sc_alloc(s, 0x54);
	put_far_hdr(c4, 0, 0, FAR_JT_OFF + 8 * FE_SEG4, 1, 0x40, old_a5, 0x44, old_base);
	classic_put16(c4 + 0x28, 0x207C);
	classic_put32(c4 + 0x2A, old_a5 - 8);           /* A5-relocated address biased by old_a5 */
	classic_put16(c4 + 0x2E, 0x20BC);
	classic_put32(c4 + 0x30, 0x12345678u);          /* move.l #0x12345678,(a0) */
	classic_put16(c4 + 0x34, 0x207C);
	classic_put32(c4 + 0x36, old_base + 0x4C);      /* seg-relocated address biased by old_base */
	classic_put16(c4 + 0x3A, 0x2010);               /* move.l (a0),d0 */
	classic_put16(c4 + 0x3C, RTS);
	c4[0x40] = 0x15;                                /* A5 reloc at 0x2A; 00 00 at 0x41..0x42 */
	c4[0x44] = 0x1B;                                /* PC reloc at 0x36; 00 00 at 0x45..0x46 */
	classic_put32(c4 + 0x4C, 0x67);
	res_add(&s->f.x.res, CLASSIC_RES_CODE, 4, c4, 0x54);

	free_at = s->e.host.next;  /* past the image: its heap's room, stack and world are mapped from 0x00800000 up */
	s->e.host.next = free_at + 0x80000u;
	call_entry(s, FE_SEG4);
	addr1 = s->seg_at[4];
	CHECK("nonzero hdr a5_value and load_addr apply (new - old) delta cleanly",
		returned(s) && rd32(s, CELL(s, 0)) == 0x67 && rd32(s, s->e.img.a5 - 8) == 0x12345678u);

	/* Simulate retained in-memory resource across UnloadSeg, then reload at a lower address with a5_delta == 0. */
	memcpy(c4, at(s, addr1, 0x54), 0x54);
	unload_from_app(s, entry(s, FE_SEG4) + 2);
	wr32(s, s->e.img.a5 - 8, 0);
	s->e.host.next = free_at + 0x40000u;
	call_entry(s, FE_SEG4);
	addr2 = s->seg_at[4];
	CHECK("reloading retained buffer at a lower address shifts relocations down with a5_delta == 0",
		returned(s) && addr2 < addr1 && rd32(s, CELL(s, 0)) == 0x67
		&& rd32(s, s->e.img.a5 - 8) == 0x12345678u && far_entry_jumps_to(s, FE_SEG4, 4, addr2 + 0x28));
}

static void far_refuse_case(enum classic_model model, const uint8_t *c4, uint32_t len, uint32_t jt_off_override,
	const char *needle)
{
	struct sc s;

	far_setup(&s, model);
	if (jt_off_override)
		put_jt_far(at(&s, entry(&s, FE_SEG4), 8), 4, jt_off_override);
	res_add(&s.f.x.res, CLASSIC_RES_CODE, 4, c4, len);
	call_entry(&s, FE_SEG4);
	CHECK(needle, s.last == CLASSIC_NATIVE_FAILED && s.err.status == CLASSIC_ERR_RESOURCE
		&& strstr(s.err.message, needle) && s.loads == s.releases
		&& rd16(&s, entry(&s, FE_SEG4) + 2) == 0xA9F0);
	classic_segload_free(&s.sl);
	eng_release(&s);
}

static void refuse_bad_id(enum classic_model model, int16_t bad_id, int far_entry)
{
	struct sc s;

	far_setup(&s, model);
	if (far_entry)
		put_jt_far(at(&s, entry(&s, FE_SEG4), 8), bad_id, 0x28);
	else
		put_jt_near(at(&s, entry(&s, FE_SEG4), 8), 0, bad_id);
	call_entry(&s, FE_SEG4);
	CHECK("_LoadSeg rejects segment ID <= 0 without loading CODE 0",
		s.last == CLASSIC_NATIVE_FAILED && s.err.status == CLASSIC_ERR_RESOURCE
		&& strstr(s.err.message, "at least 1") && s.loads == 0);
	classic_segload_free(&s.sl);
	eng_release(&s);
}

static void far_refusals(struct sc *s, enum classic_model model)
{
	uint8_t buf[64];
	(void)s;

	refuse_bad_id(model, 0, 0);
	refuse_bad_id(model, 0, 1);
	refuse_bad_id(model, -1, 1);
	/* 1. No near or far entries. */
	put_far_hdr(buf, 0, 0, 0, 0, 0, 0, 0, 0);
	far_refuse_case(model, buf, 48, 0, "no near or far");
	/* 2. A5 offset below CurJTOffset / unaligned / count overflow. */
	put_far_hdr(buf, 0, 0, 16, 1, 0, 0, 0, 0);
	far_refuse_case(model, buf, 48, 0, "outside the");
	put_far_hdr(buf, 0, 0, FAR_JT_OFF + 8 * FE_SEG4 + 2, 1, 0, 0, 0, 0);
	far_refuse_case(model, buf, 48, 0, "into a table");
	put_far_hdr(buf, 0, 0, FAR_JT_OFF + 8 * FE_SEG4, 0x40000001u, 0, 0, 0, 0);
	far_refuse_case(model, buf, 48, 0, "into a table");
	/* 3. Overlapping near and far ranges. */
	put_far_hdr(buf, FAR_JT_OFF + 8 * FE_SEG4, 1, FAR_JT_OFF + 8 * FE_SEG4, 1, 0, 0, 0, 0);
	far_refuse_case(model, buf, 48, 0, "overlap");
	/* 4. Far entry routine offset < 0x28 or >= length. */
	put_far_hdr(buf, 0, 0, FAR_JT_OFF + 8 * FE_SEG4, 1, 0, 0, 0, 0);
	far_refuse_case(model, buf, 48, 0x10, "outside the 48 bytes");
	far_refuse_case(model, buf, 48, 0x30, "outside the 48 bytes");
	/* 5. Relocation table offset OOB or inside header. */
	put_far_hdr(buf, 0, 0, FAR_JT_OFF + 8 * FE_SEG4, 1, 12, 0, 0, 0);
	far_refuse_case(model, buf, 48, 0, "relocation table at 0xc");
	put_far_hdr(buf, 0, 0, FAR_JT_OFF + 8 * FE_SEG4, 1, 0, 0, 48, 0);
	far_refuse_case(model, buf, 48, 0, "relocation table at 0x30");
	/* 6. Unterminated, invalid 00 escape, zero delta (2B and 5B), target OOB (incl. tail <4B), overflow, and overlap. */
	put_far_hdr(buf, 0, 0, FAR_JT_OFF + 8 * FE_SEG4, 1, 0x2F, 0, 0, 0);
	buf[0x2F] = 0x15;
	far_refuse_case(model, buf, 48, 0, "unterminated");
	put_far_hdr(buf, 0, 0, FAR_JT_OFF + 8 * FE_SEG4, 1, 0x28, 0, 0, 0);
	buf[0x28] = 0x00; buf[0x29] = 0x01;
	far_refuse_case(model, buf, 48, 0, "invalid extended");
	buf[0x28] = 0x80; buf[0x29] = 0x00;
	far_refuse_case(model, buf, 48, 0, "zero delta");
	buf[0x28] = 0x00; buf[0x29] = 0x80; buf[0x2A] = 0x00; buf[0x2B] = 0x00; buf[0x2C] = 0x00;
	far_refuse_case(model, buf, 48, 0, "zero delta");
	buf[0x28] = 0x02; buf[0x29] = 0x00; buf[0x2A] = 0x00;
	far_refuse_case(model, buf, 48, 0, "outside code");
	buf[0x28] = 0x17; buf[0x29] = 0x00; buf[0x2A] = 0x00;  /* pos 0x2E in 49-byte seg: 3 bytes remain (< 4) */
	far_refuse_case(model, buf, 49, 0, "outside code");
	buf[0x28] = 0x00; buf[0x29] = 0xFF; buf[0x2A] = 0xFF; buf[0x2B] = 0xFF; buf[0x2C] = 0xFF;
	far_refuse_case(model, buf, 48, 0, "outside code");
	buf[0x28] = 0x80;
	far_refuse_case(model, buf, 41, 0, "truncated");
	buf[0x28] = 0x00; buf[0x29] = 0x80; buf[0x2A] = 0x00;
	far_refuse_case(model, buf, 44, 0, "invalid extended");
	/* Self-modifying A5 relocation targeting pc_reloc stream bytes (0x30) is refused atomically. */
	put_far_hdr(buf, 0, 0, FAR_JT_OFF + 8 * FE_SEG4, 1, 0x2C, 0, 0x30, 0);
	buf[0x2C] = 0x18; buf[0x2D] = 0x00; buf[0x2E] = 0x00;  /* A5 target 0x30 overlaps [0x30, 0x33) */
	buf[0x30] = 0x14; buf[0x31] = 0x00; buf[0x32] = 0x00;  /* PC target 0x28 */
	far_refuse_case(model, buf, 56, 0, "overlaps relocation data");
	/* 7. Far entry not covered by segment header's far range. */
	put_far_hdr(buf, 0, 0, FAR_JT_OFF + 8 * FE_SEG3A, 1, 0, 0, 0, 0);
	far_refuse_case(model, buf, 48, 0, "is not one of segment 4's");
}

static void (*const far_scenarios[])(struct sc *, enum classic_model) = {
	far_cross_seg_and_reloc, far_unload_reload_and_edges, far_reused_buffer_delta, far_refusals,
};

int main(void)
{
	static const enum classic_model models[] = { CLASSIC_MODEL_68000, CLASSIC_MODEL_68030 };
	static struct sc s;
	unsigned m, i;
	int before = 0;

	setvbuf(stdout, NULL, _IONBF, 0);
	for (m = 0; m < sizeof models / sizeof models[0]; m++) {
		for (i = 0; i < sizeof scenarios / sizeof scenarios[0]; i++) {
			if (!setup(&s, models[m]))
				return 1;
			scenarios[i](&s);
			if (failures != before)
				printf("  (CPU model %d, scenario %u)\n", (int)models[m], i);
			before = failures;
			teardown(&s);
		}
		for (i = 0; i < sizeof far_scenarios / sizeof far_scenarios[0]; i++) {
			far_scenarios[i](&s, models[m]);
			if (failures != before)
				printf("  (CPU model %d, far scenario %u)\n", (int)models[m], i);
			before = failures;
			teardown(&s);
		}
	}
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
