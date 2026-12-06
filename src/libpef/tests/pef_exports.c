/* SPDX-License-Identifier: GPL-3.0-only */
/* Builds the export tables of a loader section byte by byte from Figures 8-22 to 8-24 and Listing 8-7
   and checks the hash word, the lookup by name and the accessor by index. The hash words and slots
   below are constants worked out from the algorithm of "The Name to Hash Word Function" and "The Hash
   Word to Hash Index Function", not computed by the code under test. */
#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

#define Z28 "zzzzzzzzzzzzzzzzzzzzzzzzzzzz"
#define ALPHA "abcdefghijklmnopqrstuvwxyz"

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s (line %d)\n", name, __LINE__); failures++; } } while (0)
#define CHECK_STATUS(name, got, want) CHECK(name, (got) == (want))

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static void put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v;
}

/* Hash words. Worked by hand with step(h, c) = ((h << 1) - (h >> 16)) ^ c and result = (length << 16) |
   ((h ^ (h >> 16)) & 0xFFFF):
   "abc": h = 0x61; then (0xC2 ^ 0x62) = 0xA0; then (0x140 ^ 0x63) = 0x123; no bit above 15 is set, so the
   fold adds nothing and the word is 0x00030123. "\xff": h = 0xFF, so 0x000100FF; "\xff\xfe": 0x1FE ^ 0xFE
   = 0x100, so 0x00020100. 27 letters is the shortest run of z's whose word depends on whether the right
   shift of the negative intermediate copies the sign (0x001B7FDE here, 0x001B7FDF with a logical shift),
   and 26 bytes of 0xFF the shortest of those; the checks at 26 and 27 pin G39. */
struct entry {
	const char *name;
	uint32_t word;
	unsigned slot;  /* hash slot for a table of four entries */
	uint8_t class_byte;
	int16_t section;
	uint32_t value;
};

/* GUESS.tsv G41: the key table follows the hash table, the symbol table follows the key table.
   Grouped by slot, as Figure 8-22 stores them: slot 0, 1, 2, 3 in that order. */
static const struct entry E[] = {
	{ "ab", 0x000200A0, 0, PEF_SYMBOL_CODE, 0, 0x10 },
	{ ALPHA, 0x001A02D0, 0, PEF_SYMBOL_TVECT, 0, 0x20 },
	{ "a", 0x00010061, 1, PEF_SYMBOL_CODE, 0, 0x00 },
	{ "aag", 0x00030121, 1, PEF_SYMBOL_DATA, 1, 0x08 },
	{ "aba", 0x00030121, 1, PEF_SYMBOL_DATA, 1, 0x0C },
	{ "ReExported", 0x000AF79E, 1, PEF_SYMBOL_CODE, PEF_EXPORT_SECTION_REEXPORT, 1 },
	{ "gCounter", 0x00082BE8, 2, PEF_SYMBOL_DATA, 1, 0x20 },
	{ "abc", 0x00030123, 3, PEF_SYMBOL_CODE, 0, 0x30 },
	{ Z28, 0x001C8FC3, 3, PEF_SYMBOL_TOC, 1, 0x40 },
	{ "kAbsolute", 0x000959A9, 3, PEF_SYMBOL_DATA, PEF_EXPORT_SECTION_ABSOLUTE, 0x12345678 },
};
#define NE ((uint32_t)(sizeof E / sizeof E[0]))
#define POWER 2
#define BUCKETS 4
#define SYMBOLS_IMPORTED 2

/* The 56-byte header, then room for the two imported symbols of the container test (empty library table);
   the string table follows. */
#define STR_AT (PEF_LOADER_HEADER_SIZE + SYMBOLS_IMPORTED * PEF_IMPORTED_SYMBOL_SIZE)

struct fx {
	uint8_t b[1024];
	struct pef_loader l;
	uint32_t name_at[NE];
	uint32_t hash_at, keys_at, syms_at, end;
};

