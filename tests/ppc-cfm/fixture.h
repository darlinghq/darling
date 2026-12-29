/* SPDX-License-Identifier: GPL-3.0-only */
/* Builds the PEF fixtures that exercise LaunchCFMApp, byte by byte from "Mac OS Runtime Architectures"
   (Apple, 1997), chapter 8, Listings 8-1 to 8-6 and Tables 8-1 to 8-6. The PowerPC words are our own
   encodings from the instruction formats of "PowerPC Microprocessor Family: The Programming
   Environments" (D, XL, XFX and X forms); no third-party binary was read. Plain C, host or guest. */
#ifndef FIXTURE_H
#define FIXTURE_H

#include <stddef.h>
#include <stdlib.h>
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
	FX_MAX = 8192,  /* the size of the largest fixture, rounded up */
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

/* A PEF application that calls imports through TOC slots: code of code_words words (padded to 8 bytes), a data section of
   data_len bytes whose first 8 bytes are main's transition vector and whose slots from +8 take the imports, in the order
   of names. All but the last name come from InterfaceLib (fx_import_app_from: from the library lib), the last from StdCLib. The relocations make the vector
   {code, data} (RelocTVector8; fx_import_app_vectors makes that many vectors, 8 bytes each, before the slots; a second one is the initialization routine) and each slot the next import (RelocSmByImport). Returns the length, 0 if it does not fit
   cap bytes; *data is the data section, for the caller to fill beyond the vector and the slots. */
static inline size_t fx_import_app_vectors(uint8_t *b, size_t cap, const char *lib, const uint32_t *code, unsigned code_words,
	uint32_t data_len, const char *const *names, unsigned imports, unsigned vectors, uint8_t **data)
{
	uint32_t lib_len = (uint32_t)strlen(lib) + 1;
	enum { LOADER_HEADER = 56, LIBS = 2 };
	uint32_t code_len = (4 * code_words + 7) & ~7u, data_at = FX_CODE_AT + code_len, loader_at = data_at + data_len;
	uint32_t relocs = 1 + imports, strings_at = LOADER_HEADER + 24 * LIBS + 4 * imports + 12 + 2 * relocs;
	uint32_t name_at, names_len = 0, loader_len;
	uint8_t *ld, *rh;
	unsigned i;

	for (i = 0; i < imports; i++)
		names_len += (uint32_t)strlen(names[i]) + 1;
	loader_len = strings_at + lib_len + 8 + names_len;
	if (loader_at + loader_len > cap)
		return 0;
	memset(b, 0, loader_at + loader_len);
	memcpy(b, "Joy!peffpwpc", 12);
	fx_put32(b + 12, 1);
	fx_put16(b + 32, 3); fx_put16(b + 34, 2);
	fx_section(b, 0, code_len, code_len, FX_CODE_AT, 0, 1);
	fx_section(b, 1, data_len, data_len, data_at, 1, 1);
	fx_section(b, 2, 0, loader_len, loader_at, 4, 0);
	for (i = 0; i < code_words; i++)
		fx_put32(b + FX_CODE_AT + 4 * i, code[i]);
	*data = b + data_at;
	ld = b + loader_at;
	fx_put32(ld, 1);  /* mainSection 1, mainOffset 0 */
	fx_put32(ld + 8, (uint32_t)-1); fx_put32(ld + 16, (uint32_t)-1);  /* no init, no term */
	if (vectors > 1) {
		fx_put32(ld + 8, 1); fx_put32(ld + 12, 8);  /* init: the second vector */
	}
	fx_put32(ld + 24, LIBS); fx_put32(ld + 28, imports);
	fx_put32(ld + 32, 1);
	fx_put32(ld + 36, LOADER_HEADER + 24 * LIBS + 4 * imports + 12);
	fx_put32(ld + 40, strings_at);
	fx_put32(ld + LOADER_HEADER + 0, 0);  /* lib at the start of the strings */
	fx_put32(ld + LOADER_HEADER + 12, imports - 1);
	fx_put32(ld + LOADER_HEADER + 24, lib_len);  /* StdCLib after it */
	fx_put32(ld + LOADER_HEADER + 24 + 12, 1);
	fx_put32(ld + LOADER_HEADER + 24 + 16, imports - 1);
	memcpy(ld + strings_at, lib, lib_len);
	memcpy(ld + strings_at + lib_len, "StdCLib", 8);
	for (name_at = lib_len + 8, i = 0; i < imports; i++) {
		fx_put32(ld + LOADER_HEADER + 24 * LIBS + 4 * i, 0x02000000u | name_at);
		memcpy(ld + strings_at + name_at, names[i], strlen(names[i]) + 1);
		name_at += (uint32_t)strlen(names[i]) + 1;
	}
	rh = ld + LOADER_HEADER + 24 * LIBS + 4 * imports;
	fx_put16(rh, 1); fx_put32(rh + 4, relocs);  /* section 1, first block at 0 */
	fx_put16(rh + 12, (uint16_t)(0x4600 | (vectors - 1)));  /* RelocTVector8 */
	for (i = 0; i < imports; i++)
		fx_put16(rh + 14 + 2 * i, (uint16_t)(0x6000 + i));  /* RelocSmByImport i, the next TOC slot */
	return loader_at + loader_len;
}

