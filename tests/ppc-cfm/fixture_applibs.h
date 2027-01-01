/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* A program with import libraries of its own, byte by byte from "Mac OS Runtime Architectures" (chapter 1: 'cfrg' 0 and the
   search for import libraries; chapter 8: PEF). The files, in one folder:
     app            imports AppLibA (built against version 3, oldest implementation 2), a weak AppLibNone and StdCLib
     liba.shlb      AppLibA, current 3, oldest definition 1: imports AppLibB; aval() is bval() plus the data export bdata of it
     libx.shlb      AppLibA too, current 9, oldest definition 5: not compatible with the app; its aval() is another value
     libb.shlb      AppLibB: bval() is 40 and *adata of AppLibA minus *adata, bdata is 2; it imports AppLibA, which imports it,
                    and says with initBefore that AppLibA is initialized first
     libs/libc.shlb AppLibC, in the folder that the app's 'cfrg' 0 names through 'alis' 128
     load           imports CodeFragmentMgr and StdCLib, and loads AppLibB by name (GetSharedLibrary, FindSymbol)
   each library with its 'cfrg' 0 in <name>.rsrc (cfm_resfork.h); the Finder type 'shlb' is for the check script to set.
   Every initialization routine writes the library's letter, every termination routine the small one. app writes "M" in its
   initialization, then the byte aval() returns ('*'), the byte cchar() returns ('k') and "W" when the weak import is 0:
   "ABCM*kWcba". load writes what bval() returns ('(') after the libraries' "AB": "AB(". */
#ifndef FIXTURE_APPLIBS_H
#define FIXTURE_APPLIBS_H

#include <sys/stat.h>

#include "fixture.h"

struct fxa_import {
	const char *library;
	uint32_t old_imp, current;
	int weak;
	const char *symbol;
	uint8_t symbol_class;  /* 1 data, 2 transition vector */
	int init_before;
};

struct fxa_export {
	const char *name;
	uint8_t symbol_class;
	uint32_t value;        /* offset in the data section */
};

/* A container: the data section starts with nvectors transition vectors (code offsets in vector), then one slot per import
   (a library of its own each), then extra bytes from data_at_extra. main, init and term are vector indexes or -1. */
struct fxa_spec {
	const struct fx_asm *code;
	const uint32_t *vector;
	unsigned nvectors;
	int main, init, term;
	const struct fxa_import *imports;
	unsigned nimports;
	const struct fxa_export *exports;
	unsigned nexports;
	uint32_t data_len;
	const uint8_t *data;   /* data_len bytes; the vectors and slots are filled in here */
};

/* the hash word of an export's name (Listing 8-19 and Table 8-7: length, then the hash of the characters) */
static uint32_t fxa_hash(const char *s)
{
	int32_t h = 0;
	size_t n = strlen(s), i;

	for (i = 0; i < n; i++)
		h = (int32_t)(((uint32_t)h << 1) - (uint32_t)(h >> 16)) ^ (uint8_t)s[i];
	return (uint32_t)n << 16 | (uint16_t)(h ^ (h >> 16));
}

