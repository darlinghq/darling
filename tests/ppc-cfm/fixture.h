/* SPDX-License-Identifier: GPL-3.0-only */
/* Builds the PEF fixtures that exercise LaunchCFMApp, byte by byte from "Mac OS Runtime Architectures"
   (Apple, 1997), chapter 8, Listings 8-1 to 8-6 and Tables 8-1 to 8-6. The PowerPC words are our own
   encodings from the instruction formats of "PowerPC Microprocessor Family: The Programming
   Environments" (D, XL, XFX and X forms); no third-party binary was read. Plain C, host or guest. */
#ifndef FIXTURE_H
#define FIXTURE_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Every fixture is a container header at 0, three section headers at 40 (code, data, loader), the code at
   128, the data and then the loader. Offsets inside the loader section: */
enum {
	FX_CODE_AT = 128,
	FX_LIB_TABLE = 56, FX_SYM_TABLE = FX_LIB_TABLE + 24, FX_RELOC_HEADERS = FX_SYM_TABLE + 4,
	FX_RELOC_AREA = FX_RELOC_HEADERS + 12,
	FX_STRINGS_ROOM = 16,  /* bytes of the loader string table that hold the library and symbol names */
	FX_LIB_WEAK = 0x40,    /* the weak bit of a library's option byte */
	/* hello and its variants: code 96 bytes, data 32, loader 120 */
	FX_HELLO_CODE_LEN = 96, FX_HELLO_DATA_LEN = 32, FX_HELLO_LOADER_LEN = 120, FX_HELLO_STRINGS = 104,
	FX_HELLO_DATA_AT = FX_CODE_AT + FX_HELLO_CODE_LEN,
	FX_HELLO_LEN = FX_HELLO_DATA_AT + FX_HELLO_DATA_LEN + FX_HELLO_LOADER_LEN,
	FX_MAX = 640,  /* the size of the largest fixture, rounded up */
	/* lifecycle and init-fails: code is three routines of 96 bytes, data is 48 bytes, the loader is 128 */
	FX_LC_CODE_LEN = 288, FX_LC_DATA_LEN = 48, FX_LC_LOADER_LEN = 128, FX_LC_STRINGS = 108,
	FX_LC_LEN = FX_CODE_AT + FX_LC_CODE_LEN + FX_LC_DATA_LEN + FX_LC_LOADER_LEN,
};
_Static_assert(FX_LC_LEN <= FX_MAX && FX_HELLO_LEN <= FX_MAX, "FX_MAX must hold every fixture");

/* main of hello, the sequence a CFM compiler emits for write(1, msg, 15): r2 is the data section, whose
   TOC holds write's transition vector at 8(r2) and the message address at 12(r2). Word 14 restores r2
   after the call; words 15 to 18 turn a wrong r2 or a short write into a nonzero return. */
static const uint32_t fx_hello_code[24] = {
	0x7C0802A6, /*  0 mflr  r0 */
	0x90010008, /*  1 stw   r0, 8(r1) */
	0x9421FFC0, /*  2 stwu  r1, -64(r1) */
	0x93E1003C, /*  3 stw   r31, 60(r1) */
	0x7C5F1378, /*  4 mr    r31, r2 */
	0x38600001, /*  5 li    r3, 1 */
	0x8082000C, /*  6 lwz   r4, 12(r2) */
	0x38A0000F, /*  7 li    r5, 15 */
	0x81820008, /*  8 lwz   r12, 8(r2) */
	0x90410014, /*  9 stw   r2, 20(r1) */
	0x800C0000, /* 10 lwz   r0, 0(r12) */
	0x804C0004, /* 11 lwz   r2, 4(r12) */
	0x7C0903A6, /* 12 mtctr r0 */
	0x4E800421, /* 13 bctrl */
	0x80410014, /* 14 lwz   r2, 20(r1) */
	0x6863000F, /* 15 xori  r3, r3, 15 */
	0x7C02F800, /* 16 cmpw  r2, r31 */
	0x41820008, /* 17 beq   .+8 */
	0x60630001, /* 18 ori   r3, r3, 1 */
	0x83E1003C, /* 19 lwz   r31, 60(r1) */
	0x38210040, /* 20 addi  r1, r1, 64 */
	0x80010008, /* 21 lwz   r0, 8(r1) */
	0x7C0803A6, /* 22 mtlr  r0 */
	0x4E800020, /* 23 blr */
};

