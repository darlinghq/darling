/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* make_mm68k_fixture <68k code> <out.pef>: writes the PEF application of the Mixed Mode trap test. It is the Mixed Mode fixture of
   fixture_mm.h (the same container, loader and relocations, and the same main: NewRoutineDescriptor of a 68K routine, then
   CallUniversalProc of it with the arguments 30 and 12) with the 68K code of the file in place of its one routine, and with
   main returning what the routine returned when that is not 1018, so that the exit status says which check failed. */
#include <stdio.h>

#include "fixture_mm.h"

enum { CODE68K_AT = FX_MM_PROC_AT, ISA_M68K = 0, WORD_FAIL_RESULT = 38 };

int main(int argc, char **argv)
{
	static uint8_t b[16384], code[8192];
	size_t n, code_len, data_at, loader_at, total, i;
	uint8_t *data, *ld;
	FILE *f;

	if (argc != 3) {
		fprintf(stderr, "usage: make_mm68k_fixture <68k code> <out.pef>\n");
		return 2;
	}
	if ((f = fopen(argv[1], "rb")) == NULL || (n = fread(code, 1, sizeof code, f)) == 0 || fclose(f) != 0) {
		fprintf(stderr, "make_mm68k_fixture: cannot read %s\n", argv[1]);
		return 1;
	}
	code_len = (CODE68K_AT + n + 3) & ~(size_t)3;
	data_at = FX_CODE_AT + code_len;
	loader_at = data_at + FX_MM_DATA_LEN;
	total = loader_at + FX_MM_LOADER_LEN;
	if (total > sizeof b) {
		fprintf(stderr, "make_mm68k_fixture: the code is too long\n");
		return 1;
	}
	memcpy(b, "Joy!peffpwpc", 12);
	fx_put32(b + 12, 1);
	fx_put16(b + 32, 3); fx_put16(b + 34, 2);
	fx_section(b, 0, (uint32_t)code_len, (uint32_t)code_len, FX_CODE_AT, 0, 1);
	fx_section(b, 1, FX_MM_DATA_LEN, FX_MM_DATA_LEN, (uint32_t)data_at, 1, 1);
	fx_section(b, 2, 0, FX_MM_LOADER_LEN, (uint32_t)loader_at, 4, 0);
	/* main: the words of fixture_mm.h up to the end of main, the ISA of the descriptor being the 68K's; where main would return 1 for a
	   result that is not 1018, it returns the result itself */
	for (i = 0; i < 45; i++)
		fx_put32(b + FX_CODE_AT + 4 * i, i == FX_MM_ISA_WORD ? 0x38A00000u | ISA_M68K : i == WORD_FAIL_RESULT ? 0x60000000u : fx_mm_code[i]);
	memcpy(b + FX_CODE_AT + CODE68K_AT, code, n);
	data = b + data_at;
	ld = b + loader_at;
	fx_put32(data + 8, CODE68K_AT);
	fx_put32(data + 24, CODE68K_AT);  /* the slot holds the address of the 68K code, in the code section (section 0), not a vector's */
	fx_put32(data + 28, FX_MM_BIAS);
	fx_put32(ld, 1);
	fx_put32(ld + 8, (uint32_t)-1); fx_put32(ld + 16, (uint32_t)-1);
	fx_put32(ld + 24, 1); fx_put32(ld + 28, 2);
	fx_put32(ld + 32, 1); fx_put32(ld + 36, FX_MM_RELOC_AREA);
	fx_put32(ld + 40, FX_MM_STRINGS);
	fx_put32(ld + FX_LIB_TABLE + 12, 2);
	fx_put32(ld + FX_MM_SYM_TABLE, 0x02000000u | 13);
	fx_put32(ld + FX_MM_SYM_TABLE + 4, 0x02000000u | 34);
	fx_put16(ld + FX_MM_RELOC_HEADER, 1); fx_put32(ld + FX_MM_RELOC_HEADER + 4, 4);
	fx_put16(ld + FX_MM_RELOC_AREA, 0x4601);
	fx_put16(ld + FX_MM_RELOC_AREA + 2, 0x6000);
	fx_put16(ld + FX_MM_RELOC_AREA + 4, 0x6001);
	fx_put16(ld + FX_MM_RELOC_AREA + 6, 0x6600);  /* RelocSmBySection, section 0 */
	memcpy(ld + FX_MM_STRINGS, "InterfaceLib\0NewRoutineDescriptor\0CallUniversalProc", 51);
	if ((f = fopen(argv[2], "wb")) == NULL || fwrite(b, 1, total, f) != total || fclose(f) != 0) {
		fprintf(stderr, "make_mm68k_fixture: cannot write %s\n", argv[2]);
		return 1;
	}
	return 0;
}
