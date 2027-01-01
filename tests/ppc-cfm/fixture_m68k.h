/* SPDX-License-Identifier: GPL-3.0-only */
/* A CFM-68K fragment for the host tests of LaunchCFMApp's 68k call (check_m68k_call.c), built byte by byte from "Mac OS
   Runtime Architectures" ch. 8 and 9 (p. 8-5, 8-17, 8-22 to 8-27, 9-7, 9-12; src/libpef/CFM68K.md sections 4 and 8): a
   code section, a data section that is the A5 world and a loader section. The 68020 words are our own, encoded from the
   instruction formats of "M68000 Family Programmer's Reference Manual"; the table below says what each routine is.
   Nothing here comes from a real binary or from a Toolbox header.

   Why a builder of its own, the third for CFM-68K: src/libpef/tests/pef_m68k.c builds one library with one export, in a
   static function of a test with a main (3 sections, pattern-initialized data, 1 vector used), and tests/m68k-classic/
   cfm68k/gen_container.py builds an application with CODE resources in Python for the classic launch path. This one needs
   15 vectors, an export for each, a container that has no main, and C that links into a host test; reusing either would
   have been a rewrite of the same size.

   Every routine has the external entry of RT p. 2-13 (except noglue): A1 points at the second word of its transition
   vector and MOVE.L (A1),A5 (2A51) loads the A5 world from it, so a vector whose A5 word or A1 is wrong shows. Arguments are
   on the stack as the C convention of p. 5-5 puts them, and a fixed-argument routine pops them with RTD (4E74).

     get_magic  main: MOVE.L A7,12(A5), the stack pointer it was entered with, then D0 = the long at 4(A5), FX68_MAGIC
     init       MOVE.L 4(A7),8(A5): stores its argument at 8(A5); D0 = 0
     sub3       (a - b) + (c << 16), for sub3(a, b, c)
     bigret     a result of 8 bytes, {a, a + 1}, through the hidden pointer, which is pushed after the visible argument and
                so sits at 4(A7), ahead of a at 8(A7); returns the pointer in D0
     load       D0 = the long at the address that is its argument
     geta5      D0 = A5
     noglue     D0 = A5, with no external entry: A5 is what the caller loaded
     divzero    DIVU.W D1,D0 with D1 = 0: exception vector 5
     aline      the trap word A000: exception vector 10
     spin       MOVE.L D0,-(A7) forever: runs the stack out
     store      MOVE.L 8(A7),(A0), A0 = 4(A7): writes the long at the address that is its first argument
     getsp      D0 = A7 as the routine sees it (MOVE.L A7,D0)
     getsr      D0 = SR (MOVE SR,D0, privileged from the 68010 on)
     jumpsp     A0 = 8(A7), A7 = 4(A7), JMP (A0): sets A7 to its first argument and jumps to its second
     halt       (68030 only) PMOVE to TT0 (FC 6, all of memory) and TC (on, 4 KiB pages), then a read of data with no translation table: the
                fault in the fault's own handling is a double bus fault, which halts the CPU. Its data words follow the code
     terminate  the term routine, void (void) (IM PPCSoftware-63): MOVE.L #FX68_TERM_MARK,8(A5), then MOVE.L A7,12(A5): the stack
                pointer it was entered with */
#ifndef FIXTURE_M68K_H
#define FIXTURE_M68K_H

#include <pef/pef.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum fx68_routine {
	FX68_MAIN, FX68_INIT, FX68_SUB3, FX68_BIGRET, FX68_LOAD, FX68_GETA5, FX68_NOGLUE, FX68_DIVZERO, FX68_ALINE, FX68_SPIN,
	FX68_STORE, FX68_GETSP, FX68_GETSR, FX68_JUMPSP, FX68_TERMINATE, FX68_HALT, FX68_COUNT
};