/* The strings are packed with no NUL between them: exported names do not need one. */
static void build(struct fx *f)
{
	uint32_t i, off = STR_AT, first = 0;
	unsigned slot;

	memset(f, 0, sizeof *f);
	for (i = 0; i < NE; i++) {
		size_t n = strlen(E[i].name);

		f->name_at[i] = off - STR_AT;
		memcpy(f->b + off, E[i].name, n);
		off += (uint32_t)n;
	}
	off++;  /* one NUL after the names, so the imports of the container test have a terminated name */
	f->hash_at = (off + 3) & ~3u;
	f->keys_at = f->hash_at + BUCKETS * PEF_EXPORT_HASH_ENTRY_SIZE;
	f->syms_at = f->keys_at + NE * PEF_EXPORT_KEY_SIZE;
	f->end = f->syms_at + NE * PEF_EXPORTED_SYMBOL_SIZE;

	for (slot = 0; slot < BUCKETS; slot++) {
		uint32_t count = 0;

		for (i = 0; i < NE; i++)
			count += E[i].slot == slot;
		/* Figure 8-23: 14 bits of chain count, then 18 bits of first index */
		put32(f->b + f->hash_at + slot * PEF_EXPORT_HASH_ENTRY_SIZE, (count << 18) | first);
		first += count;
	}
	for (i = 0; i < NE; i++) {
		uint8_t *s = f->b + f->syms_at + i * PEF_EXPORTED_SYMBOL_SIZE;

		put32(f->b + f->keys_at + i * PEF_EXPORT_KEY_SIZE, E[i].word);
		put32(s, ((uint32_t)E[i].class_byte << 24) | f->name_at[i]);
		put32(s + 4, E[i].value);
		put16(s + 8, (uint16_t)E[i].section);
	}

	f->l.buf = f->b;
	f->l.len = f->end;
	f->l.symbol_count = SYMBOLS_IMPORTED;
	f->l.strings_offset = STR_AT;
	f->l.strings_end = f->hash_at;
	f->l.export_hash_offset = f->hash_at;
	f->l.export_hash_power = POWER;
	f->l.exported_symbol_count = NE;
}

static uint8_t *hash_entry(struct fx *f, unsigned slot)
{
	return f->b + f->hash_at + slot * PEF_EXPORT_HASH_ENTRY_SIZE;
}

static uint8_t *sym_entry(struct fx *f, uint32_t i)
{
	return f->b + f->syms_at + i * PEF_EXPORTED_SYMBOL_SIZE;
}

/* GUESS.tsv G39 (the arithmetic shift) and G40 (NUL and length) */
static void test_hash_word(void)
{
	char run[27];

	CHECK("hash of empty name", pef_hash_word("", 0) == 0);
	CHECK("hash a", pef_hash_word("a", 1) == 0x00010061);
	CHECK("hash ab", pef_hash_word("ab", 2) == 0x000200A0);
	CHECK("hash abc", pef_hash_word("abc", 3) == 0x00030123);
	CHECK("hash abcd", pef_hash_word("abcd", 4) == 0x00040222);
	CHECK("hash zz", pef_hash_word("zz", 2) == 0x0002008E);
	CHECK("hash of 26 letters", pef_hash_word(ALPHA, 26) == 0x001A02D0);
	CHECK("hash of 28 z, arithmetic shift", pef_hash_word(Z28, 28) == 0x001C8FC3);
	CHECK("two names, one word (aag)", pef_hash_word("aag", 3) == 0x00030121);
	CHECK("two names, one word (aba)", pef_hash_word("aba", 3) == 0x00030121);
	CHECK("NUL ends the name", pef_hash_word("ab\0cd", 5) == 0x000200A0);
	CHECK("len ends the name", pef_hash_word("abc", 2) == 0x000200A0);
	CHECK("hash of a byte above 0x7F", pef_hash_word("\xff", 1) == 0x000100FF);
	CHECK("hash of two bytes above 0x7F", pef_hash_word("\xff\xfe", 2) == 0x00020100);
	memset(run, 'z', sizeof run);
	CHECK("26 z's, sign copy not yet visible", pef_hash_word(run, 26) == 0x001ACBD3);
	CHECK("27 z's, sign copied", pef_hash_word(run, 27) == 0x001B7FDE);
	memset(run, 0xFF, sizeof run);
	CHECK("25 bytes of 0xFF", pef_hash_word(run, 25) == 0x00194A97);
	CHECK("26 bytes of 0xFF, sign copied", pef_hash_word(run, 26) == 0x001A4FD4);
}