static size_t fxa_build(uint8_t *b, size_t cap, const struct fxa_spec *p)
{
	uint32_t code_len = (4 * p->code->n + 15) & ~15u, data_len = (p->data_len + 15) & ~15u;
	uint32_t data_at = FX_CODE_AT + code_len, loader_at = data_at + data_len;
	uint32_t libs = p->nimports, syms = p->nimports, relocs = 1 + p->nimports;
	uint32_t rh_at = 56 + 24 * libs + 4 * syms, reloc_at = rh_at + 12, strings_at = reloc_at + ((2 * relocs + 3) & ~3u);
	uint32_t names = 0, hash_at, keys_at, exports_at, loader_len;
	uint8_t *ld, *d;
	unsigned i;

	if (loader_at + 1024 > cap)
		return 0;
	memset(b, 0, cap);
	memcpy(b, "Joy!peffpwpc", 12);
	fx_put32(b + 12, 1);
	fx_put16(b + 32, 3);
	fx_put16(b + 34, 2);
	for (i = 0; i < p->code->n; i++)
		fx_put32(b + FX_CODE_AT + 4 * i, p->code->w[i]);
	d = b + data_at;
	memcpy(d, p->data, p->data_len);
	for (i = 0; i < p->nvectors; i++) {
		fx_put32(d + 8 * i, p->vector[i]);
		fx_put32(d + 8 * i + 4, 0);
	}
	ld = b + loader_at;
	fx_put32(ld, p->main < 0 ? (uint32_t)-1 : 1u);
	fx_put32(ld + 4, p->main < 0 ? 0 : 8u * (uint32_t)p->main);
	fx_put32(ld + 8, p->init < 0 ? (uint32_t)-1 : 1u);
	fx_put32(ld + 12, p->init < 0 ? 0 : 8u * (uint32_t)p->init);
	fx_put32(ld + 16, p->term < 0 ? (uint32_t)-1 : 1u);
	fx_put32(ld + 20, p->term < 0 ? 0 : 8u * (uint32_t)p->term);
	fx_put32(ld + 24, libs);
	fx_put32(ld + 28, syms);
	fx_put32(ld + 32, 1);
	fx_put32(ld + 36, reloc_at);
	fx_put32(ld + 40, strings_at);
	for (i = 0; i < p->nimports; i++) {
		const struct fxa_import *m = &p->imports[i];
		uint8_t *l = ld + 56 + 24 * i;

		fx_put32(l, names);
		memcpy(ld + strings_at + names, m->library, strlen(m->library) + 1);
		names += (uint32_t)strlen(m->library) + 1;
		fx_put32(l + 4, m->old_imp);
		fx_put32(l + 8, m->current);
		fx_put32(l + 12, 1);
		fx_put32(l + 16, i);
		l[20] = (uint8_t)((m->weak ? 0x40 : 0) | (m->init_before ? 0x80 : 0));
		fx_put32(ld + 56 + 24 * libs + 4 * i, (uint32_t)((m->weak ? 0x80 : 0) | m->symbol_class) << 24 | names);
		memcpy(ld + strings_at + names, m->symbol, strlen(m->symbol) + 1);
		names += (uint32_t)strlen(m->symbol) + 1;
	}
	fx_put16(ld + rh_at, 1);
	fx_put32(ld + rh_at + 4, relocs);
	fx_put16(ld + reloc_at, (uint16_t)(0x4600 | (p->nvectors - 1)));  /* RelocTVector8 */
	for (i = 0; i < p->nimports; i++)
		fx_put16(ld + reloc_at + 2 + 2 * i, (uint16_t)(0x6000 + i));       /* RelocSmByImport */
	/* the export hash table: one slot that holds every export */
	for (i = 0; i < p->nexports; i++)
		names += (uint32_t)strlen(p->exports[i].name);
	hash_at = strings_at + ((names + 3) & ~3u);
	keys_at = hash_at + 4;
	exports_at = keys_at + 4 * p->nexports;
	loader_len = exports_at + 10 * p->nexports;
	for (i = p->nexports; i-- > 0; )
		names -= (uint32_t)strlen(p->exports[i].name);
	fx_put32(ld + 44, hash_at);
	fx_put32(ld + 48, 0);
	fx_put32(ld + 52, p->nexports);
	fx_put32(ld + hash_at, p->nexports << 18);
	for (i = 0; i < p->nexports; i++) {
		const struct fxa_export *e = &p->exports[i];

		memcpy(ld + strings_at + names, e->name, strlen(e->name));
		fx_put32(ld + keys_at + 4 * i, fxa_hash(e->name));
		fx_put32(ld + exports_at + 10 * i, (uint32_t)e->symbol_class << 24 | names);
		fx_put32(ld + exports_at + 10 * i + 4, e->value);
		fx_put16(ld + exports_at + 10 * i + 8, 1);
		names += (uint32_t)strlen(e->name);
	}
	fx_section(b, 0, code_len, code_len, FX_CODE_AT, 0, 1);
	fx_section(b, 1, data_len, data_len, data_at, 1, 1);
	fx_section(b, 2, 0, loader_len, loader_at, 4, 0);
	return loader_at + loader_len;
}