enum {
	FX68_APP = 0,         /* main and init at the first two vectors */
	FX68_LIBRARY = 1,     /* no main, no init: a shared library */
	FX68_IMPORT = 2,      /* one imported library with one routine, which nothing refers to */
	FX68_TERM = 4,        /* the application has a term routine: the vector of "terminate", which takes nothing and stores FX68_TERM_MARK at A5 + 8 and its A7 at A5 + 12 */
	FX68_EMPTY_FIRST = 8, /* with FX68_IMPORT: a library that imports nothing comes first, so the import is of library 1 */
	FX68_MAX = 2048,
	/* the A5 world: A5 is at +0x20, the long at A5 + 4 is FX68_MAGIC, the one at A5 + 8 is where init stores and the one at A5 + 12 where main and term store their A7 */
	FX68_A5_OFF = 0x20, FX68_MAGIC_AT = 0x24, FX68_INIT_STORE_AT = 0x28, FX68_SP_AT = 0x2C,
	FX68_VECTORS = 0x30,  /* the 8-byte vectors {code, A5}, library kind (p. 9-7), one after the other */
	FX68_DATA_LEN = FX68_VECTORS + 8 * FX68_COUNT,
};
#define FX68_MAGIC 0xC0FFEE11u
#define FX68_TERM_MARK 0x7E57C0DEu  /* what the term routine leaves where init leaves its argument */
#define FX68_V(routine) (FX68_VECTORS + 8u * (unsigned)(routine))

#define FX68_GLUE 0x2A51
static const uint16_t fx68_main[] = { FX68_GLUE, 0x2B4F, 0x000C, 0x202D, 0x0004, 0x4E75 };
static const uint16_t fx68_init[] = { FX68_GLUE, 0x2B6F, 0x0004, 0x0008, 0x7000, 0x4E75 };
static const uint16_t fx68_sub3[] = { FX68_GLUE, 0x202F, 0x0004, 0x90AF, 0x0008, 0x222F, 0x000C, 0x4841, 0xD081, 0x4E74, 0x000C };
static const uint16_t fx68_bigret[] = { FX68_GLUE, 0x206F, 0x0004, 0x202F, 0x0008, 0x2080, 0x5280, 0x2140, 0x0004, 0x2008,
	0x4E74, 0x0008 };
static const uint16_t fx68_load[] = { FX68_GLUE, 0x206F, 0x0004, 0x2010, 0x4E74, 0x0004 };
static const uint16_t fx68_geta5[] = { FX68_GLUE, 0x200D, 0x4E75 };
static const uint16_t fx68_noglue[] = { 0x200D, 0x4E75 };
static const uint16_t fx68_divzero[] = { FX68_GLUE, 0x7200, 0x7001, 0x80C1, 0x4E75 };
static const uint16_t fx68_aline[] = { FX68_GLUE, 0xA000, 0x4E75 };
static const uint16_t fx68_spin[] = { FX68_GLUE, 0x2F00, 0x60FC };
static const uint16_t fx68_store[] = { FX68_GLUE, 0x206F, 0x0004, 0x20AF, 0x0008, 0x4E74, 0x0008 };
static const uint16_t fx68_getsp[] = { FX68_GLUE, 0x200F, 0x4E75 };
static const uint16_t fx68_getsr[] = { FX68_GLUE, 0x40C0, 0x4E75 };
static const uint16_t fx68_jumpsp[] = { 0x206F, 0x0008, 0x2E6F, 0x0004, 0x4ED0 };
static const uint16_t fx68_terminate[] = { FX68_GLUE, 0x2B7C, 0x7E57, 0xC0DE, 0x0008, 0x2B4F, 0x000C, 0x4E75 };
static const uint16_t fx68_halt[] = { FX68_GLUE, 0x41FA, 0x0012, 0x43FA, 0x0012, 0xF010, 0x0800, 0xF011, 0x4000, 0x2010, 0x4E75,
	0x00FF, 0x8160, 0x80C0, 0xAA00 };  /* LEA data(PC),A0; LEA data+4(PC),A1; PMOVE (A0),TT0; PMOVE (A1),TC; MOVE.L (A0),D0; RTS */