static inline size_t fx_import_app_from(uint8_t *b, size_t cap, const char *lib, const uint32_t *code, unsigned code_words,
	uint32_t data_len, const char *const *names, unsigned imports, uint8_t **data)
{
	return fx_import_app_vectors(b, cap, lib, code, code_words, data_len, names, imports, 1, data);
}

static inline size_t fx_import_app(uint8_t *b, size_t cap, const uint32_t *code, unsigned code_words, uint32_t data_len,
	const char *const *names, unsigned imports, uint8_t **data)
{
	return fx_import_app_from(b, cap, "InterfaceLib", code, code_words, data_len, names, imports, data);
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


/* TOC slots of the setjmp fixture, in the data section */
enum { FX_SJ_SETJMP = 8, FX_SJ_LONGJMP = 12, FX_SJ_WRITE = 16, FX_SJ_PHASE = 20, FX_SJ_TARGET = 24,
	FX_SJ_MSG_A = 28, FX_SJ_MSG_B = 32, FX_SJ_MSG_C = 36, FX_SJ_MSG_D = 40, FX_SJ_MESSAGES = 48,
	FX_SJ_DATA_LEN = 56, FX_SJ_LOADER_LEN = 192,
	/* its loader section: the library, five symbols, one relocation header, ten relocation words, the names */
	FX_SJ_SYMBOLS = FX_LIB_TABLE + 24, FX_SJ_RELOC_HEADER = FX_SJ_SYMBOLS + 20, FX_SJ_RELOCS = FX_SJ_RELOC_HEADER + 12,
	FX_SJ_NAMES = FX_SJ_RELOCS + 20 };

/* ---- the setjmp fixture: StdCLib's __setjmp, longjmp, __C_phase and __target_for_exit ----
   A small assembler for the forms it needs, from the instruction formats of the Programming Environments manual:
   D form (primary opcode, two registers, a 16-bit immediate) and X form (opcode 31, three registers, extended
   opcode). rt is the RT or RS field and ra the RA field of the manual, for stores too. */
enum { FX_OP_ADDI = 14, FX_OP_ADDIS = 15, FX_OP_CMPWI = 11, FX_OP_ORI = 24, FX_OP_XORI = 26, FX_OP_XORIS = 27,
	FX_OP_LWZ = 32, FX_OP_STW = 36, FX_OP_STWU = 37, FX_OP_LFD = 50, FX_OP_STFD = 54, FX_XO_OR = 444, FX_XO_AND = 28, FX_XO_SUBF = 40,
	FX_TRAP = 0x7FE00008, FX_MFLR_R0 = 0x7C0802A6, FX_MTLR_R0 = 0x7C0803A6, FX_MTCTR_R0 = 0x7C0903A6,
	FX_BCTRL = 0x4E800421, FX_BLR = 0x4E800020 };

static uint32_t fx_d(unsigned op, unsigned rt, unsigned ra, int imm)
{
	return (uint32_t)op << 26 | (uint32_t)rt << 21 | (uint32_t)ra << 16 | ((uint32_t)imm & 0xFFFFu);
}

static uint32_t fx_x(unsigned xo, unsigned rt, unsigned ra, unsigned rb)
{
	return 31u << 26 | (uint32_t)rt << 21 | (uint32_t)ra << 16 | (uint32_t)rb << 11 | (uint32_t)xo << 1;
}

/* mtcrf fxm, rs (XFX form: the mask of CR fields, bit 0x80 for CR0) and mfcr rt */
static uint32_t fx_mtcrf(unsigned fxm, unsigned rs)
{
	return 31u << 26 | (uint32_t)rs << 21 | (uint32_t)fxm << 12 | 144u << 1;
}

static uint32_t fx_mfcr(unsigned rt)
{
	return 31u << 26 | (uint32_t)rt << 21 | 19u << 1;
}

/* fsub frD, frD, frD (A form, opcode 63, extended opcode 20): zero */
static uint32_t fx_fzero(unsigned f)
{
	return 63u << 26 | (uint32_t)f << 21 | (uint32_t)f << 16 | (uint32_t)f << 11 | 20u << 1;
}

struct fx_asm {
	uint32_t w[1024];
	unsigned n;
};

static unsigned fx_emit(struct fx_asm *a, uint32_t insn)
{
	if (a->n == sizeof a->w / sizeof a->w[0])
		abort();
	a->w[a->n] = insn;
	return a->n++;
}

/* A branch at index at, whose displacement field (the low bits of the word, 14 or 24 of them) is set to reach
   index to */
static void fx_branch_to(struct fx_asm *a, unsigned at, unsigned to, uint32_t field_mask)
{
	a->w[at] |= (uint32_t)((int)(to - at) * 4) & field_mask;
}

/* The call a CFM compiler emits to an import whose vector is in the TOC slot (r2 + slot): save r2 at 20(r1),
   load the entry and the callee's r2 from the vector, call (RT chapter 2). The caller restores r2 afterwards. */
static void fx_call(struct fx_asm *a, unsigned slot)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 12, 2, (int)slot));
	fx_emit(a, fx_d(FX_OP_STW, 2, 1, 20));
	fx_emit(a, fx_d(FX_OP_LWZ, 0, 12, 0));
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 12, 4));
	fx_emit(a, FX_MTCTR_R0);
	fx_emit(a, FX_BCTRL);
}