/* mflr r0; stw r0,8(r1); stwu r1,-64(r1) */
static void fxa_enter(struct fx_asm *a)
{
	fx_emit(a, FX_MFLR_R0);
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(a, fx_d(FX_OP_STWU, 1, 1, -64));
}

static void fxa_leave(struct fx_asm *a)
{
	fx_emit(a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(a, FX_MTLR_R0);
	fx_emit(a, FX_BLR);
}

/* a call of the import in the slot, after which the TOC is the caller's again */
static void fxa_call(struct fx_asm *a, unsigned slot)
{
	fx_call(a, slot);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

/* write(1, data + at, 1) */
static void fxa_write(struct fx_asm *a, unsigned at, unsigned slot)
{
	fx_emit(a, fx_d(FX_OP_ADDI, 3, 0, 1));
	fx_emit(a, fx_d(FX_OP_ADDI, 4, 2, (int)at));
	fx_emit(a, fx_d(FX_OP_ADDI, 5, 0, 1));
	fxa_call(a, slot);
}

/* a routine that writes data[at] and returns 0; returns its offset in the code */
static uint32_t fxa_say(struct fx_asm *a, unsigned at, unsigned write_slot)
{
	uint32_t start = 4 * a->n;

	fxa_enter(a);
	fxa_write(a, at, write_slot);
	fx_emit(a, fx_d(FX_OP_ADDI, 3, 0, 0));
	fxa_leave(a);
	return start;
}

static int fxa_file(const char *dir, const char *name, const uint8_t *bytes, size_t n)
{
	char path[1024];
	FILE *f;

	if (n == 0 || snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path || (f = fopen(path, "wb")) == NULL)
		return 0;
	if (fwrite(bytes, 1, n, f) != n) {
		fclose(f);
		return 0;
	}
	return fclose(f) == 0;
}

/* <name>.rsrc: 'cfrg' 0 with one member for the whole data fork, and with alias_folder an 'alis' 128 that the member
   names as the application's library folder (More Macintosh Toolbox, "Resource File Format"; the version 2 alias record with
   the levels up from the file it is made relative to and down to the target) */
static int fxa_fork(const char *dir, const char *name, const char *member, uint32_t current, uint32_t old_def, size_t length,
	const char *alias_folder)
{
	enum { DATA_AT = 256, CFRG_LEN = 32 + 64, ALIS_LEN = 154 };
	uint8_t b[1024] = {0}, *data = b + DATA_AT, *cfrg = data + 4, *m = cfrg + 32, *map, *types;
	uint32_t ntypes = alias_folder != NULL ? 2 : 1, data_len = 4 + CFRG_LEN + (alias_folder != NULL ? 4 + ALIS_LEN : 0);
	uint32_t map_len = 28 + 2 + 8 * ntypes + 12 * ntypes, refs = 2 + 8 * ntypes;
	char file[256];

	fx_put32(data, CFRG_LEN);
	fx_put16(cfrg + 10, 1);
	fx_put16(cfrg + 30, 1);
	memcpy(m, "pwpc", 4);
	fx_put32(m + 8, current);
	fx_put32(m + 12, old_def);
	fx_put16(m + 20, alias_folder != NULL ? 128 : 0);
	m[22] = alias_folder != NULL ? 1 : 0;   /* the application, or an import library */
	m[23] = 1;                              /* in the data fork */
	fx_put32(m + 28, (uint32_t)length);
	fx_put16(m + 40, 64);
	m[42] = (uint8_t)strlen(member);
	memcpy(m + 43, member, strlen(member));
	if (alias_folder != NULL) {
		uint8_t *alias = data + 4 + CFRG_LEN + 4;

		fx_put32(alias - 4, ALIS_LEN);
		fx_put16(alias + 4, ALIS_LEN);
		fx_put16(alias + 6, 2);
		alias[50] = (uint8_t)strlen(alias_folder);
		memcpy(alias + 51, alias_folder, strlen(alias_folder));
		fx_put16(alias + 130, 1);           /* up from the application to its folder */
		fx_put16(alias + 132, 1);           /* and down to the target */
		fx_put16(alias + 150, 0xFFFF);      /* the end of the record's tags */
	}
	map = data + data_len;
	types = map + 28;
	fx_put32(b, DATA_AT);
	fx_put32(b + 4, DATA_AT + data_len);
	fx_put32(b + 8, data_len);
	fx_put32(b + 12, map_len);
	memcpy(map, b, 16);
	fx_put16(map + 24, 28);
	fx_put16(map + 26, (uint16_t)map_len);
	fx_put16(types, (uint16_t)(ntypes - 1));
	memcpy(types + 2, "cfrg", 4);
	fx_put16(types + 8, (uint16_t)refs);
	fx_put16(types + refs + 2, 0xFFFF);     /* ID 0, no name, data at 0 */
	if (alias_folder != NULL) {
		memcpy(types + 10, "alis", 4);
		fx_put16(types + 16, (uint16_t)(refs + 12));
		fx_put16(types + refs + 12, 128);
		fx_put16(types + refs + 14, 0xFFFF);
		fx_put32(types + refs + 16, 4 + CFRG_LEN);
	}
	snprintf(file, sizeof file, "%s.rsrc", name);
	return fxa_file(dir, file, b, DATA_AT + data_len + map_len);
}

/* AppLibB: init "B", term "b", bval() = *adata + 35 (of AppLibA, which is 5), bdata = 2 */
static int fxa_libb(const char *dir)
{
	static const struct fxa_import imports[] = { { "StdCLib", 0, 0, 0, "write", 2, 0 }, { "AppLibA", 0, 0, 0, "adata", 1, 1 } };
	static const struct fxa_export exports[] = { { "bval", 2, 0 }, { "bdata", 1, 40 } };
	enum { WRITE = 24, ADATA = 28, DATA = 40, UPPER = 44, LOWER = 45 };
	uint8_t data[48] = {0}, out[4096];
	struct fx_asm a;
	uint32_t vector[3];
	struct fxa_spec p = { &a, vector, 3, -1, 1, 2, imports, 2, exports, 2, sizeof data, data };
	size_t n;

	memset(&a, 0, sizeof a);
	vector[0] = 0;
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, ADATA));
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 3, 0));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 3, 35));
	fx_emit(&a, FX_BLR);
	vector[1] = fxa_say(&a, UPPER, WRITE);
	vector[2] = fxa_say(&a, LOWER, WRITE);
	fx_put32(data + DATA, 2);
	data[UPPER] = 'B';
	data[LOWER] = 'b';
	n = fxa_build(out, sizeof out, &p);
	return fxa_file(dir, "libb.shlb", out, n) && fxa_fork(dir, "libb.shlb", "AppLibB", 1, 1, n, NULL);
}