static const struct { const char *name; const uint16_t *words; unsigned count; } fx68_routines[FX68_COUNT] = {
#define R(n, a) { n, a, (unsigned)(sizeof a / sizeof a[0]) }
	R("get_magic", fx68_main), R("init", fx68_init), R("sub3", fx68_sub3), R("bigret", fx68_bigret), R("load", fx68_load),
	R("geta5", fx68_geta5), R("noglue", fx68_noglue), R("divzero", fx68_divzero), R("aline", fx68_aline),
	R("spin", fx68_spin), R("store", fx68_store), R("getsp", fx68_getsp), R("getsr", fx68_getsr),
	R("jumpsp", fx68_jumpsp), R("terminate", fx68_terminate), R("halt", fx68_halt),
#undef R
};

static const char fx68_data_export[] = "magic_data";

static void fx68_put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v;
}

static void fx68_put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

/* Listing 8-2 header of a section with no name, default address 0, 4-byte alignment */
static void fx68_section(uint8_t *b, unsigned i, uint32_t total, uint32_t offset, uint8_t kind)
{
	uint8_t *s = b + 40 + i * 28;

	fx68_put32(s, 0xFFFFFFFFu);
	fx68_put32(s + 8, total);
	fx68_put32(s + 12, total);
	fx68_put32(s + 16, total);
	fx68_put32(s + 20, offset);
	s[24] = kind; s[25] = 1; s[26] = 2;
}

/* The container: architecture m68k, every routine exported by the name of fx68_routines (transition vectors) and the data at A5 + 4 as magic_data, and these
   relocations of the data section (Listing 8-6; sectionC and sectionD are sections 0 and 1, Table 8-4):
     RelocIncrPosition 0x30   0x802F   to the first vector
     RelocTVector8 16         0x460F   the sixteen vectors, {+ code base, + data base}
   flags: FX68_APP makes main and init the first two vectors, FX68_LIBRARY leaves both out, FX68_IMPORT adds the library and
   FX68_TERM gives the application a term routine.
   Returns the length, 0 if cap is too small. */