/* err (80(r1)) |= r0 */
static void fx_accumulate(struct fx_asm *a)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 12, 1, 80));
	fx_emit(a, fx_x(FX_XO_OR, 12, 12, 0));
	fx_emit(a, fx_d(FX_OP_STW, 12, 1, 80));
}

/* r0 = reg ^ want (zero if they are equal), then err |= r0 */
static void fx_expect(struct fx_asm *a, unsigned reg, unsigned want)
{
	fx_emit(a, fx_d(FX_OP_XORI, reg, 0, (int)want));
	fx_accumulate(a);
}

static void fx_write(struct fx_asm *a, unsigned message_slot)
{
	fx_emit(a, fx_d(FX_OP_ADDI, 3, 0, 1));
	fx_emit(a, fx_d(FX_OP_LWZ, 4, 2, (int)message_slot));
	fx_emit(a, fx_d(FX_OP_ADDI, 5, 0, 2));
	fx_call(a, FX_SJ_WRITE);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

/* After a call of __setjmp: err |= r2 - r31, r31 being the TOC that main kept. The call returns twice, and r2 is
   checked as the callee left it, before the caller's own restore from 20(r1) hides it. Then the restore. */
static void fx_after_setjmp(struct fx_asm *a)
{
	fx_emit(a, fx_x(FX_XO_SUBF, 0, 31, 2));
	fx_accumulate(a);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

/* r0 ^= 0x5E5E5E5E, then err |= r0: a word of the pattern is unchanged if the result is 0 */
static void fx_expect_pattern(struct fx_asm *a)
{
	fx_emit(a, fx_d(FX_OP_XORIS, 0, 0, 0x5E5E));
	fx_emit(a, fx_d(FX_OP_XORI, 0, 0, 0x5E5E));
	fx_accumulate(a);
}

/* The pattern in a nonvolatile floating point register: loaded before the setjmp from the canary words (72(r1)),
   zeroed by deep, and what it holds after the second return is compared with the pattern's upper word */
static const unsigned fx_fprs[4] = { 14, 22, 30, 31 };

/* The frame of main (112 bytes): 48 the count of the second longjmp, 52 the loop counter, 56 a scratch double, 64 the
   jmp_buf (a word: __setjmp may use no more than 4 bytes), 68, 72 and 76 the canary (the pattern 0x5E5E5E5E), 80 err
   (the OR of everything that went wrong), 84 and 88 r30 and r31 of the caller. */

/* main, then deep (the routine that calls longjmp from a deeper frame). The data section is main's vector at 0, then
   TOC slots for __setjmp (8), longjmp (12), write (16), &__C_phase (20), &__target_for_exit (24) and the messages
   "A\n", "B\n", "C\n", "D\n" (28 to 40, at 48 to 54). main returns the OR of what went wrong, 0 if all was right:
   1. a jmp_buf of 4 bytes on the stack (the canary words follow it), set 70 times (the runtime's table has 64 slots,
      so a slot per call would run out): setjmp returns 0, deep (r13, r20, r29 to r31, f14, f22, f30, f31 and CR2 to CR4 clobbered, a frame
      deeper) calls longjmp(buf, 7), setjmp returns 7 with r1 as it was, r13, r20, r30, f14, f22, f30, f31 and CR2 to CR4 as they
      were at the setjmp, the canary intact, and r2 the caller's TOC at each return;
   2. __C_phase is 0 and writable; setjmp on __target_for_exit, then longjmp(__target_for_exit, 0): setjmp returns
      1 (a value of 0 becomes 1) and __C_phase still holds what was stored. Output: "A\nB\nC\nD\n". */
static unsigned fx_setjmp_main(struct fx_asm *a)
{
	unsigned i, second, p2second, again, p2guard, deep_call, deep_at;

	fx_emit(a, FX_MFLR_R0);
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(a, fx_d(FX_OP_STWU, 1, 1, -112));
	fx_emit(a, fx_d(FX_OP_STW, 31, 1, 88));
	fx_emit(a, fx_d(FX_OP_STW, 30, 1, 84));
	fx_emit(a, fx_d(FX_OP_STW, 13, 1, 92));
	fx_emit(a, fx_d(FX_OP_STW, 20, 1, 96));
	fx_emit(a, fx_x(FX_XO_OR, 2, 31, 2));  /* mr r31, r2 */
	fx_emit(a, fx_d(FX_OP_ADDI, 0, 0, 0));
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 80));
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 48));
	fx_emit(a, fx_d(FX_OP_ADDIS, 0, 0, 0x5E5E));
	fx_emit(a, fx_d(FX_OP_ORI, 0, 0, 0x5E5E));
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 68));
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 72));
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 76));
	for (i = 0; i < 4; i++)
		fx_emit(a, fx_d(FX_OP_LFD, fx_fprs[i], 1, 72));
	fx_emit(a, fx_d(FX_OP_ADDI, 13, 0, 0x1313));  /* the first and a middle one of the registers r13 to r31 */
	fx_emit(a, fx_d(FX_OP_ADDI, 20, 0, 0x2020));
	fx_emit(a, fx_d(FX_OP_ADDIS, 0, 0, 0x00A5));  /* CR2 = 0xA, CR3 = 0x5, CR4 = 0xC */
	fx_emit(a, fx_d(FX_OP_ORI, 0, 0, 0xC000));
	fx_emit(a, fx_mtcrf(0x38, 0));
	fx_emit(a, fx_d(FX_OP_ADDI, 0, 0, 70));
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 52));
	again = fx_emit(a, fx_d(FX_OP_ADDI, 3, 1, 64));
	fx_call(a, FX_SJ_SETJMP);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(a, fx_d(FX_OP_LWZ, 11, 1, 52));
	fx_emit(a, fx_d(FX_OP_ADDI, 11, 11, -1));
	fx_emit(a, fx_d(FX_OP_STW, 11, 1, 52));
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 11, 0));
	fx_branch_to(a, fx_emit(a, 0x40820000), again, 0xFFFC);  /* bne again */
	fx_emit(a, fx_d(FX_OP_ADDI, 30, 0, 5));
	fx_emit(a, fx_d(FX_OP_ADDI, 3, 1, 64));
	fx_call(a, FX_SJ_SETJMP);
	fx_after_setjmp(a);
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 3, 0));
	second = fx_emit(a, 0x40820000);  /* bne second */
	fx_emit(a, fx_d(FX_OP_ADDI, 30, 0, 99));
	fx_write(a, FX_SJ_MSG_A);
	fx_emit(a, fx_d(FX_OP_ADDI, 3, 1, 64));
	fx_emit(a, fx_d(FX_OP_ADDI, 4, 0, 7));
	deep_call = fx_emit(a, 0x48000001);  /* bl deep */
	fx_emit(a, FX_TRAP);
	fx_branch_to(a, second, a->n, 0xFFFC);
	fx_expect(a, 3, 7);
	fx_expect(a, 30, 5);
	fx_expect(a, 13, 0x1313);
	fx_expect(a, 20, 0x2020);
	for (i = 68; i <= 76; i += 4) {
		fx_emit(a, fx_d(FX_OP_LWZ, 0, 1, (int)i));
		fx_expect_pattern(a);
	}
	for (i = 0; i < 4; i++) {
		fx_emit(a, fx_d(FX_OP_STFD, fx_fprs[i], 1, 56));
		fx_emit(a, fx_d(FX_OP_LWZ, 0, 1, 56));
		fx_expect_pattern(a);
	}
	fx_emit(a, fx_mfcr(0));
	fx_emit(a, fx_d(FX_OP_ADDIS, 11, 0, 0x00FF));
	fx_emit(a, fx_d(FX_OP_ORI, 11, 11, 0xF000));
	fx_emit(a, fx_x(FX_XO_AND, 0, 0, 11));
	fx_emit(a, fx_d(FX_OP_XORIS, 0, 0, 0x00A5));
	fx_emit(a, fx_d(FX_OP_XORI, 0, 0, 0xC000));
	fx_accumulate(a);
	fx_write(a, FX_SJ_MSG_B);
	fx_emit(a, fx_d(FX_OP_LWZ, 11, 2, FX_SJ_PHASE));
	fx_emit(a, fx_d(FX_OP_LWZ, 0, 11, 0));
	fx_accumulate(a);
	fx_emit(a, fx_d(FX_OP_ADDI, 0, 0, 3));
	fx_emit(a, fx_d(FX_OP_STW, 0, 11, 0));
	fx_emit(a, fx_d(FX_OP_LWZ, 3, 2, FX_SJ_TARGET));
	fx_call(a, FX_SJ_SETJMP);
	fx_after_setjmp(a);
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 3, 0));
	p2second = fx_emit(a, 0x40820000);  /* bne p2second */
	fx_emit(a, fx_d(FX_OP_LWZ, 11, 1, 48));  /* a second visit means longjmp returned 0 for 0: stop, with err set */
	fx_emit(a, fx_d(FX_OP_ADDI, 11, 11, 1));
	fx_emit(a, fx_d(FX_OP_STW, 11, 1, 48));
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 11, 1));
	p2guard = fx_emit(a, 0x41810000);  /* bgt p2second */
	fx_write(a, FX_SJ_MSG_C);
	fx_emit(a, fx_d(FX_OP_LWZ, 3, 2, FX_SJ_TARGET));
	fx_emit(a, fx_d(FX_OP_ADDI, 4, 0, 0));
	fx_call(a, FX_SJ_LONGJMP);
	fx_emit(a, FX_TRAP);
	fx_branch_to(a, p2second, a->n, 0xFFFC);
	fx_branch_to(a, p2guard, a->n, 0xFFFC);
	fx_expect(a, 3, 1);
	fx_emit(a, fx_d(FX_OP_LWZ, 11, 2, FX_SJ_PHASE));
	fx_emit(a, fx_d(FX_OP_LWZ, 0, 11, 0));
	fx_emit(a, fx_d(FX_OP_XORI, 0, 0, 3));
	fx_accumulate(a);
	fx_write(a, FX_SJ_MSG_D);
	fx_emit(a, fx_d(FX_OP_LWZ, 3, 1, 80));
	fx_emit(a, fx_d(FX_OP_LWZ, 30, 1, 84));
	fx_emit(a, fx_d(FX_OP_LWZ, 31, 1, 88));
	fx_emit(a, fx_d(FX_OP_LWZ, 13, 1, 92));
	fx_emit(a, fx_d(FX_OP_LWZ, 20, 1, 96));
	fx_emit(a, fx_d(FX_OP_ADDI, 1, 1, 112));
	fx_emit(a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(a, FX_MTLR_R0);
	fx_emit(a, FX_BLR);
	deep_at = a->n;
	fx_emit(a, FX_MFLR_R0);
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(a, fx_d(FX_OP_ADDI, 30, 0, 0x1111));
	fx_emit(a, fx_d(FX_OP_ADDI, 31, 0, 0x2222));
	fx_emit(a, fx_d(FX_OP_ADDI, 29, 0, 0x3333));
	fx_emit(a, fx_d(FX_OP_ADDI, 13, 0, 1));
	fx_emit(a, fx_d(FX_OP_ADDI, 20, 0, 2));
	for (i = 0; i < 4; i++)
		fx_emit(a, fx_fzero(fx_fprs[i]));
	fx_emit(a, fx_d(FX_OP_ADDI, 0, 0, 0));
	fx_emit(a, fx_mtcrf(0x38, 0));
	fx_call(a, FX_SJ_LONGJMP);
	fx_emit(a, FX_TRAP);
	fx_branch_to(a, deep_call, deep_at, 0x03FFFFFC);
	return a->n;
}