/* main of weak-lib: calls nothing; returns 0 if the TOC slot of the missing weak import is 0, else 1 */
static const uint32_t fx_weak_code[6] = {
	0x81820008, /* lwz   r12, 8(r2) */
	0x2C0C0000, /* cmpwi r12, 0 */
	0x38600000, /* li    r3, 0 */
	0x41820008, /* beq   .+8 */
	0x38600001, /* li    r3, 1 */
	0x4E800020, /* blr */
};

static void fx_put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v;
}

static void fx_put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

/* Listing 8-2: no name, defaultAddress 0, word alignment (a power of 2, so 2) */
static void fx_section(uint8_t *b, unsigned i, uint32_t total, uint32_t packed, uint32_t offset, uint8_t kind,
	uint8_t share)
{
	uint8_t *s = b + 40 + i * 28;

	fx_put32(s, 0xFFFFFFFFu);
	fx_put32(s + 8, total);
	fx_put32(s + 12, total);
	fx_put32(s + 16, packed);
	fx_put32(s + 20, offset);
	s[24] = kind; s[25] = share; s[26] = 2;
}

/* Listing 8-1 header, the three section headers, and the loader's header, one library (symbol table entry 0,
   a transition vector), the relocation header for section 1 with nreloc 16-bit blocks at FX_RELOC_AREA, and
   the string table at strings_at. Returns the loader section; main is the first vector of the data section. */
static uint8_t *fx_frame(uint8_t *b, uint32_t code_len, uint32_t data_len, uint32_t loader_len, uint32_t nreloc,
	uint32_t strings_at)
{
	uint32_t data_at = FX_CODE_AT + code_len, loader_at = data_at + data_len;
	uint8_t *ld = b + loader_at;

	memset(b, 0, loader_at + loader_len);
	memcpy(b, "Joy!peffpwpc", 12);
	fx_put32(b + 12, 1);
	fx_put16(b + 32, 3); fx_put16(b + 34, 2);
	fx_section(b, 0, code_len, code_len, FX_CODE_AT, 0, 1);
	fx_section(b, 1, data_len, data_len, data_at, 1, 1);
	fx_section(b, 2, 0, loader_len, loader_at, 4, 0);
	fx_put32(ld, 1);  /* mainSection 1, mainOffset 0 */
	fx_put32(ld + 8, (uint32_t)-1); fx_put32(ld + 16, (uint32_t)-1);  /* no init, no term */
	fx_put32(ld + 24, 1); fx_put32(ld + 28, 1);  /* one library, one imported symbol */
	fx_put32(ld + 32, 1); fx_put32(ld + 36, FX_RELOC_AREA);
	fx_put32(ld + 40, strings_at);
	fx_put32(ld + FX_LIB_TABLE + 12, 1);  /* one symbol, first 0 */
	fx_put16(ld + FX_RELOC_HEADERS, 1); fx_put32(ld + FX_RELOC_HEADERS + 4, nreloc);  /* section 1 */
	return ld;
}

/* The library lib's name and the symbol sym's, in the loader's string table at strings_at; sym is class 2
   (transition vector). Returns 0, writing nothing, if both names with their NULs exceed FX_STRINGS_ROOM. */
static int fx_names(uint8_t *ld, uint32_t strings_at, const char *lib, const char *sym)
{
	size_t n = strlen(lib) + 1;

	if (n + strlen(sym) + 1 > FX_STRINGS_ROOM)
		return 0;
	memcpy(ld + strings_at, lib, n);
	memcpy(ld + strings_at + n, sym, strlen(sym) + 1);
	fx_put32(ld + FX_SYM_TABLE, 0x02000000u | (uint32_t)n);
	return 1;
}

/* hello and its variants. Section 1 (data): +0 the transition vector of main {0, 0}, +8 a TOC slot for the
   import, +12 a TOC slot for the message, +16 the message. Its relocations (Tables 8-5 and 8-6) make the
   vector {code, data}, add the import to the first slot and the data address to the second. The loader imports
   sym from lib (library options lib_options); a weak library gets fx_weak_code as main. Returns 0 if the
   names do not fit. */