static size_t fx68_build(uint8_t *b, size_t cap, unsigned flags)
{
	static const char empty[] = "EmptyLib\0", other[] = "OtherLib\0other_routine\0";
	uint32_t nsym = (flags & FX68_IMPORT) ? 1 : 0, nlib = nsym + ((flags & FX68_EMPTY_FIRST) ? 1 : 0), code_len = 0, i, names_len = 0;
	uint32_t lead = nsym ? (uint32_t)sizeof other + ((flags & FX68_EMPTY_FIRST) ? (uint32_t)sizeof empty - 1 : 0) : 0;
	uint32_t offsets[FX68_COUNT], name_at[FX68_COUNT + 1];
	uint32_t code_at, data_at, loader_at, sym_at, rh_at, reloc_at, strings_at, strings_len, hash_at, keys_at, exports_at;
	uint32_t loader_len;
	uint8_t *l, *d;

	for (i = 0; i < FX68_COUNT; i++) {
		offsets[i] = code_len;
		code_len += 2 * fx68_routines[i].count;
		name_at[i] = names_len + lead;
		names_len += (uint32_t)strlen(fx68_routines[i].name) + 1;
	}
	name_at[FX68_COUNT] = names_len + lead;  /* the data export */
	names_len += (uint32_t)sizeof fx68_data_export;
	code_at = 128;
	data_at = code_at + code_len;
	loader_at = data_at + FX68_DATA_LEN;
	sym_at = 56 + 24 * nlib;
	rh_at = sym_at + 4 * nsym;
	reloc_at = rh_at + 12;
	strings_at = reloc_at + 4;
	strings_len = (lead + names_len + 3u) & ~3u;
	hash_at = strings_at + strings_len;
	keys_at = hash_at + 4;
	exports_at = keys_at + 4 * (FX68_COUNT + 1);
	loader_len = exports_at + 10 * (FX68_COUNT + 1);
	if (loader_at + loader_len > cap)
		return 0;
	memset(b, 0, loader_at + loader_len);
	memcpy(b, "Joy!peffm68k", 12);
	fx68_put32(b + 12, 1);
	fx68_put16(b + 32, 3); fx68_put16(b + 34, 2);
	fx68_section(b, 0, code_len, code_at, 0);
	fx68_section(b, 1, FX68_DATA_LEN, data_at, 1);
	fx68_section(b, 2, 0, loader_at, 4);
	fx68_put32(b + 40 + 2 * 28 + 16, loader_len);  /* the loader is all packed size: it is never instantiated */
	d = b + data_at;
	fx68_put32(d + FX68_MAGIC_AT, FX68_MAGIC);
	for (i = 0; i < FX68_COUNT; i++) {
		unsigned w;

		for (w = 0; w < fx68_routines[i].count; w++)
			fx68_put16(b + code_at + offsets[i] + 2 * w, fx68_routines[i].words[w]);
		fx68_put32(d + FX68_V(i), offsets[i]);
		fx68_put32(d + FX68_V(i) + 4, FX68_A5_OFF);
	}
	l = b + loader_at;
	if (flags & FX68_LIBRARY) {
		fx68_put32(l, 0xFFFFFFFFu);
		fx68_put32(l + 8, 0xFFFFFFFFu);
	} else {
		fx68_put32(l, 1); fx68_put32(l + 4, FX68_V(FX68_MAIN));
		fx68_put32(l + 8, 1); fx68_put32(l + 12, FX68_V(FX68_INIT));
	}
	if (flags & FX68_TERM) {
		fx68_put32(l + 16, 1); fx68_put32(l + 20, FX68_V(FX68_TERMINATE));
	} else {
		fx68_put32(l + 16, 0xFFFFFFFFu);  /* no term */
	}
	fx68_put32(l + 24, nlib); fx68_put32(l + 28, nsym);
	fx68_put32(l + 32, 1); fx68_put32(l + 36, reloc_at);
	fx68_put32(l + 40, strings_at);
	fx68_put32(l + 44, hash_at);
	fx68_put32(l + 48, 0);                  /* one hash slot, which holds every export */
	fx68_put32(l + 52, FX68_COUNT + 1);
	if (nsym) {
		uint32_t lib = 56 + 24 * (nlib - 1), names = nlib - 1 ? (uint32_t)sizeof empty - 1 : 0;  /* the library that imports */

		if (nlib > 1)
			memcpy(l + strings_at, empty, sizeof empty - 1);  /* library 0, with no symbols (its name is at 0) */
		fx68_put32(l + lib, names);                        /* the library's name */
		fx68_put32(l + lib + 12, 1);                       /* one symbol, the first */
		fx68_put32(l + sym_at, (2u << 24) | (names + 9u)); /* a transition vector, named after the library's name */
		memcpy(l + strings_at + names, other, sizeof other);
	}
	fx68_put16(l + rh_at, 1); fx68_put32(l + rh_at + 4, 2);
	fx68_put16(l + reloc_at, 0x802F);
	fx68_put16(l + reloc_at + 2, 0x4600 | (FX68_COUNT - 1));
	fx68_put32(l + hash_at, (FX68_COUNT + 1) << 18);
	for (i = 0; i < FX68_COUNT; i++) {
		const char *name = fx68_routines[i].name;

		memcpy(l + strings_at + name_at[i], name, strlen(name));
		fx68_put32(l + keys_at + 4 * i, pef_hash_word(name, (uint16_t)strlen(name)));
		fx68_put32(l + exports_at + 10 * i, ((uint32_t)PEF_SYMBOL_TVECT << 24) | name_at[i]);
		fx68_put32(l + exports_at + 10 * i + 4, FX68_V(i));
		fx68_put16(l + exports_at + 10 * i + 8, 1);
	}
	/* the last export is data (symbol class 1), the long at A5 + 4: a lookup of transition vectors must not return it */
	memcpy(l + strings_at + name_at[FX68_COUNT], fx68_data_export, sizeof fx68_data_export);
	fx68_put32(l + keys_at + 4 * FX68_COUNT, pef_hash_word(fx68_data_export, (uint16_t)(sizeof fx68_data_export - 1)));
	fx68_put32(l + exports_at + 10 * FX68_COUNT, ((uint32_t)PEF_SYMBOL_DATA << 24) | name_at[FX68_COUNT]);
	fx68_put32(l + exports_at + 10 * FX68_COUNT + 4, FX68_MAGIC_AT);
	fx68_put16(l + exports_at + 10 * FX68_COUNT + 8, 1);
	return loader_at + loader_len;
}

#endif
