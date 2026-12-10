/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* make_sound_fixture <68k code> <out.pef>: writes the PEF application of the Sound Manager trap test. It is the Mixed Mode fixture of
   fixture_mm.h (the same container, loader and relocations) with the 68K code of the file in place of its one routine, and with another
   main (sound_main, assembled from main_sound.s): NewRoutineDescriptor of the 68K routine, CallUniversalProc of it with the phase 1, a
   spin of about a second in PowerPC code (the 68K engine is free for the Sound Manager's thread meanwhile), CallUniversalProc with the
   phase 2, and the exit status 0 when that returned 1018, else the number of the check that failed. */
#include <stdio.h>

#include "fixture_mm.h"

static const uint32_t sound_main[59] = {
	0x7C0802A6, 0x90010008, 0x9421FFC0, 0x93E1003C, 0x93C10038, 0x7C5F1378,
	0x8062001C, 0x388003F1, 0x38A00000, 0x81820010, 0x90410014, 0x800C0000,
	0x804C0004, 0x7C0903A6, 0x4E800421, 0x80410014, 0x7C7E1B78, 0x7FC3F378,
	0x388003F1, 0x38A00001, 0x38C00000, 0x81820014, 0x90410014, 0x800C0000,
	0x804C0004, 0x7C0903A6, 0x4E800421, 0x80410014, 0x2C030000, 0x40820060,
	0x38600078, 0x38810018, 0x81820018, 0x90410014, 0x800C0000, 0x804C0004,
	0x7C0903A6, 0x4E800421, 0x80410014, 0x7FC3F378, 0x388003F1, 0x38A00002,
	0x38C00000, 0x81820014, 0x90410014, 0x800C0000, 0x804C0004, 0x7C0903A6,
	0x4E800421, 0x80410014, 0x2C0303FA, 0x40820008, 0x38600000, 0x83C10038,
	0x83E1003C, 0x38210040, 0x80010008, 0x7C0803A6, 0x4E800020
};
/* the loader section: header, one library, three symbols, a relocation header and its instructions, the strings */
enum {
	LOADER_LEN = 200, RELOC_HEADER = FX_MM_SYM_TABLE + 12, RELOC_AREA = RELOC_HEADER + 12, STRINGS = RELOC_AREA + 12,
};
enum { N_MAIN = 59, CODE68K_AT = 4 * N_MAIN + 4 };

int main(int argc, char **argv)
{
	static uint8_t b[16384], code[8192];
	size_t n, code_len, data_at, loader_at, total, i;
	uint8_t *data, *ld;
	FILE *f;

	if (argc != 3) {
		fprintf(stderr, "usage: make_sound_fixture <68k code> <out.pef>\n");
		return 2;
	}
	if ((f = fopen(argv[1], "rb")) == NULL || (n = fread(code, 1, sizeof code, f)) == 0 || fclose(f) != 0) {
		fprintf(stderr, "make_sound_fixture: cannot read %s\n", argv[1]);
		return 1;
	}
	code_len = (CODE68K_AT + n + 3) & ~(size_t)3;
	data_at = FX_CODE_AT + code_len;
	loader_at = data_at + FX_MM_DATA_LEN;
	total = loader_at + LOADER_LEN;
	if (total > sizeof b) {
		fprintf(stderr, "make_sound_fixture: the code is too long\n");
		return 1;
	}
	memcpy(b, "Joy!peffpwpc", 12);
	fx_put32(b + 12, 1);
	fx_put16(b + 32, 3); fx_put16(b + 34, 2);
	fx_section(b, 0, (uint32_t)code_len, (uint32_t)code_len, FX_CODE_AT, 0, 1);
	fx_section(b, 1, FX_MM_DATA_LEN, FX_MM_DATA_LEN, (uint32_t)data_at, 1, 1);
	fx_section(b, 2, 0, LOADER_LEN, (uint32_t)loader_at, 4, 0);
	for (i = 0; i < N_MAIN; i++)
		fx_put32(b + FX_CODE_AT + 4 * i, sound_main[i]);
	memcpy(b + FX_CODE_AT + CODE68K_AT, code, n);
	data = b + data_at;
	ld = b + loader_at;
	fx_put32(data + 8, CODE68K_AT);
	fx_put32(data + 28, CODE68K_AT);  /* the slot holds the address of the 68K code, in the code section (section 0), not a vector's */
	fx_put32(ld, 1);
	fx_put32(ld + 8, (uint32_t)-1); fx_put32(ld + 16, (uint32_t)-1);
	fx_put32(ld + 24, 1); fx_put32(ld + 28, 3);
	fx_put32(ld + 32, 1); fx_put32(ld + 36, RELOC_AREA);
	fx_put32(ld + 40, STRINGS);
	fx_put32(ld + FX_LIB_TABLE + 12, 3);
	fx_put32(ld + FX_MM_SYM_TABLE, 0x02000000u | 13);
	fx_put32(ld + FX_MM_SYM_TABLE + 4, 0x02000000u | 34);
	fx_put32(ld + FX_MM_SYM_TABLE + 8, 0x02000000u | 52);
	fx_put16(ld + RELOC_HEADER, 1); fx_put32(ld + RELOC_HEADER + 4, 5);
	fx_put16(ld + RELOC_AREA, 0x4601);      /* RelocTVector8, two vectors: main and the unused one */
	fx_put16(ld + RELOC_AREA + 2, 0x6000);  /* RelocSmByImport: NewRoutineDescriptor at 16(r2) */
	fx_put16(ld + RELOC_AREA + 4, 0x6001);  /* CallUniversalProc at 20(r2) */
	fx_put16(ld + RELOC_AREA + 6, 0x6002);  /* Delay at 24(r2) */
	fx_put16(ld + RELOC_AREA + 8, 0x6600);  /* RelocSmBySection, section 0: the 68K code's address at 28(r2) */
	memcpy(ld + STRINGS, "InterfaceLib\0NewRoutineDescriptor\0CallUniversalProc\0Delay", 58);
	if ((f = fopen(argv[2], "wb")) == NULL || fwrite(b, 1, total, f) != total || fclose(f) != 0) {
		fprintf(stderr, "make_sound_fixture: cannot write %s\n", argv[2]);
		return 1;
	}
	return 0;
}