static size_t fx_hello(uint8_t *b, const char *lib, const char *sym, unsigned lib_options)
{
	int weak_main = (lib_options & FX_LIB_WEAK) != 0;
	static const char message[] = "hello from PEF\n";
	uint8_t *ld = fx_frame(b, FX_HELLO_CODE_LEN, FX_HELLO_DATA_LEN, FX_HELLO_LOADER_LEN, 3, FX_HELLO_STRINGS);
	unsigned i;

	if (!fx_names(ld, FX_HELLO_STRINGS, lib, sym))
		return 0;
	for (i = 0; i < 24; i++)
		fx_put32(b + FX_CODE_AT + 4 * i, !weak_main ? fx_hello_code[i] : i < 6 ? fx_weak_code[i] : 0x60000000);
	fx_put32(b + FX_HELLO_DATA_AT + 12, 16);
	memcpy(b + FX_HELLO_DATA_AT + 16, message, sizeof message - 1);
	ld[FX_LIB_TABLE + 20] = (uint8_t)lib_options;
	fx_put16(ld + FX_RELOC_AREA, 0x4600);      /* RelocTVector8, one vector */
	fx_put16(ld + FX_RELOC_AREA + 2, 0x6000);  /* RelocSmByImport, import 0 */
	fx_put16(ld + FX_RELOC_AREA + 4, 0x6601);  /* RelocSmBySection, section 1 */
	return FX_HELLO_LEN;
}

/* lifecycle and init-fails. Code: main at 0, init at 96, term at 192, each hello's main with the message and
   its length (2) changed: it writes its message to fd 1 and returns 0 if write returned 2. Data: +0, +8, +16
   the vectors of main, init and term, +24 the TOC slot for write, +28, +32, +36 the slots for the messages
   "M\n", "I\n", "T\n" at +40, +42, +44. init-fails has init return 1 instead. */
static size_t fx_lifecycle(uint8_t *b, int init_fails)
{
	static const char messages[] = "M\nI\nT\n";
	uint8_t *ld = fx_frame(b, FX_LC_CODE_LEN, FX_LC_DATA_LEN, FX_LC_LOADER_LEN, 5, FX_LC_STRINGS);
	uint8_t *data = b + FX_CODE_AT + FX_LC_CODE_LEN, *code;
	unsigned r, i;

	for (r = 0; r < 3; r++) {
		code = b + FX_CODE_AT + 96 * r;
		for (i = 0; i < 24; i++)
			fx_put32(code + 4 * i, fx_hello_code[i]);
		fx_put32(code + 24, 0x80820000u | (28 + 4 * r));  /* lwz r4, slot(r2) */
		fx_put32(code + 28, 0x38A00002u);  /* li r5, 2 */
		fx_put32(code + 32, 0x81820000u | 24);  /* lwz r12, 24(r2) */
		fx_put32(code + 60, 0x68630002u);  /* xori r3, r3, 2 */
		fx_put32(data + 8 * r, 96 * r);  /* the vector's code offset */
		fx_put32(data + 28 + 4 * r, 40 + 2 * r);
	}
	if (init_fails) {
		fx_put32(b + FX_CODE_AT + 96, 0x38600001);  /* li r3, 1 */
		fx_put32(b + FX_CODE_AT + 100, 0x4E800020);  /* blr */
		for (i = 2; i < 24; i++)
			fx_put32(b + FX_CODE_AT + 96 + 4 * i, 0x60000000);
	}
	memcpy(data + 40, messages, 6);
	fx_put32(ld + 8, 1); fx_put32(ld + 12, 8); fx_put32(ld + 16, 1); fx_put32(ld + 20, 16);  /* init, term */
	fx_names(ld, FX_LC_STRINGS, "StdCLib", "write");
	fx_put16(ld + FX_RELOC_AREA, 0x4602);      /* RelocTVector8, three vectors */
	fx_put16(ld + FX_RELOC_AREA + 2, 0x6000);  /* RelocSmByImport, import 0 */
	for (r = 0; r < 3; r++)
		fx_put16(ld + FX_RELOC_AREA + 4 + 2 * r, 0x6601);  /* RelocSmBySection, section 1 */
	return FX_LC_LEN;
}

/* Writes the fixture called name into buf and returns its length, or 0 for an unknown name or a buf of
   cap bytes that is too small. */
static size_t fixture_build(const char *name, uint8_t *buf, size_t cap)
{
	if (cap < FX_MAX)
		return 0;
	if (strcmp(name, "hello") == 0)
		return fx_hello(buf, "StdCLib", "write", 0);
	if (strcmp(name, "missing-lib") == 0)
		return fx_hello(buf, "NoSuchLib", "write", 0);
	if (strcmp(name, "missing-sym") == 0)
		return fx_hello(buf, "StdCLib", "nosuch", 0);
	if (strcmp(name, "weak-lib") == 0)
		return fx_hello(buf, "NoSuchLib", "write", FX_LIB_WEAK);
	if (strcmp(name, "lifecycle") == 0 || strcmp(name, "init-fails") == 0)
		return fx_lifecycle(buf, strcmp(name, "init-fails") == 0);
	return 0;
}

#endif