static void test_hash_index(void)
{
	/* 0x00010061 ^ (0x00010061 >> 2 = 0x00004018) = 0x00014079; the low two bits are 01 */
	CHECK("index of a, 4 slots", pef_hash_index(0x00010061, 2) == 1);
	CHECK("index of ab, 4 slots", pef_hash_index(0x000200A0, 2) == 0);
	CHECK("index of abc, 4 slots", pef_hash_index(0x00030123, 2) == 3);
	CHECK("index of gCounter, 4 slots", pef_hash_index(0x00082BE8, 2) == 2);
	CHECK("index, 1 slot", pef_hash_index(0x00030123, 0) == 0);
	CHECK("index of a, 8 slots", pef_hash_index(0x00010061, 3) == 5);
	CHECK("index of ab, 8 slots", pef_hash_index(0x000200A0, 3) == 4);
	CHECK("index of abc, 8 slots", pef_hash_index(0x00030123, 3) == 7);
}

static void check_export(const char *label, const struct pef_export *e, uint32_t i)
{
	char msg[96];

	snprintf(msg, sizeof msg, "%s: name length", label);
	CHECK(msg, e->name_len == strlen(E[i].name));
	snprintf(msg, sizeof msg, "%s: name", label);
	CHECK(msg, e->name_len == strlen(E[i].name) && memcmp(e->name, E[i].name, e->name_len) == 0);
	snprintf(msg, sizeof msg, "%s: class", label);
	CHECK(msg, e->symbol_class == E[i].class_byte);
	snprintf(msg, sizeof msg, "%s: value", label);
	CHECK(msg, e->value == E[i].value);
	snprintf(msg, sizeof msg, "%s: kind", label);
	if (E[i].section == PEF_EXPORT_SECTION_ABSOLUTE)
		CHECK(msg, e->kind == PEF_EXPORT_ABSOLUTE && e->section == PEF_EXPORT_SECTION_ABSOLUTE);
	else if (E[i].section == PEF_EXPORT_SECTION_REEXPORT)
		CHECK(msg, e->kind == PEF_EXPORT_REEXPORT && e->section == PEF_EXPORT_SECTION_REEXPORT);
	else
		CHECK(msg, e->kind == PEF_EXPORT_IN_SECTION && e->section == E[i].section);
}

static void test_valid_tables(void)
{
	struct fx f;
	uint32_t i;
	struct pef_export e;

	build(&f);
	CHECK_STATUS("check of the fixture", pef_exports_check(&f.l), PEF_OK);
	for (i = 0; i < NE; i++) {
		memset(&e, 0xAA, sizeof e);
		CHECK_STATUS("find by name", pef_find_export(&f.l, E[i].name, strlen(E[i].name), &e), PEF_OK);
		check_export(E[i].name, &e, i);
		memset(&e, 0xAA, sizeof e);
		CHECK_STATUS("symbol by index", pef_export_symbol(&f.l, i, &e), PEF_OK);
		check_export(E[i].name, &e, i);
	}
	CHECK_STATUS("index past the count", pef_export_symbol(&f.l, NE, &e), PEF_ERR_BAD_INDEX);
	CHECK_STATUS("index far past the count", pef_export_symbol(&f.l, 0xFFFFFFFFu, &e), PEF_ERR_BAD_INDEX);
}