/* AppLibA: aval() = bval() + *bdata, or the constant of the incompatible copy */
static int fxa_liba(const char *dir, const char *file, uint32_t current, uint32_t old_def, int constant)
{
	static const struct fxa_import imports[] = { { "StdCLib", 0, 0, 0, "write", 2, 0 }, { "AppLibB", 0, 0, 0, "bval", 2, 0 },
		{ "AppLibB", 0, 0, 0, "bdata", 1, 0 } };
	static const struct fxa_export exports[] = { { "aval", 2, 0 }, { "adata", 1, 40 } };
	enum { WRITE = 24, BVAL = 28, BDATA = 32, UPPER = 36, LOWER = 37, ADATA = 40 };
	uint8_t data[44] = {0}, out[4096];
	struct fx_asm a;
	uint32_t vector[3];
	struct fxa_spec p = { &a, vector, 3, -1, 1, 2, imports, 3, exports, 2, sizeof data, data };
	size_t n;

	memset(&a, 0, sizeof a);
	vector[0] = 0;
	if (constant != 0) {
		fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, constant));
		fx_emit(&a, FX_BLR);
	} else {
		fxa_enter(&a);
		fxa_call(&a, BVAL);
		fx_emit(&a, fx_d(FX_OP_LWZ, 4, 2, BDATA));
		fx_emit(&a, fx_d(FX_OP_LWZ, 4, 4, 0));
		fx_emit(&a, fx_x(266, 3, 3, 4));             /* add r3, r3, r4 */
		fxa_leave(&a);
	}
	vector[1] = fxa_say(&a, UPPER, WRITE);
	vector[2] = fxa_say(&a, LOWER, WRITE);
	data[UPPER] = 'A';
	data[LOWER] = 'a';
	fx_put32(data + ADATA, 5);
	n = fxa_build(out, sizeof out, &p);
	return fxa_file(dir, file, out, n) && fxa_fork(dir, file, "AppLibA", current, old_def, n, NULL);
}

