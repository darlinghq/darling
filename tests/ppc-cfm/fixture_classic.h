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
	FXC_CODE_WORDS = 75,
	FXC_QD_AT = 48,       /* the record in the data section: 76 private bytes, then randSeed at 124 */
	FXC_QD_LEN = 206,
	FXC_THEPORT_AT = FXC_QD_AT + FXC_QD_LEN - 4,
	FXC_DATA_LEN = 256,
	FXC_SLOTS_AT = 8,     /* the TOC slots of the eight imports */
	/* word indexes in the code: InitGraf's "addi r3,r2,thePort", and InitCursor's bctrl */
	FXC_INITGRAF_ADDI = 5,
	FXC_INITCURSOR_BCTRL = 54,
	FXC_CALL_WORDS = 7,
	FXC_LOADER_HEADER = 56,  /* the loader header's size, which fixture_port.h shares */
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
	uint32_t code[FXC_CODE_WORDS] = { 0 }, at = 0;
	uint8_t *data;
	unsigned slot;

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

	return fx_import_app(b, FXC_MAX, code, FXC_CODE_WORDS, FXC_DATA_LEN, fxc_names, FXC_IMPORTS, &data);
}

#endif