static void test_misses_and_collisions(void)
{
	static char big[70000];
	struct fx f;
	struct pef_export e;

	build(&f);
	/* "ab" is a prefix of the 26 letters, "abc" a prefix of both: the length is part of the key */
	CHECK_STATUS("prefix of an export", pef_find_export(&f.l, ALPHA, 25, &e), PEF_ERR_NOT_FOUND);
	CHECK_STATUS("export plus a letter", pef_find_export(&f.l, ALPHA "x", 27, &e), PEF_ERR_NOT_FOUND);
	CHECK_STATUS("abcd, slot 2", pef_find_export(&f.l, "abcd", 4, &e), PEF_ERR_NOT_FOUND);
	CHECK_STATUS("empty name", pef_find_export(&f.l, "", 0, &e), PEF_ERR_NOT_FOUND);
	CHECK_STATUS("b", pef_find_export(&f.l, "b", 1, &e), PEF_ERR_NOT_FOUND);
	CHECK_STATUS("aa, the first two letters of aag", pef_find_export(&f.l, "aag", 2, &e), PEF_ERR_NOT_FOUND);
	CHECK_STATUS("case matters", pef_find_export(&f.l, "AB", 2, &e), PEF_ERR_NOT_FOUND);
	/* "acc" has the hash word of "aag" and "aba" but is not exported */
	CHECK("acc collides with aag", pef_hash_word("acc", 3) == 0x00030121);
	CHECK_STATUS("same word, other text", pef_find_export(&f.l, "acc", 3, &e), PEF_ERR_NOT_FOUND);
	/* two names with one word: both are found, each with its own symbol */
	CHECK_STATUS("first of a colliding pair", pef_find_export(&f.l, "aag", 3, &e), PEF_OK);
	CHECK("aag value", e.value == 0x08);
	CHECK_STATUS("second of a colliding pair", pef_find_export(&f.l, "aba", 3, &e), PEF_OK);
	CHECK("aba value", e.value == 0x0C);
	/* the same chain holds a re-export after the pair */
	CHECK_STATUS("fourth in a chain", pef_find_export(&f.l, "ReExported", 10, &e), PEF_OK);
	CHECK("ReExported is an import index", e.kind == PEF_EXPORT_REEXPORT && e.value == 1);
	/* a NUL ends the name, and name_len limits it */
	CHECK_STATUS("NUL-terminated lookup", pef_find_export(&f.l, "aag\0junk", 8, &e), PEF_OK);
	CHECK("NUL-terminated lookup finds aag", e.value == 0x08);
	CHECK_STATUS("name_len shorter than the string", pef_find_export(&f.l, "abcd", 3, &e), PEF_OK);
	CHECK("abc found by length", e.value == 0x30);
	/* a name longer than the 16-bit length field cannot be exported */
	memset(big, 'z', sizeof big);
	CHECK_STATUS("name of 65536 bytes", pef_find_export(&f.l, big, 65536, &e), PEF_ERR_NOT_FOUND);
	CHECK_STATUS("name of 65537 bytes", pef_find_export(&f.l, big, 65537, &e), PEF_ERR_NOT_FOUND);
	/* 65564 = 65536 + 28 would hash as the 28 z's of an export if the length were truncated */
	CHECK_STATUS("name of 65564 bytes", pef_find_export(&f.l, big, 65564, &e), PEF_ERR_NOT_FOUND);
	CHECK_STATUS("the 28 z's", pef_find_export(&f.l, big, 28, &e), PEF_OK);
	CHECK_STATUS("no limit but the NUL", pef_find_export(&f.l, "a", (size_t)-1, &e), PEF_OK);
}

/* GUESS.tsv G42: with no exports nothing is read. Offset 0 (the recommended value) makes the hash table
   overlap the loader header, whose first word is mainSection: -1, 0 and 1 must not matter. */
static void test_no_exports(void)
{
	static const uint32_t main_section[] = { 0xFFFFFFFFu, 0, 1, 0xFFFC0000u };
	uint8_t b[64];
	struct pef_loader l;
	struct pef_export e;
	unsigned i;

	for (i = 0; i < sizeof main_section / sizeof main_section[0]; i++) {
		memset(b, 0, sizeof b);
		put32(b, main_section[i]);
		memset(&l, 0, sizeof l);
		l.buf = b;
		l.len = sizeof b;
		l.strings_offset = 56;
		l.strings_end = sizeof b;
		l.export_hash_offset = 0;
		l.export_hash_power = 0;
		l.exported_symbol_count = 0;
		CHECK_STATUS("no exports, offset 0, checks", pef_exports_check(&l), PEF_OK);
		CHECK_STATUS("no exports, offset 0, lookup", pef_find_export(&l, "a", 1, &e), PEF_ERR_NOT_FOUND);
		CHECK_STATUS("no exports, offset 0, index", pef_export_symbol(&l, 0, &e), PEF_ERR_BAD_INDEX);
	}
	/* the one-entry table the text describes, placed after the header: not read either */
	l.export_hash_offset = 56;
	l.export_hash_power = 31;
	CHECK_STATUS("no exports, odd power, checks", pef_exports_check(&l), PEF_OK);
	CHECK_STATUS("no exports, odd power, lookup", pef_find_export(&l, "a", 1, &e), PEF_ERR_NOT_FOUND);
}

