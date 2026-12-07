/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic-init fixture: a PEF application as a classic Mac OS program starts, built byte by byte like the
   fixtures of fixture.h (same references; the PowerPC words are our own encodings of the D, X and XL forms).
   Its main calls, from InterfaceLib, InitGraf(&qd.thePort), InitFonts, InitWindows, InitMenus, InitDialogs(NIL),
   MaxApplZone and InitCursor (Inside Macintosh: Imaging With QuickDraw, Listing 2-1 gives InitGraf, InitFonts,
   InitWindows and the managers' own calls; MaxApplZone and InitCursor come last here), then writes its 206-byte
   QuickDraw globals record to file 1 with StdCLib's write and returns 0 if write returned 206. */
#ifndef FIXTURE_CLASSIC_H
#define FIXTURE_CLASSIC_H

#include "fixture.h"

enum {
	FXC_MAX = 1024,
	FXC_IMPORTS = 8,
	FXC_CODE_WORDS = 75, FXC_CODE_LEN = 4 * FXC_CODE_WORDS + 4,  /* a whole number of 8-byte units */
	FXC_QD_AT = 48,       /* the record in the data section: 76 private bytes, then randSeed at 124 */
	FXC_QD_LEN = 206,
	FXC_THEPORT_AT = FXC_QD_AT + FXC_QD_LEN - 4,
	FXC_DATA_LEN = 256,
	FXC_SLOTS_AT = 8,     /* the TOC slots of the eight imports */
	/* word indexes in the code: InitGraf's "addi r3,r2,thePort", and InitCursor's bctrl */
	FXC_INITGRAF_ADDI = 5,
	FXC_INITCURSOR_BCTRL = 54,
	FXC_CALL_WORDS = 7,
	FXC_LOADER_HEADER = 56, FXC_LIBS = 2, FXC_RELOC_COUNT = 9,
};

/* the imports, in the order of the symbol table: the first seven from InterfaceLib, then StdCLib's write */
static const char *const fxc_names[FXC_IMPORTS] = { "InitGraf", "InitFonts", "InitWindows", "InitMenus",
	"InitDialogs", "MaxApplZone", "InitCursor", "write" };

static uint32_t fxc_call(uint32_t *code, unsigned at, unsigned slot)
{
	static const uint32_t seq[FXC_CALL_WORDS] = {
		0x81820000, /* lwz   r12, slot(r2) */
		0x90410014, /* stw   r2, 20(r1) */
		0x800C0000, /* lwz   r0, 0(r12) */
		0x804C0004, /* lwz   r2, 4(r12) */
		0x7C0903A6, /* mtctr r0 */
		0x4E800421, /* bctrl */
		0x80410014, /* lwz   r2, 20(r1) */
	};
	unsigned i;

	for (i = 0; i < FXC_CALL_WORDS; i++)
		code[at + i] = seq[i];
	code[at] |= FXC_SLOTS_AT + 4 * slot;
	return at + FXC_CALL_WORDS;
}

/* Returns the length of the fixture */
static size_t fx_classic_init(uint8_t *b)
{
	uint32_t code[FXC_CODE_WORDS + 1] = { 0 }, data_at = FX_CODE_AT + FXC_CODE_LEN, loader_at = data_at + FXC_DATA_LEN;
	uint32_t strings_at = FXC_LOADER_HEADER + 24 * FXC_LIBS + 4 * FXC_IMPORTS + 12 + 2 * FXC_RELOC_COUNT;
	uint32_t name_at, at = 0, names_len = 0, loader_len;
	uint8_t *ld, *data;
	unsigned i, slot;

	/* code: prologue as in the hello fixture (r31 keeps r2), the calls, the check of write's result and r2 */
	code[at++] = 0x7C0802A6; /* mflr  r0 */
	code[at++] = 0x90010008; /* stw   r0, 8(r1) */
	code[at++] = 0x9421FFC0; /* stwu  r1, -64(r1) */
	code[at++] = 0x93E1003C; /* stw   r31, 60(r1) */
	code[at++] = 0x7C5F1378; /* mr    r31, r2 */
	for (slot = 0; slot < FXC_IMPORTS; slot++) {
		if (slot == 0)
			code[at++] = 0x38620000u | FXC_THEPORT_AT;  /* addi r3, r2, thePort */
		else if (slot == 4)
			code[at++] = 0x38600000;  /* li r3, 0 */
		else if (slot == 7) {
			code[at++] = 0x38600001;  /* li r3, 1 */
			code[at++] = 0x38820000u | FXC_QD_AT;  /* addi r4, r2, qd */
			code[at++] = 0x38A00000u | FXC_QD_LEN;  /* li r5, 206 */
		}
		at = fxc_call(code, at, slot);
	}
	code[at++] = 0x68630000u | FXC_QD_LEN;  /* xori r3, r3, 206 */
	code[at++] = 0x7C02F800; /* cmpw  r2, r31 */
	code[at++] = 0x41820008; /* beq   .+8 */
	code[at++] = 0x60630001; /* ori   r3, r3, 1 */
	code[at++] = 0x83E1003C; /* lwz   r31, 60(r1) */
	code[at++] = 0x38210040; /* addi  r1, r1, 64 */
	code[at++] = 0x80010008; /* lwz   r0, 8(r1) */
	code[at++] = 0x7C0803A6; /* mtlr  r0 */
	code[at++] = 0x4E800020; /* blr */
	if (at != FXC_CODE_WORDS)
		return 0;

	for (i = 0; i < FXC_IMPORTS; i++)
		names_len += (uint32_t)strlen(fxc_names[i]) + 1;
	loader_len = strings_at + 13 + 8 + names_len;
	if (FX_CODE_AT + FXC_CODE_LEN + FXC_DATA_LEN + loader_len > FXC_MAX)
		return 0;
	memset(b, 0, FX_CODE_AT + FXC_CODE_LEN + FXC_DATA_LEN + loader_len);
	memcpy(b, "Joy!peffpwpc", 12);
	fx_put32(b + 12, 1);
	fx_put16(b + 32, 3); fx_put16(b + 34, 2);
	fx_section(b, 0, FXC_CODE_LEN, FXC_CODE_LEN, FX_CODE_AT, 0, 1);
	fx_section(b, 1, FXC_DATA_LEN, FXC_DATA_LEN, data_at, 1, 1);
	fx_section(b, 2, 0, loader_len, loader_at, 4, 0);
	for (i = 0; i < FXC_CODE_WORDS; i++)
		fx_put32(b + FX_CODE_AT + 4 * i, code[i]);

	data = b + data_at;
	fx_put32(data, 0);  /* main's vector {code 0, data 0}, relocated by RelocTVector8 */

	ld = b + loader_at;
	fx_put32(ld, 1);  /* mainSection 1, mainOffset 0 */
	fx_put32(ld + 8, (uint32_t)-1); fx_put32(ld + 16, (uint32_t)-1);  /* no init, no term */
	fx_put32(ld + 24, FXC_LIBS); fx_put32(ld + 28, FXC_IMPORTS);
	fx_put32(ld + 32, 1);
	fx_put32(ld + 36, FXC_LOADER_HEADER + 24 * FXC_LIBS + 4 * FXC_IMPORTS + 12);
	fx_put32(ld + 40, strings_at);
	fx_put32(ld + FXC_LOADER_HEADER + 0, 0);  /* InterfaceLib at the start of the strings */
	fx_put32(ld + FXC_LOADER_HEADER + 12, FXC_IMPORTS - 1);
	fx_put32(ld + FXC_LOADER_HEADER + 24, 13);  /* StdCLib after it */
	fx_put32(ld + FXC_LOADER_HEADER + 24 + 12, 1);
	fx_put32(ld + FXC_LOADER_HEADER + 24 + 16, FXC_IMPORTS - 1);
	memcpy(ld + strings_at, "InterfaceLib", 13);
	memcpy(ld + strings_at + 13, "StdCLib", 8);
	for (name_at = 21, i = 0; i < FXC_IMPORTS; i++) {
		fx_put32(ld + FXC_LOADER_HEADER + 24 * FXC_LIBS + 4 * i, 0x02000000u | name_at);
		memcpy(ld + strings_at + name_at, fxc_names[i], strlen(fxc_names[i]) + 1);
		name_at += (uint32_t)strlen(fxc_names[i]) + 1;
	}
	{
		uint8_t *rh = ld + FXC_LOADER_HEADER + 24 * FXC_LIBS + 4 * FXC_IMPORTS;

		fx_put16(rh, 1); fx_put32(rh + 4, FXC_RELOC_COUNT);  /* section 1, first block at 0 */
		fx_put16(rh + 12, 0x4600);  /* RelocTVector8, one vector */
		for (i = 0; i < FXC_IMPORTS; i++)
			fx_put16(rh + 14 + 2 * i, (uint16_t)(0x6000 + i));  /* RelocSmByImport i, the next TOC slot */
	}
	return FX_CODE_AT + FXC_CODE_LEN + FXC_DATA_LEN + loader_len;
}

#endif
