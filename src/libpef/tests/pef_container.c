/* SPDX-License-Identifier: GPL-3.0-only */
/* Builds PEF containers byte by byte from Listings 8-1 and 8-2 and checks pef_open and pef_section. */
#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

#define LEN 200

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)
#define CHECK_STATUS(name, got, want) CHECK(name, (got) == (want))

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static void put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v;
}

static uint8_t *sec(uint8_t *b, unsigned i)
{
	return b + PEF_HEADER_SIZE + i * PEF_SECTION_HEADER_SIZE;
}

static void set_section(uint8_t *b, unsigned i, int32_t name, uint32_t total, uint32_t unpacked,
	uint32_t packed, uint32_t offset, uint8_t kind, uint8_t share, uint8_t align)
{
	uint8_t *s = sec(b, i);
	put32(s, (uint32_t)name);
	put32(s + 4, 0x1000 * (i + 1));
	put32(s + 8, total);
	put32(s + 12, unpacked);
	put32(s + 16, packed);
	put32(s + 20, offset);
	s[24] = kind; s[25] = share; s[26] = align; s[27] = 0;
}

static void header(uint8_t *b, size_t len, uint16_t sections, uint16_t inst)
{
	memset(b, 0, len);
	memcpy(b, "Joy!peffpwpc", 12);
	put32(b + 12, 1);
	put32(b + 16, 0xA1B2C3D4);
	put32(b + 20, 3);
	put32(b + 24, 4);
	put32(b + 28, 5);
	put16(b + 32, sections);
	put16(b + 34, inst);
}

/* code, unpacked data, loader */
static void build(uint8_t *b)
{
	header(b, LEN, 3, 2);
	set_section(b, 0, 0, 16, 16, 16, 144, PEF_SECTION_CODE, PEF_SHARE_GLOBAL, 4);
	set_section(b, 1, 5, 64, 8, 8, 160, PEF_SECTION_UNPACKED_DATA, PEF_SHARE_PROCESS, 2);
	set_section(b, 2, -1, 0, 0, 24, 176, PEF_SECTION_LOADER, 0, 2);
}

static enum pef_status open_len(const uint8_t *b, size_t len)
{
	struct pef_container c;
	return pef_open(b, len, &c);
}

static void test_valid(void)
{
	uint8_t b[LEN];
	struct pef_container c;
	struct pef_section s;

	build(b);
	CHECK_STATUS("valid open", pef_open(b, LEN, &c), PEF_OK);
	CHECK("arch ppc", c.arch == PEF_ARCH_PPC);
	CHECK("header fields", c.format_version == 1 && c.date_time_stamp == 0xA1B2C3D4 && c.old_def_version == 3
		&& c.old_imp_version == 4 && c.current_version == 5 && c.section_count == 3 && c.inst_section_count == 2);

	CHECK_STATUS("section 0", pef_section(&c, 0, &s), PEF_OK);
	CHECK("section 0 fields", s.name_offset == 0 && s.default_address == 0x1000 && s.total_size == 16
		&& s.unpacked_size == 16 && s.packed_size == 16 && s.container_offset == 144
		&& s.kind == PEF_SECTION_CODE && s.share_kind == PEF_SHARE_GLOBAL && s.alignment == 4);
	CHECK_STATUS("section 2", pef_section(&c, 2, &s), PEF_OK);
	CHECK("loader fields", s.kind == PEF_SECTION_LOADER && s.name_offset == -1 && s.packed_size == 24
		&& s.container_offset == 176);
	CHECK_STATUS("index past end", pef_section(&c, 3, &s), PEF_ERR_BAD_INDEX);
}