/* longjmp on a jmp_buf that __setjmp never filled must trap and not jump: mode 0 gives the buffer a word that is no
   slot of the table, mode 1 the address of slot 0 (the table starts 3840 bytes after __target_for_exit), which is a
   slot but has another key. If the call returns, main writes "Y\n" and returns 0. */
static unsigned fx_foreign_main(struct fx_asm *a, int in_table)
{
	fx_emit(a, FX_MFLR_R0);
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(a, fx_d(FX_OP_STWU, 1, 1, -96));
	if (in_table) {
		fx_emit(a, fx_d(FX_OP_LWZ, 11, 2, FX_SJ_TARGET));
		fx_emit(a, fx_d(FX_OP_ADDI, 11, 11, 3840));
	} else {
		fx_emit(a, fx_d(FX_OP_ADDI, 11, 0, 0x1234));
	}
	fx_emit(a, fx_d(FX_OP_STW, 11, 1, 64));
	fx_emit(a, fx_d(FX_OP_ADDI, 3, 1, 64));
	fx_emit(a, fx_d(FX_OP_ADDI, 4, 0, 1));
	fx_call(a, FX_SJ_LONGJMP);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_write(a, FX_SJ_MSG_A);
	fx_emit(a, fx_d(FX_OP_ADDI, 3, 0, 0));
	fx_emit(a, fx_d(FX_OP_ADDI, 1, 1, 96));
	fx_emit(a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(a, FX_MTLR_R0);
	fx_emit(a, FX_BLR);
	return a->n;
}

/* 65 setjmps on 65 distinct 4-byte jmp_bufs: the runtime has 64 slots, so exactly 64 return (each writes "A\n") and the 65th
   traps. If all returned, main writes "B\n" and returns 0. */
static unsigned fx_slots_main(struct fx_asm *a)
{
	unsigned loop;

	fx_emit(a, FX_MFLR_R0);
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(a, fx_d(FX_OP_STWU, 1, 1, -400));
	fx_emit(a, fx_d(FX_OP_ADDI, 0, 0, 65));
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 48));
	fx_emit(a, fx_d(FX_OP_ADDI, 0, 1, 64));
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 52));
	loop = fx_emit(a, fx_d(FX_OP_LWZ, 3, 1, 52));
	fx_call(a, FX_SJ_SETJMP);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_write(a, FX_SJ_MSG_A);
	fx_emit(a, fx_d(FX_OP_LWZ, 11, 1, 52));
	fx_emit(a, fx_d(FX_OP_ADDI, 11, 11, 4));
	fx_emit(a, fx_d(FX_OP_STW, 11, 1, 52));
	fx_emit(a, fx_d(FX_OP_LWZ, 11, 1, 48));
	fx_emit(a, fx_d(FX_OP_ADDI, 11, 11, -1));
	fx_emit(a, fx_d(FX_OP_STW, 11, 1, 48));
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 11, 0));
	fx_branch_to(a, fx_emit(a, 0x40820000), loop, 0xFFFC);  /* bne loop */
	fx_write(a, FX_SJ_MSG_B);
	fx_emit(a, fx_d(FX_OP_ADDI, 3, 0, 0));
	fx_emit(a, fx_d(FX_OP_ADDI, 1, 1, 400));
	fx_emit(a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(a, FX_MTLR_R0);
	fx_emit(a, FX_BLR);
	return a->n;
}

