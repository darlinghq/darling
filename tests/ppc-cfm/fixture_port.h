/* SPDX-License-Identifier: GPL-3.0-only */
/* The port fixture: a PEF application that reads its own `qd.thePort` after each call that changes the current port.
   Built byte by byte like the fixtures of fixture.h (same references; the PowerPC words are our own encodings of the
   D, X and XL forms). Its main calls InitGraf(&qd.thePort), InitCursor, SetPort and SetGWorld from InterfaceLib, each
   with a fixed argument, and after every call copies the word at qd.thePort into a log. It then writes the four log
   words to file 1 with StdCLib's write and returns 0 if write returned 16 and r2 came back. (CarbonLib has no Mach-O
   image to find yet, cfm_library_path, so its two wrappers are checked only by check_bridge.c.) */
#ifndef FIXTURE_PORT_H
#define FIXTURE_PORT_H

#include "fixture_classic.h"

enum {
	FXP_STEPS = 4,
	FXP_IMPORTS = FXP_STEPS + 1,  /* the four calls, then write */
	FXP_LIBS = 2,
	FXP_RELOC_COUNT = 1 + FXP_IMPORTS,
	FXP_MAX_CODE_WORDS = 96,
	FXP_QD_AT = 40,               /* the record in the data section, after the TOC slots at 8 */
	FXP_THEPORT_AT = FXP_QD_AT + 126,
	FXP_LOG_AT = 176,             /* the log: four words */
	FXP_LOG_LEN = 4 * FXP_STEPS,
	FXP_DATA_LEN = 208,
	/* the arguments of SetPort and SetGWorld (and its device) */
	FXP_SET_PORT_ARG = 0x1111, FXP_SET_GWORLD_ARG = 0x2222, FXP_SET_GWORLD_DEVICE = 0x3333,
};

static const char *const fxp_names[FXP_IMPORTS] = { "InitGraf", "InitCursor", "SetPort", "SetGWorld",
	"write" };
/* The imports of each library, in order; the names of the libraries are at the start of the loader strings */
static const char *const fxp_libs[FXP_LIBS] = { "InterfaceLib", "StdCLib" };
static const unsigned fxp_lib_counts[FXP_LIBS] = { 4, 1 };