static void test_variants(void)
{
	static const uint8_t reserved[] = { PEF_SECTION_DEBUG, PEF_SECTION_EXCEPTION, PEF_SECTION_TRACEBACK };
	static uint8_t big[PEF_HEADER_SIZE + 256 * PEF_SECTION_HEADER_SIZE];
	uint8_t b[LEN];
	struct pef_container c;
	unsigned i;

	build(b);
	memcpy(b + 8, "m68k", 4);
	CHECK("m68k arch", pef_open(b, LEN, &c) == PEF_OK && c.arch == PEF_ARCH_M68K);

	build(b);
	sec(b, 0)[25] = 0x77; sec(b, 0)[26] = 0xEE;
	CHECK_STATUS("share kind and alignment are not validated", open_len(b, LEN), PEF_OK); /* GUESS G3 */
	for (i = 0; i < sizeof reserved; i++) {
		build(b); sec(b, 2)[24] = reserved[i];
		CHECK_STATUS("reserved kinds are accepted, not instantiated", open_len(b, LEN), PEF_OK); /* GUESS G2, G8 */
	}
	build(b); sec(b, 1)[24] = PEF_SECTION_EXECUTABLE_DATA;
	CHECK_STATUS("executable data", open_len(b, LEN), PEF_OK);
	build(b); sec(b, 1)[24] = PEF_SECTION_PATTERN_DATA; put32(sec(b, 1) + 16, 4);
	CHECK_STATUS("pattern data packed size differs", open_len(b, LEN), PEF_OK); /* GUESS G7 */
	build(b); put32(sec(b, 2) + 12, 99);
	CHECK_STATUS("loader sizes are ignored", open_len(b, LEN), PEF_OK); /* GUESS G8 */
	build(b); set_section(b, 0, 0, 0, 0, 0, LEN, PEF_SECTION_CODE, 0, 0);
	CHECK_STATUS("empty contents at the end", open_len(b, LEN), PEF_OK); /* GUESS G4 */

	header(b, LEN, 0, 0);
	CHECK_STATUS("no sections", open_len(b, PEF_HEADER_SIZE), PEF_OK);

	header(big, sizeof big, 256, 0);
	for (i = 0; i < 256; i++)
		set_section(big, i, -1, 0, 0, 0, sizeof big, PEF_SECTION_DEBUG, 0, 0);
	CHECK("256 sections", pef_open(big, sizeof big, &c) == PEF_OK && c.section_count == 256);
}

static void test_errors(void)
{
	uint8_t b[LEN];

	build(b);
	CHECK_STATUS("39 bytes", open_len(b, PEF_HEADER_SIZE - 1), PEF_ERR_TOO_SHORT);

	build(b); b[0] = 'X';
	CHECK_STATUS("bad tag1", open_len(b, LEN), PEF_ERR_BAD_TAG1);
	build(b); b[7] = 'g';
	CHECK_STATUS("bad tag2", open_len(b, LEN), PEF_ERR_BAD_TAG2);
	build(b); memcpy(b + 8, "i386", 4);
	CHECK_STATUS("bad architecture", open_len(b, LEN), PEF_ERR_BAD_ARCHITECTURE);
	build(b); put32(b + 12, 2);
	CHECK_STATUS("version 2", open_len(b, LEN), PEF_ERR_BAD_VERSION);

	build(b); put32(b + 36, 1);
	CHECK_STATUS("container reservedA", open_len(b, LEN), PEF_ERR_RESERVED_NONZERO); /* GUESS G1 */
	build(b); sec(b, 2)[27] = 1;
	CHECK_STATUS("section reservedA", open_len(b, LEN), PEF_ERR_RESERVED_NONZERO);
	build(b); sec(b, 1)[24] = 9;
	CHECK_STATUS("kind 9", open_len(b, LEN), PEF_ERR_BAD_SECTION_KIND);

	build(b);
	CHECK_STATUS("table cut short", open_len(b, 40 + 3 * 28 - 1), PEF_ERR_SECTION_TABLE_BOUNDS);
	build(b); put16(b + 32, 0xFFFF);
	CHECK_STATUS("huge section count", open_len(b, LEN), PEF_ERR_SECTION_TABLE_BOUNDS);
	build(b); put16(b + 32, 0x0100);
	CHECK_STATUS("section count high byte", open_len(b, LEN), PEF_ERR_SECTION_TABLE_BOUNDS);

	build(b); put32(sec(b, 1) + 20, 0xFFFFFFF0); put32(sec(b, 1) + 16, 0x20);
	CHECK_STATUS("offset plus size wraps 32 bits", open_len(b, LEN), PEF_ERR_SECTION_CONTENTS_BOUNDS);
	build(b); put32(sec(b, 0) + 20, LEN + 1); put32(sec(b, 0) + 16, 0);
	CHECK_STATUS("offset past end", open_len(b, LEN), PEF_ERR_SECTION_CONTENTS_BOUNDS);
}