/* setjmp, the two foreign-buffer fixtures and slots: the code of fx_setjmp_main or fx_foreign_main, with StdCLib's __setjmp, longjmp, write (class 2), __C_phase and
   __target_for_exit (class 1) imported. Relocations: main's vector, the five imports into the slots from 8 on, the
   data section's address into the four message slots. */
static size_t fx_setjmp(uint8_t *b, int which)
{
	static const char names[] = "StdCLib\0__setjmp\0longjmp\0write\0__C_phase\0__target_for_exit";
	_Static_assert(sizeof "StdCLib\0__setjmp\0longjmp\0write\0__C_phase\0__target_for_exit" <= FX_SJ_LOADER_LEN - FX_SJ_NAMES,
		"the names fit the loader section");
	static const uint32_t symbols[5] = { 0x02000000u | 8, 0x02000000u | 17, 0x02000000u | 25, 0x01000000u | 31,
		0x01000000u | 41 };
	struct fx_asm a;
	uint32_t code_len, data_at, loader_at;
	uint8_t *ld, *data;
	unsigned i;

	memset(&a, 0, sizeof a);
	code_len = (which == 0 ? fx_setjmp_main(&a) : which == 3 ? fx_slots_main(&a) : fx_foreign_main(&a, which == 2)) * 4;
	if (FX_CODE_AT + code_len + FX_SJ_DATA_LEN + FX_SJ_LOADER_LEN > FX_MAX)
		return 0;
	data_at = FX_CODE_AT + code_len;
	loader_at = data_at + FX_SJ_DATA_LEN;
	memset(b, 0, loader_at + FX_SJ_LOADER_LEN);
	memcpy(b, "Joy!peffpwpc", 12);
	fx_put32(b + 12, 1);
	fx_put16(b + 32, 3); fx_put16(b + 34, 2);
	fx_section(b, 0, code_len, code_len, FX_CODE_AT, 0, 1);
	fx_section(b, 1, FX_SJ_DATA_LEN, FX_SJ_DATA_LEN, data_at, 1, 1);
	fx_section(b, 2, 0, FX_SJ_LOADER_LEN, loader_at, 4, 0);
	for (i = 0; i < a.n; i++)
		fx_put32(b + FX_CODE_AT + 4 * i, a.w[i]);
	data = b + data_at;
	for (i = 0; i < 4; i++)
		fx_put32(data + FX_SJ_MSG_A + 4 * i, FX_SJ_MESSAGES + 2 * i);
	memcpy(data + FX_SJ_MESSAGES, "A\nB\nC\nD\n", 8);
	ld = b + loader_at;
	fx_put32(ld, 1);  /* mainSection 1, mainOffset 0 */
	fx_put32(ld + 8, (uint32_t)-1); fx_put32(ld + 16, (uint32_t)-1);  /* no init, no term */
	fx_put32(ld + 24, 1); fx_put32(ld + 28, 5);  /* one library, five imported symbols */
	fx_put32(ld + 32, 1); fx_put32(ld + 36, FX_SJ_RELOCS);
	fx_put32(ld + 40, FX_SJ_NAMES);
	fx_put32(ld + FX_LIB_TABLE + 12, 5);
	for (i = 0; i < 5; i++)
		fx_put32(ld + FX_SJ_SYMBOLS + 4 * i, symbols[i]);
	fx_put16(ld + FX_SJ_RELOC_HEADER, 1); fx_put32(ld + FX_SJ_RELOC_HEADER + 4, 10);
	fx_put16(ld + FX_SJ_RELOCS, 0x4600);  /* RelocTVector8, one vector */
	for (i = 0; i < 5; i++)
		fx_put16(ld + FX_SJ_RELOCS + 2 + 2 * i, (uint16_t)(0x6000 + i));  /* RelocSmByImport */
	for (i = 0; i < 4; i++)
		fx_put16(ld + FX_SJ_RELOCS + 12 + 2 * i, 0x6601);  /* RelocSmBySection, section 1 */
	memcpy(ld + FX_SJ_NAMES, names, sizeof names);
	return loader_at + FX_SJ_LOADER_LEN;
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
	if (strcmp(name, "setjmp") == 0)
		return fx_setjmp(buf, 0);
	if (strcmp(name, "foreign-range") == 0)
		return fx_setjmp(buf, 1);
	if (strcmp(name, "foreign-key") == 0)
		return fx_setjmp(buf, 2);
	if (strcmp(name, "slots") == 0)
		return fx_setjmp(buf, 3);
	if (strcmp(name, "lifecycle") == 0 || strcmp(name, "init-fails") == 0)
		return fx_lifecycle(buf, strcmp(name, "init-fails") == 0);
	return 0;
}

#endif
