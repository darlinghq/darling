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

/* hello: container header 0, section headers 40, code 128, data 224, loader 256 */
enum {
	FX_CODE_AT = 128, FX_CODE_LEN = 96,
	FX_DATA_AT = 224, FX_DATA_LEN = 32,
	FX_LOADER_AT = 256, FX_LOADER_LEN = 120,
	FX_LEN = FX_LOADER_AT + FX_LOADER_LEN,
	/* inside the loader section */
	FX_LIB_TABLE = 56, FX_SYM_TABLE = FX_LIB_TABLE + 24, FX_RELOC_HEADERS = FX_SYM_TABLE + 4,
	FX_RELOC_AREA = FX_RELOC_HEADERS + 12, FX_STRINGS = FX_RELOC_AREA + 8,
};

/* main of hello, the sequence a CFM compiler emits for write(1, msg, 15): r2 is the data section, whose
   TOC holds write's transition vector at 8(r2) and the message address at 12(r2). Word 14 restores r2
   after the call; words 15 to 18 turn a wrong r2 or a short write into a nonzero return. */
static const uint32_t fx_hello_code[FX_CODE_LEN / 4] = {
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

/* The container is Listing 8-1 header, three section headers, then the sections. Section 1 (data):
   +0 the transition vector of main {0, 0}, +8 a TOC slot for write, +12 a TOC slot for the message, +16
   the message. Its relocations (Tables 8-5 and 8-6) make the vector {code, data}, add write's import to
   the first slot and the data address to the second. The loader imports write from StdCLib. */
static size_t fx_hello(uint8_t *b)
{
	static const char strings[] = "StdCLib\0write";  /* + the terminating NUL */
	static const char message[] = "hello from PEF\n";
	uint8_t *ld = b + FX_LOADER_AT;
	unsigned i;

	memset(b, 0, FX_LEN);
	memcpy(b, "Joy!peffpwpc", 12);
	fx_put32(b + 12, 1);
	fx_put16(b + 32, 3); fx_put16(b + 34, 2);
	fx_section(b, 0, FX_CODE_LEN, FX_CODE_LEN, FX_CODE_AT, 0, 1);
	fx_section(b, 1, FX_DATA_LEN, FX_DATA_LEN, FX_DATA_AT, 1, 1);
	fx_section(b, 2, 0, FX_LOADER_LEN, FX_LOADER_AT, 4, 0);
	for (i = 0; i < FX_CODE_LEN / 4; i++)
		fx_put32(b + FX_CODE_AT + 4 * i, fx_hello_code[i]);
	fx_put32(b + FX_DATA_AT + 12, 16);
	memcpy(b + FX_DATA_AT + 16, message, sizeof message - 1);

	fx_put32(ld, 1);  /* mainSection 1, mainOffset 0 */
	fx_put32(ld + 8, (uint32_t)-1); fx_put32(ld + 16, (uint32_t)-1);  /* no init, no term */
	fx_put32(ld + 24, 1); fx_put32(ld + 28, 1);  /* one library, one imported symbol */
	fx_put32(ld + 32, 1); fx_put32(ld + 36, FX_RELOC_AREA);
	fx_put32(ld + 40, FX_STRINGS);
	fx_put32(ld + FX_LIB_TABLE, 0); fx_put32(ld + FX_LIB_TABLE + 12, 1);  /* StdCLib, one symbol, first 0 */
	fx_put32(ld + FX_SYM_TABLE, 0x02000000u | 8);  /* class 2 (transition vector), "write" */
	fx_put16(ld + FX_RELOC_HEADERS, 1); fx_put32(ld + FX_RELOC_HEADERS + 4, 3);  /* section 1, 3 blocks */
	fx_put16(ld + FX_RELOC_AREA, 0x4600);      /* RelocTVector8, one vector */
	fx_put16(ld + FX_RELOC_AREA + 2, 0x6000);  /* RelocSmByImport, import 0 */
	fx_put16(ld + FX_RELOC_AREA + 4, 0x6601);  /* RelocSmBySection, section 1 */
	memcpy(ld + FX_STRINGS, strings, sizeof strings);
	return FX_LEN;
}

/* Writes the fixture called name into buf and returns its length, or 0 for an unknown name or a buf of
   cap bytes that is too small. */
static size_t fixture_build(const char *name, uint8_t *buf, size_t cap)
{
	if (strcmp(name, "hello") == 0 && cap >= FX_LEN)
		return fx_hello(buf);
	return 0;
}

#endif