/* Returns the length of the fixture, 0 if it does not fit. bctrl[n] is the code word index of the bctrl of call n. */
static size_t fx_port(uint8_t *b, unsigned bctrl[FXP_STEPS])
{
	uint32_t code[FXP_MAX_CODE_WORDS] = { 0 };
	uint32_t at = 0, code_len, data_at, loader_at, strings_at, names_at = 0, name_at, loader_len, names_len = 0;
	uint8_t *ld, *rh;
	unsigned i, step, first;

	code[at++] = 0x7C0802A6; /* mflr  r0 */
	code[at++] = 0x90010008; /* stw   r0, 8(r1) */
	code[at++] = 0x9421FFC0; /* stwu  r1, -64(r1) */
	code[at++] = 0x93E1003C; /* stw   r31, 60(r1) */
	code[at++] = 0x7C5F1378; /* mr    r31, r2 */
	for (step = 0; step < FXP_STEPS; step++) {
		switch (step) {
		case 0: code[at++] = 0x38620000u | FXP_THEPORT_AT; break;  /* addi r3, r2, thePort */
		case 2: code[at++] = 0x38600000u | FXP_SET_PORT_ARG; break;  /* li r3, arg */
		case 3:
			code[at++] = 0x38600000u | FXP_SET_GWORLD_ARG;
			code[at++] = 0x38800000u | FXP_SET_GWORLD_DEVICE;  /* li r4, device */
			break;
		}
		bctrl[step] = at + 5;
		at = fxc_call(code, at, step);
		code[at++] = 0x80020000u | FXP_THEPORT_AT;  /* lwz r0, thePort(r2) */
		code[at++] = 0x90020000u | (FXP_LOG_AT + 4 * step);  /* stw r0, log+4n(r2) */
	}
	code[at++] = 0x38600001;  /* li r3, 1 */
	code[at++] = 0x38820000u | FXP_LOG_AT;  /* addi r4, r2, log */
	code[at++] = 0x38A00000u | FXP_LOG_LEN;  /* li r5, 16 */
	at = fxc_call(code, at, FXP_STEPS);
	code[at++] = 0x68630000u | FXP_LOG_LEN;  /* xori r3, r3, 16 */
	code[at++] = 0x7C02F800; /* cmpw  r2, r31 */
	code[at++] = 0x41820008; /* beq   .+8 */
	code[at++] = 0x60630001; /* ori   r3, r3, 1 */
	code[at++] = 0x83E1003C; /* lwz   r31, 60(r1) */
	code[at++] = 0x38210040; /* addi  r1, r1, 64 */
	code[at++] = 0x80010008; /* lwz   r0, 8(r1) */
	code[at++] = 0x7C0803A6; /* mtlr  r0 */
	code[at++] = 0x4E800020; /* blr */
	if (at > FXP_MAX_CODE_WORDS - 1)
		return 0;
	code_len = 4 * (at + (at & 1));  /* a whole number of 8-byte units */

	for (i = 0; i < FXP_LIBS; i++)
		names_at += (uint32_t)strlen(fxp_libs[i]) + 1;
	for (i = 0; i < FXP_IMPORTS; i++)
		names_len += (uint32_t)strlen(fxp_names[i]) + 1;
	strings_at = FXC_LOADER_HEADER + 24 * FXP_LIBS + 4 * FXP_IMPORTS + 12 + 2 * FXP_RELOC_COUNT;
	loader_len = strings_at + names_at + names_len;
	data_at = FX_CODE_AT + code_len;
	loader_at = data_at + FXP_DATA_LEN;
	if (loader_at + loader_len > FX_MAX)
		return 0;
	memset(b, 0, loader_at + loader_len);
	memcpy(b, "Joy!peffpwpc", 12);
	fx_put32(b + 12, 1);
	fx_put16(b + 32, 3); fx_put16(b + 34, 2);
	fx_section(b, 0, code_len, code_len, FX_CODE_AT, 0, 1);
	fx_section(b, 1, FXP_DATA_LEN, FXP_DATA_LEN, data_at, 1, 1);
	fx_section(b, 2, 0, loader_len, loader_at, 4, 0);
	for (i = 0; i < at; i++)
		fx_put32(b + FX_CODE_AT + 4 * i, code[i]);

	ld = b + loader_at;
	fx_put32(ld, 1);  /* mainSection 1, mainOffset 0: main's vector {code 0, data 0} is the first 8 data bytes */
	fx_put32(ld + 8, (uint32_t)-1); fx_put32(ld + 16, (uint32_t)-1);  /* no init, no term */
	fx_put32(ld + 24, FXP_LIBS); fx_put32(ld + 28, FXP_IMPORTS);
	fx_put32(ld + 32, 1);
	fx_put32(ld + 36, FXC_LOADER_HEADER + 24 * FXP_LIBS + 4 * FXP_IMPORTS + 12);
	fx_put32(ld + 40, strings_at);
	for (name_at = 0, first = 0, i = 0; i < FXP_LIBS; i++) {
		uint8_t *lib = ld + FXC_LOADER_HEADER + 24 * i;

		fx_put32(lib, name_at);
		fx_put32(lib + 12, fxp_lib_counts[i]);
		fx_put32(lib + 16, first);
		memcpy(ld + strings_at + name_at, fxp_libs[i], strlen(fxp_libs[i]) + 1);
		name_at += (uint32_t)strlen(fxp_libs[i]) + 1;
		first += fxp_lib_counts[i];
	}
	for (i = 0; i < FXP_IMPORTS; i++) {
		fx_put32(ld + FXC_LOADER_HEADER + 24 * FXP_LIBS + 4 * i, 0x02000000u | name_at);
		memcpy(ld + strings_at + name_at, fxp_names[i], strlen(fxp_names[i]) + 1);
		name_at += (uint32_t)strlen(fxp_names[i]) + 1;
	}
	rh = ld + FXC_LOADER_HEADER + 24 * FXP_LIBS + 4 * FXP_IMPORTS;
	fx_put16(rh, 1); fx_put32(rh + 4, FXP_RELOC_COUNT);  /* section 1, first block at 0 */
	fx_put16(rh + 12, 0x4600);  /* RelocTVector8, one vector */
	for (i = 0; i < FXP_IMPORTS; i++)
		fx_put16(rh + 14 + 2 * i, (uint16_t)(0x6000 + i));  /* RelocSmByImport i, the next TOC slot */
	return loader_at + loader_len;
}

#endif