/* GUESS.tsv G41 and G42 */
static void test_table_bounds(void)
{
	struct fx f;
	struct pef_export e;
	uint32_t keys_end, hash_end;

	build(&f);
	hash_end = f.hash_at + BUCKETS * PEF_EXPORT_HASH_ENTRY_SIZE;
	keys_end = f.keys_at + NE * PEF_EXPORT_KEY_SIZE;

	f.l.len = f.end - 1;
	CHECK_STATUS("symbol table one byte short", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	CHECK_STATUS("symbol table one byte short, lookup", pef_find_export(&f.l, "a", 1, &e), PEF_ERR_EXPORT_BOUNDS);
	CHECK_STATUS("symbol table one byte short, index", pef_export_symbol(&f.l, 0, &e), PEF_ERR_EXPORT_BOUNDS);
	f.l.len = keys_end;
	CHECK_STATUS("no symbol table", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	f.l.len = keys_end - 1;
	CHECK_STATUS("key table one byte short", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	f.l.len = hash_end;
	CHECK_STATUS("no key table", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	f.l.len = hash_end - 1;
	CHECK_STATUS("hash table one byte short", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	f.l.len = f.hash_at;
	CHECK_STATUS("no hash table", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);

	build(&f);
	f.l.export_hash_offset = f.end;
	CHECK_STATUS("hash table at the end", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	f.l.export_hash_offset = f.end + 1;
	CHECK_STATUS("hash table past the end", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	f.l.export_hash_offset = 0xFFFFFFFFu;
	CHECK_STATUS("hash table at 4 GB", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);

	build(&f);
	f.l.export_hash_power = 30;
	CHECK_STATUS("2^30 slots do not fit", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	f.l.export_hash_power = 31;
	CHECK_STATUS("power above 30", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	f.l.export_hash_power = 0xFFFFFFFFu;
	CHECK_STATUS("power of 2^32 - 1", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	CHECK_STATUS("power above 30, lookup", pef_find_export(&f.l, "a", 1, &e), PEF_ERR_EXPORT_BOUNDS);

	build(&f);
	f.l.exported_symbol_count = NE + 1;
	CHECK_STATUS("one more export than the tables hold", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	f.l.exported_symbol_count = (1u << 18) + 1;
	CHECK_STATUS("more exports than 18 bits reach", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	f.l.exported_symbol_count = 0xFFFFFFFFu;
	CHECK_STATUS("2^32 - 1 exports", pef_exports_check(&f.l), PEF_ERR_EXPORT_BOUNDS);
	CHECK_STATUS("2^32 - 1 exports, index", pef_export_symbol(&f.l, 0, &e), PEF_ERR_EXPORT_BOUNDS);
}

/* GUESS.tsv G40: a name of 65564 bytes whose first 28 bytes hash as the 28 z's of an export and whose text
   really is in the string table; only the 16-bit length limit keeps it from matching that export. */
static void test_long_name(void)
{
	enum { ZEROS = 65564, HASH_AT = PEF_LOADER_HEADER_SIZE + ZEROS };
	static uint8_t b[HASH_AT + 4 + 4 + 10];
	static char name[ZEROS];
	struct pef_loader l;
	struct pef_export e;

	memset(b + PEF_LOADER_HEADER_SIZE, 'z', ZEROS);
	memset(name, 'z', sizeof name);
	put32(b + HASH_AT, 1u << 18);  /* one chain of one, from 0 */
	put32(b + HASH_AT + 4, 0x001C8FC3);
	put32(b + HASH_AT + 8, (uint32_t)PEF_SYMBOL_CODE << 24);
	memset(&l, 0, sizeof l);
	l.buf = b;
	l.len = sizeof b;
	l.strings_offset = PEF_LOADER_HEADER_SIZE;
	l.strings_end = HASH_AT;
	l.export_hash_offset = HASH_AT;
	l.exported_symbol_count = 1;
	CHECK_STATUS("the 28 z's, in a long string table", pef_find_export(&l, name, 28, &e), PEF_OK);
	CHECK_STATUS("65564 z's", pef_find_export(&l, name, ZEROS, &e), PEF_ERR_NOT_FOUND);
}

/* A section big enough to hold the tables of 2^18 + 1 exports: only the limit of the 18-bit first index
   refuses it, and 2^18 exports are accepted. */
static void test_export_limit(void)
{
	static uint8_t b[4u << 20];
	struct pef_loader l;

	memset(&l, 0, sizeof l);
	l.buf = b;
	l.len = sizeof b;
	l.strings_offset = 56;
	l.strings_end = sizeof b;
	l.export_hash_offset = 56;
	l.exported_symbol_count = 1u << 18;
	CHECK_STATUS("2^18 exports", pef_exports_check(&l), PEF_OK);
	l.exported_symbol_count = (1u << 18) + 1;
	CHECK_STATUS("2^18 + 1 exports", pef_exports_check(&l), PEF_ERR_EXPORT_BOUNDS);
}

/* GUESS.tsv G43: the search stops at the end of the chain. The entry just after a chain carries the wanted
   key and text, so reading it would be a hit. */
static void test_chain_end(void)
{
	static uint8_t b[128];
	struct fx f;
	struct pef_loader l;
	struct pef_export e;

	/* Symbol 7 follows the chain of slot 2 (gCounter alone); gCounter loses its own key and symbol 7
	   takes its key and name. */
	build(&f);
	put32(f.b + f.keys_at + 6 * PEF_EXPORT_KEY_SIZE, 0);
	put32(f.b + f.keys_at + 7 * PEF_EXPORT_KEY_SIZE, E[6].word);
	put32(sym_entry(&f, 7), ((uint32_t)PEF_SYMBOL_DATA << 24) | f.name_at[6]);
	CHECK_STATUS("entry after a chain", pef_find_export(&f.l, "gCounter", 8, &e), PEF_ERR_NOT_FOUND);

	/* One slot, two exports "b" and "c" (the chain), no key for "a". The word of "a" is the first word of
	   symbol 0, which is where a read of key 2 lands, and the zeros after the symbol table decode as
	   an export named by the first byte of the string table, "a". */
	memset(b, 0, sizeof b);
	b[56] = 'a';
	put32(b + 60, 2u << 18);
	put32(b + 64, 0x00010062);
	put32(b + 68, 0x00010063);
	put32(b + 72, 0x00010061);
	memset(&l, 0, sizeof l);
	l.buf = b;
	l.len = 92;
	l.strings_offset = 56;
	l.strings_end = 60;
	l.export_hash_offset = 60;
	l.exported_symbol_count = 2;
	CHECK_STATUS("entry after the last chain", pef_find_export(&l, "a", 1, &e), PEF_ERR_NOT_FOUND);
}

/* GUESS.tsv G43 */
static void test_chains(void)
{
	struct fx f;
	struct pef_export e;

	build(&f);
	put32(hash_entry(&f, 3), (3u << 18) | 8);  /* one past the end */
	CHECK_STATUS("chain one past the end", pef_exports_check(&f.l), PEF_ERR_EXPORT_CHAIN);
	CHECK_STATUS("lookup in that chain", pef_find_export(&f.l, "abc", 3, &e), PEF_ERR_EXPORT_CHAIN);
	CHECK_STATUS("lookup in another chain", pef_find_export(&f.l, "a", 1, &e), PEF_OK);

	build(&f);
	put32(hash_entry(&f, 0), (1u << 18) | NE);  /* first index at the count, one entry */
	CHECK_STATUS("first index at the count", pef_exports_check(&f.l), PEF_ERR_EXPORT_CHAIN);

	build(&f);
	put32(hash_entry(&f, 0), (0x3FFFu << 18) | 0x3FFFFu);  /* nothing wraps */
	CHECK_STATUS("largest first index and count", pef_exports_check(&f.l), PEF_ERR_EXPORT_CHAIN);

	build(&f);
	put32(hash_entry(&f, 2), NE);  /* an empty chain may start at the count */
	CHECK_STATUS("empty chain at the count", pef_exports_check(&f.l), PEF_OK);
	put32(hash_entry(&f, 2), NE + 1);
	CHECK_STATUS("empty chain past the count", pef_exports_check(&f.l), PEF_ERR_EXPORT_CHAIN);
}

/* GUESS.tsv G44 (names) and G46 (class bits) */
static void test_symbols(void)
{
	struct fx f;
	struct pef_export e;
	uint32_t room;

	build(&f);
	room = f.l.strings_end - f.l.strings_offset;

	put32(sym_entry(&f, 0), ((uint32_t)PEF_SYMBOL_CODE << 24) | (room - 2));
	put32(f.b + f.keys_at, 0x00020000);  /* name length 2: ends exactly at the end of the string table */
	CHECK_STATUS("name ends at the string table end", pef_exports_check(&f.l), PEF_OK);
	put32(sym_entry(&f, 0), ((uint32_t)PEF_SYMBOL_CODE << 24) | (room - 1));
	CHECK_STATUS("name one byte past the string table end", pef_export_symbol(&f.l, 0, &e), PEF_ERR_LOADER_STRING);
	CHECK_STATUS("string error found by the check", pef_exports_check(&f.l), PEF_ERR_LOADER_STRING);

	build(&f);
	put32(sym_entry(&f, 2), ((uint32_t)PEF_SYMBOL_CODE << 24) | (room + 1));
	CHECK_STATUS("name offset past the table", pef_export_symbol(&f.l, 2, &e), PEF_ERR_LOADER_STRING);
	CHECK_STATUS("name offset past the table, lookup", pef_find_export(&f.l, "a", 1, &e), PEF_ERR_LOADER_STRING);
	CHECK_STATUS("a good entry beside it", pef_export_symbol(&f.l, 3, &e), PEF_OK);
	/* only matching keys are decoded: the damaged entry 2 comes first in the chain of aag and is skipped */
	CHECK_STATUS("lookup past a damaged entry in the chain", pef_find_export(&f.l, "aag", 3, &e), PEF_OK);
	CHECK_STATUS("lookup of a name in another chain", pef_find_export(&f.l, "gCounter", 8, &e), PEF_OK);
	put32(sym_entry(&f, 2), ((uint32_t)PEF_SYMBOL_CODE << 24) | 0xFFFFFF);
	CHECK_STATUS("24-bit name offset", pef_export_symbol(&f.l, 2, &e), PEF_ERR_LOADER_STRING);

	build(&f);
	put32(f.b + f.keys_at + 4, 0xFFFF0000u | (E[1].word & 0xFFFF));  /* length 65535 */
	CHECK_STATUS("name longer than the table", pef_export_symbol(&f.l, 1, &e), PEF_ERR_LOADER_STRING);

	build(&f);
	put32(sym_entry(&f, 3), (0x80u | PEF_SYMBOL_TVECT) << 24 | f.name_at[3]);
	CHECK_STATUS("class flag bits", pef_export_symbol(&f.l, 3, &e), PEF_OK);
	CHECK("class flag bits are dropped", e.symbol_class == PEF_SYMBOL_TVECT);
	put32(sym_entry(&f, 3), (0x0Fu << 24) | f.name_at[3]);
	CHECK_STATUS("class above 4", pef_export_symbol(&f.l, 3, &e), PEF_OK);
	CHECK("class above 4 passes through", e.symbol_class == 0x0F);
	put32(sym_entry(&f, 3), (0xF0u << 24) | f.name_at[3]);
	CHECK_STATUS("flag bits alone", pef_export_symbol(&f.l, 3, &e), PEF_OK);
	CHECK("flag bits alone leave class 0", e.symbol_class == 0);
}

static void set_section_index(struct fx *f, uint32_t i, uint16_t section, uint32_t value)
{
	put16(sym_entry(f, i) + 8, section);
	put32(sym_entry(f, i) + 4, value);
}

/* GUESS.tsv G45 */
static void test_section_indexes(void)
{
	struct fx f;
	struct pef_export e;

	build(&f);
	set_section_index(&f, 0, 0xFFFF, 0);  /* -1 */
	CHECK_STATUS("section -1", pef_export_symbol(&f.l, 0, &e), PEF_ERR_EXPORT_SECTION);
	CHECK_STATUS("section -1 in the check", pef_exports_check(&f.l), PEF_ERR_EXPORT_SECTION);
	set_section_index(&f, 0, 0xFFFC, 0);  /* -4 */
	CHECK_STATUS("section -4", pef_export_symbol(&f.l, 0, &e), PEF_ERR_EXPORT_SECTION);
	set_section_index(&f, 0, 0x8000, 0);  /* -32768 */
	CHECK_STATUS("section -32768", pef_export_symbol(&f.l, 0, &e), PEF_ERR_EXPORT_SECTION);
	set_section_index(&f, 0, 0x7FFF, 0x20);
	CHECK_STATUS("largest section index", pef_export_symbol(&f.l, 0, &e), PEF_OK);
	CHECK("largest section index is passed through", e.kind == PEF_EXPORT_IN_SECTION && e.section == 0x7FFF
		&& e.value == 0x20);
	set_section_index(&f, 0, 0xFFFE, 0xFFFFFFFFu);  /* -2: any value */
	CHECK_STATUS("absolute", pef_export_symbol(&f.l, 0, &e), PEF_OK);
	CHECK("absolute value", e.kind == PEF_EXPORT_ABSOLUTE && e.value == 0xFFFFFFFFu);
	set_section_index(&f, 0, 0xFFFD, SYMBOLS_IMPORTED - 1);  /* -3: the last import */
	CHECK_STATUS("re-export of the last import", pef_export_symbol(&f.l, 0, &e), PEF_OK);
	CHECK("re-export index", e.kind == PEF_EXPORT_REEXPORT && e.value == SYMBOLS_IMPORTED - 1);
	set_section_index(&f, 0, 0xFFFD, SYMBOLS_IMPORTED);
	CHECK_STATUS("re-export past the imports", pef_export_symbol(&f.l, 0, &e), PEF_ERR_EXPORT_SECTION);
	f.l.symbol_count = 0;
	set_section_index(&f, 0, 0xFFFD, 0);
	CHECK_STATUS("re-export with no imports", pef_export_symbol(&f.l, 0, &e), PEF_ERR_EXPORT_SECTION);
}

/* The tables through pef_open and pef_loader_open, as a loader will see them. */
static void test_through_container(void)
{
	enum { LOADER_AT = PEF_HEADER_SIZE + PEF_SECTION_HEADER_SIZE };
	struct fx f;
	uint8_t c[LOADER_AT + 1024];
	struct pef_container pc;
	struct pef_loader l;
	struct pef_export e;
	uint8_t *s = c + PEF_HEADER_SIZE;

	build(&f);
	memset(c, 0, sizeof c);
	memcpy(c, "Joy!peffpwpc", 12);
	put32(c + 12, 1);
	put16(c + 32, 1);  /* one section, none instantiated */
	put32(s, 0xFFFFFFFFu);
	put32(s + 16, f.end);
	put32(s + 20, LOADER_AT);
	s[24] = PEF_SECTION_LOADER;
	memcpy(c + LOADER_AT, f.b, f.end);
	put32(c + LOADER_AT, 0xFFFFFFFFu);
	put32(c + LOADER_AT + 8, 0xFFFFFFFFu);
	put32(c + LOADER_AT + 16, 0xFFFFFFFFu);
	put32(c + LOADER_AT + 28, SYMBOLS_IMPORTED);
	put32(c + LOADER_AT + 40, STR_AT);
	put32(c + LOADER_AT + 44, f.hash_at);
	put32(c + LOADER_AT + 48, POWER);
	put32(c + LOADER_AT + 52, NE);
	CHECK_STATUS("open container", pef_open(c, LOADER_AT + f.end, &pc), PEF_OK);
	CHECK_STATUS("open loader", pef_loader_open(&pc, &l), PEF_OK);
	CHECK("loader records the export tables", l.export_hash_offset == f.hash_at && l.export_hash_power == POWER
		&& l.exported_symbol_count == NE);
	CHECK_STATUS("check through the loader", pef_exports_check(&l), PEF_OK);
	CHECK_STATUS("find through the loader", pef_find_export(&l, "kAbsolute", 9, &e), PEF_OK);
	CHECK("absolute through the loader", e.kind == PEF_EXPORT_ABSOLUTE && e.value == 0x12345678);
	CHECK("name points into the container", (const uint8_t *)e.name >= c && (const uint8_t *)e.name < c + sizeof c);
}

static void test_status_strings(void)
{
	int i, j;

	for (i = PEF_OK; i <= PEF_ERR_NOT_FOUND; i++)
		for (j = PEF_OK; j < i; j++)
			CHECK("status strings distinct", strcmp(pef_status_string((enum pef_status)i), pef_status_string((enum pef_status)j)) != 0);
}

int main(void)
{
	test_hash_word();
	test_hash_index();
	test_valid_tables();
	test_misses_and_collisions();
	test_no_exports();
	test_table_bounds();
	test_long_name();
	test_export_limit();
	test_chain_end();
	test_chains();
	test_symbols();
	test_section_indexes();
	test_through_container();
	test_status_strings();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