/* AppLibC, in the library folder: init "C", term "c", cchar() = 'k' */
static int fxa_libc(const char *dir)
{
	static const struct fxa_import imports[] = { { "StdCLib", 0, 0, 0, "write", 2, 0 } };
	static const struct fxa_export exports[] = { { "cchar", 2, 0 } };
	enum { WRITE = 24, UPPER = 28, LOWER = 29 };
	uint8_t data[32] = {0}, out[4096];
	struct fx_asm a;
	uint32_t vector[3];
	struct fxa_spec p = { &a, vector, 3, -1, 1, 2, imports, 1, exports, 1, sizeof data, data };
	size_t n;

	memset(&a, 0, sizeof a);
	vector[0] = 0;
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 'k'));
	fx_emit(&a, FX_BLR);
	vector[1] = fxa_say(&a, UPPER, WRITE);
	vector[2] = fxa_say(&a, LOWER, WRITE);
	data[UPPER] = 'C';
	data[LOWER] = 'c';
	n = fxa_build(out, sizeof out, &p);
	return fxa_file(dir, "libc.shlb", out, n) && fxa_fork(dir, "libc.shlb", "AppLibC", 1, 1, n, NULL);
}

static int fxa_app(const char *dir)
{
	static const struct fxa_import imports[] = { { "StdCLib", 0, 0, 0, "write", 2, 0 }, { "AppLibA", 2, 3, 0, "aval", 2, 0 },
		{ "AppLibNone", 0, 0, 1, "nothing", 2, 0 }, { "AppLibC", 0, 0, 0, "cchar", 2, 0 } };
	enum { WRITE = 16, AVAL = 20, NONE = 24, CCHAR = 28, RESULT = 32, WEAK = 33, INIT = 34 };
	uint8_t data[40] = {0}, out[4096];
	struct fx_asm a;
	uint32_t vector[2];
	struct fxa_spec p = { &a, vector, 2, 0, 1, -1, imports, 4, NULL, 0, sizeof data, data };

	memset(&a, 0, sizeof a);
	vector[0] = 0;
	fxa_enter(&a);
	fxa_call(&a, AVAL);
	fx_emit(&a, fx_d(38, 3, 2, RESULT));                 /* stb r3 */
	fxa_write(&a, RESULT, WRITE);
	fxa_call(&a, CCHAR);
	fx_emit(&a, fx_d(38, 3, 2, RESULT));
	fxa_write(&a, RESULT, WRITE);
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 2, NONE));
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 4, 0));
	fx_emit(&a, 0x4182000C);                             /* beq .+12 */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 0, 'X'));
	fx_emit(&a, fx_d(38, 4, 2, WEAK));
	fxa_write(&a, WEAK, WRITE);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 0));
	fxa_leave(&a);
	vector[1] = fxa_say(&a, INIT, WRITE);
	data[WEAK] = 'W';
	data[INIT] = 'M';
	{
		size_t n = fxa_build(out, sizeof out, &p);

		return fxa_file(dir, "app", out, n) && fxa_fork(dir, "app", "app", 0, 0, n, "libs");
	}
}

