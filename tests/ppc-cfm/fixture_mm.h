/* SPDX-License-Identifier: GPL-3.0-only */
/* The Mixed Mode fixture of LaunchCFMApp, built like fixture.h (same references, same encodings of our own; the
   words were assembled from our own text with the ppc toolchain's as). A classic application's view of Mixed Mode: main
   makes a routine descriptor for a PEF procedure with NewRoutineDescriptor (imported from InterfaceLib) and calls it with
   CallUniversalProc (also imported). Plain C, host or guest. */
#ifndef FIXTURE_MM_H
#define FIXTURE_MM_H

#include "fixture.h"

/* uppProcInfo of proc: kCStackBased | RESULT_SIZE(4) | STACK_ROUTINE_PARAMETER(1, 4) | STACK_ROUTINE_PARAMETER(2, 4) */
enum { FX_MM_PROCINFO = 0x3F1, FX_MM_ARG_A = 30, FX_MM_ARG_B = 12, FX_MM_BIAS = 1000, FX_MM_ISA_WORD = 8 };

/* main (words 0 to 44) and proc (45 to 48, at byte 180). main: r31 = r2; desc = NewRoutineDescriptor(&proc's vector,
   0x3F1, 1) through the import at 16(r2); r = CallUniversalProc(desc, 0x3F1, 30, 12) through 20(r2); returns 0 if r is
   1018, desc is neither NULL nor the vector's address and r2 is as it was, else 1. proc(a, b) = a - b + 1000, the
   constant from 28(r2), so it is right only if its r2 is the data section. Word 8 is "li r5,ISA". */
static const uint32_t fx_mm_code[49] = {
	0x7C0802A6, 0x90010008, 0x9421FFC0, 0x93E1003C, 0x93C10038, 0x7C5F1378, 0x80620018, 0x388003F1, 0x38A00001, 0x81820010, 0x90410014, 0x800C0000, 0x804C0004, 0x7C0903A6, 0x4E800421, 0x80410014, 0x7C7E1B78, 0x388003F1, 0x38A0001E, 0x38C0000C, 0x81820014, 0x90410014, 0x800C0000, 0x804C0004, 0x7C0903A6, 0x4E800421, 0x80410014, 0x2C0303FA, 0x40820028, 0x2C1E0000, 0x41820020, 0x80820018, 0x7C1E2000, 0x41820014, 0x7C02F800, 0x4082000C, 0x38600000, 0x48000008, 0x38600001, 0x83C10038, 0x83E1003C, 0x38210040, 0x80010008, 0x7C0803A6, 0x4E800020, 0x80A2001C, 0x7C641850, 0x7C632A14, 0x4E800020
};

enum {
	FX_MM_CODE_LEN = 200, FX_MM_DATA_LEN = 40, FX_MM_PROC_AT = 180,
	/* loader: header 56, one library, two symbols at 80, a relocation header at 88, four blocks at 100, strings at 108 */
	FX_MM_SYM_TABLE = FX_LIB_TABLE + 24, FX_MM_RELOC_HEADER = FX_MM_SYM_TABLE + 8, FX_MM_RELOC_AREA = FX_MM_RELOC_HEADER + 12,
	FX_MM_STRINGS = FX_MM_RELOC_AREA + 8, FX_MM_LOADER_LEN = 160,
	FX_MM_DATA_AT = FX_CODE_AT + FX_MM_CODE_LEN, FX_MM_LEN = FX_MM_DATA_AT + FX_MM_DATA_LEN + FX_MM_LOADER_LEN,
};
_Static_assert((int)FX_MM_LEN <= (int)FX_MAX, "FX_MAX must hold the Mixed Mode fixture");

/* Data (r2 at its start): +0 the vector of main, +8 the vector of proc, +16 and +20 the TOC slots of the imports
   NewRoutineDescriptor and CallUniversalProc, +24 a slot with the address of proc's vector, +28 the constant 1000. The
   relocations make the vectors {code, data}, add the imports to the first two slots and the data address to the third. */
static size_t fx_mixedmode(uint8_t *b, unsigned isa)
{
	static const char names[] = "InterfaceLib\0NewRoutineDescriptor\0CallUniversalProc";
	uint8_t *data = b + FX_MM_DATA_AT, *ld = data + FX_MM_DATA_LEN;
	unsigned i;

	memset(b, 0, FX_MM_LEN);
	memcpy(b, "Joy!peffpwpc", 12);
	fx_put32(b + 12, 1);
	fx_put16(b + 32, 3); fx_put16(b + 34, 2);
	fx_section(b, 0, FX_MM_CODE_LEN, FX_MM_CODE_LEN, FX_CODE_AT, 0, 1);
	fx_section(b, 1, FX_MM_DATA_LEN, FX_MM_DATA_LEN, FX_MM_DATA_AT, 1, 1);
	fx_section(b, 2, 0, FX_MM_LOADER_LEN, FX_MM_DATA_AT + FX_MM_DATA_LEN, 4, 0);
	for (i = 0; i < 49; i++)
		fx_put32(b + FX_CODE_AT + 4 * i, i == FX_MM_ISA_WORD ? 0x38A00000u | isa : fx_mm_code[i]);
	fx_put32(data + 8, FX_MM_PROC_AT);
	fx_put32(data + 24, 8);
	fx_put32(data + 28, FX_MM_BIAS);
	fx_put32(ld, 1);  /* mainSection 1, mainOffset 0 */
	fx_put32(ld + 8, (uint32_t)-1); fx_put32(ld + 16, (uint32_t)-1);  /* no init, no term */
	fx_put32(ld + 24, 1); fx_put32(ld + 28, 2);  /* one library, two imported symbols */
	fx_put32(ld + 32, 1); fx_put32(ld + 36, FX_MM_RELOC_AREA);
	fx_put32(ld + 40, FX_MM_STRINGS);
	fx_put32(ld + FX_LIB_TABLE + 12, 2);  /* two symbols, first 0 */
	fx_put32(ld + FX_MM_SYM_TABLE, 0x02000000u | 13);
	fx_put32(ld + FX_MM_SYM_TABLE + 4, 0x02000000u | 34);
	fx_put16(ld + FX_MM_RELOC_HEADER, 1); fx_put32(ld + FX_MM_RELOC_HEADER + 4, 4);  /* section 1, four blocks */
	fx_put16(ld + FX_MM_RELOC_AREA, 0x4601);      /* RelocTVector8, two vectors */
	fx_put16(ld + FX_MM_RELOC_AREA + 2, 0x6000);  /* RelocSmByImport, import 0 */
	fx_put16(ld + FX_MM_RELOC_AREA + 4, 0x6001);  /* RelocSmByImport, import 1 */
	fx_put16(ld + FX_MM_RELOC_AREA + 6, 0x6601);  /* RelocSmBySection, section 1 */
	memcpy(ld + FX_MM_STRINGS, names, sizeof names);
	return FX_MM_LEN;
}

#endif