static void test_layout_errors(void)
{
	uint8_t b[LEN];

	build(b); sec(b, 0)[24] = PEF_SECTION_LOADER; sec(b, 2)[24] = PEF_SECTION_CODE;
	CHECK_STATUS("loader before code", open_len(b, LEN), PEF_ERR_SECTION_ORDER);
	build(b); sec(b, 0)[24] = PEF_SECTION_DEBUG;
	CHECK_STATUS("debug before data", open_len(b, LEN), PEF_ERR_SECTION_ORDER); /* GUESS G8 */
	build(b); sec(b, 1)[24] = PEF_SECTION_LOADER; put16(b + 34, 1);
	CHECK_STATUS("two loaders", open_len(b, LEN), PEF_ERR_MULTIPLE_LOADER);

	build(b); put16(b + 34, 1);
	CHECK_STATUS("inst count too small", open_len(b, LEN), PEF_ERR_INST_COUNT);
	build(b); put16(b + 34, 3);
	CHECK_STATUS("inst count too large", open_len(b, LEN), PEF_ERR_INST_COUNT);
	build(b); put16(b + 34, 4);
	CHECK_STATUS("inst count above section count", open_len(b, LEN), PEF_ERR_INST_COUNT);

	build(b); put32(sec(b, 1) + 8, 4);
	CHECK_STATUS("unpacked above total", open_len(b, LEN), PEF_ERR_BAD_SIZES); /* GUESS G5 */
	build(b); put32(sec(b, 1) + 16, 9);
	CHECK_STATUS("packed above unpacked", open_len(b, LEN), PEF_ERR_BAD_SIZES); /* GUESS G7 */
	build(b); put32(sec(b, 0) + 16, 15);
	CHECK_STATUS("packed below unpacked", open_len(b, LEN), PEF_ERR_BAD_SIZES);
	build(b); put32(sec(b, 0) + 8, 17);
	CHECK_STATUS("code with zero fill", open_len(b, LEN), PEF_ERR_READONLY_ZERO_FILL); /* GUESS G6 */
	build(b); sec(b, 0)[24] = PEF_SECTION_CONSTANT; put32(sec(b, 0) + 8, 32);
	CHECK_STATUS("constant with zero fill", open_len(b, LEN), PEF_ERR_READONLY_ZERO_FILL);
}

static void test_status_strings(void)
{
	int i, j;

	for (i = PEF_OK; i <= PEF_ERR_BAD_INDEX; i++)
		for (j = PEF_OK; j < i; j++)
			CHECK("status strings distinct", strcmp(pef_status_string((enum pef_status)i), pef_status_string((enum pef_status)j)) != 0);
}

/* Table 8-1: only code, unpacked data, pattern data, constant and executable data are instantiated. */
static void test_section_instantiated(void)
{
	static const struct { uint8_t kind; int want; } kinds[] = {
		{ PEF_SECTION_CODE, 1 }, { PEF_SECTION_UNPACKED_DATA, 1 }, { PEF_SECTION_PATTERN_DATA, 1 },
		{ PEF_SECTION_CONSTANT, 1 }, { PEF_SECTION_LOADER, 0 }, { PEF_SECTION_DEBUG, 0 },
		{ PEF_SECTION_EXECUTABLE_DATA, 1 }, { PEF_SECTION_EXCEPTION, 0 }, { PEF_SECTION_TRACEBACK, 0 },
		{ 9, 0 }, { 10, 0 }, { 127, 0 }, { 255, 0 },  /* not in Table 8-1: pef_open rejects them */
	};
	uint8_t b[LEN];
	struct pef_container c;
	struct pef_section s;
	unsigned i;

	for (i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
		memset(&s, 0, sizeof s);
		s.kind = kinds[i].kind;
		CHECK("kind is instantiated or not", pef_section_is_instantiated(&s) == kinds[i].want);
	}

	/* sections as pef_section parses them */
	build(b);
	CHECK_STATUS("open for instantiated", pef_open(b, LEN, &c), PEF_OK);
	CHECK("code section", pef_section(&c, 0, &s) == PEF_OK && pef_section_is_instantiated(&s));
	CHECK("data section", pef_section(&c, 1, &s) == PEF_OK && pef_section_is_instantiated(&s));
	CHECK("loader section", pef_section(&c, 2, &s) == PEF_OK && !pef_section_is_instantiated(&s));
}

int main(void)
{
	test_valid();
	test_variants();
	test_errors();
	test_layout_errors();
	test_status_strings();
	test_section_instantiated();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