/* GetSharedLibrary("AppLibB", 'pwpc', kReferenceCFrag, &connection, &main, message), FindSymbol(connection, "bval",
   &address, &class), a call of it, and its result written as a byte; '?' when either call fails */
static int fxa_load(const char *dir)
{
	static const struct fxa_import imports[] = { { "StdCLib", 0, 0, 0, "write", 2, 0 },
		{ "CodeFragmentMgr", 0, 0, 0, "GetSharedLibrary", 2, 0 }, { "CodeFragmentMgr", 0, 0, 0, "FindSymbol", 2, 0 } };
	enum { WRITE = 8, GET = 12, FIND = 16, CONNECTION = 20, MAIN = 24, ADDRESS = 28, CLASS = 32, RESULT = 36, NAME = 40,
		SYMBOL = 48, MESSAGE = 56, LEN = 56 + 256 };
	uint8_t data[LEN] = {0}, out[4096];
	struct fx_asm a;
	uint32_t vector[1];
	struct fxa_spec p = { &a, vector, 1, 0, -1, -1, imports, 3, NULL, 0, sizeof data, data };

	memset(&a, 0, sizeof a);
	vector[0] = 0;
	fxa_enter(&a);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, NAME));
	fx_emit(&a, fx_d(15, 4, 0, 0x7077));                 /* lis r4, 'pw' */
	fx_emit(&a, fx_d(24, 4, 4, 0x7063));                 /* ori r4, r4, 'pc' */
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 0, 1));
	fx_emit(&a, fx_d(FX_OP_ADDI, 6, 2, CONNECTION));
	fx_emit(&a, fx_d(FX_OP_ADDI, 7, 2, MAIN));
	fx_emit(&a, fx_d(FX_OP_ADDI, 8, 2, MESSAGE));
	fxa_call(&a, GET);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, RESULT + 0));
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, CONNECTION));
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, SYMBOL));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, ADDRESS));
	fx_emit(&a, fx_d(FX_OP_ADDI, 6, 2, CLASS));
	fxa_call(&a, FIND);
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 2, ADDRESS));
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 4, 0));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, '?'));
	fx_emit(&a, 0x41820024);                             /* beq past the call: 9 instructions */
	fx_emit(&a, fx_d(FX_OP_STW, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 4, 0));
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 4, 4));
	fx_emit(&a, 0x7C0903A6);                             /* mtctr r0 */
	fx_emit(&a, 0x4E800421);                             /* bctrl */
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, 0x60000000);
	fx_emit(&a, 0x60000000);
	fx_emit(&a, fx_d(38, 3, 2, RESULT));                 /* stb r3 */
	fxa_write(&a, RESULT, WRITE);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 0));
	fxa_leave(&a);
	memcpy(data + NAME, "\007AppLibB", 8);
	memcpy(data + SYMBOL, "\004bval", 5);
	return fxa_file(dir, "load", out, fxa_build(out, sizeof out, &p));
}

/* Writes the files into dir, which it makes; nonzero on success */
static int fx_applibs(const char *dir)
{
	char libs[1024];

	(void)mkdir(dir, 0755);
	if (snprintf(libs, sizeof libs, "%s/libs", dir) >= (int)sizeof libs)
		return 0;
	(void)mkdir(libs, 0755);
	return fxa_libc(libs) && fxa_libb(dir) && fxa_liba(dir, "liba.shlb", 3, 1, 0) && fxa_liba(dir, "libx.shlb", 9, 5, 'x') && fxa_app(dir)
		&& fxa_load(dir);
}

#endif
