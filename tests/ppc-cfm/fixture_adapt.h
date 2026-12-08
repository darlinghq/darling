/* SPDX-License-Identifier: GPL-3.0-only */
/* The adapter fixture of LaunchCFMApp, built like fixture.h (same references; the words are our own text, assembled with
   llvm-mc, which is quoted below): a PEF program that sorts four numbers with qsort, imported from StdCLib, and a comparator
   that is its own PEF procedure. A PEF caller passes the comparator as the address of its transition vector (Mac OS Runtime
   Architectures, chapter 2); libSystem's qsort jumps to the pointer it gets, so the run sorts only if the adapter of
   cfm_adapt.c turns the vector into a thunk. Plain C, host or guest. */
#ifndef FIXTURE_ADAPT_H
#define FIXTURE_ADAPT_H

#include "fixture.h"

enum {
	FX_AD_CODE_LEN = 168, FX_AD_DATA_LEN = 48, FX_AD_CMP_AT = 144, FX_AD_ARRAY_AT = 32,
	FX_AD_LEN = FX_CODE_AT + FX_AD_CODE_LEN + FX_AD_DATA_LEN + FX_HELLO_LOADER_LEN,
};
_Static_assert((int)FX_AD_LEN <= (int)FX_MAX, "FX_MAX must hold the adapter fixture");

/* The words are the output of `llvm-mc -triple=powerpc-unknown-linux-gnu -filetype=obj` on this text of our own. Registers
   are numbers because that assembler's syntax has no r prefix; cmp starts at word 36.

# main of the qsort fixture: qsort(array, 4, 4, &cmp) through the import at 16(r2), then 0 if the array is 1 2 3 4 and r2 came back
	mflr 0
	stw 0, 8(1)
	stwu 1, -64(1)
	stw 31, 60(1)
	mr 31, 2
	lwz 3, 20(2)
	li 4, 4
	li 5, 4
	lwz 6, 24(2)
	lwz 12, 16(2)
	stw 2, 20(1)
	lwz 0, 0(12)
	lwz 2, 4(12)
	mtctr 0
	bctrl
	lwz 2, 20(1)
	lwz 5, 20(2)
	lwz 6, 0(5)
	lwz 7, 4(5)
	lwz 8, 8(5)
	lwz 9, 12(5)
	xori 6, 6, 1
	xori 7, 7, 2
	xori 8, 8, 3
	xori 9, 9, 4
	or 3, 6, 7
	or 3, 3, 8
	or 3, 3, 9
	cmpw 2, 31
	beq 1f
	ori 3, 3, 0x100
1:	lwz 31, 60(1)
	addi 1, 1, 64
	lwz 0, 8(1)
	mtlr 0
	blr
# cmp(a, b) = (*a - *b) * 28(r2): the factor is 1 in the data section, so it is right only if r2 is the TOC base
cmp:
	lwz 3, 0(3)
	lwz 4, 0(4)
	lwz 5, 28(2)
	subf 3, 4, 3
	mullw 3, 3, 5
	blr
*/

/* main (words 0 to 35) and cmp (36 to 41, at byte 144). main: r31 = r2; qsort(array, 4, 4, &cmp's vector) through the import
   at 16(r2), with the array's address at 20(r2) and the vector's at 24(r2); returns 0 if the array is then 1 2 3 4 and r2 is
   as it was, else a number that says which went wrong (0x100 for r2). cmp(a, b) = (*a - *b) * the word at 28(r2), which is 1. */
static const uint32_t fx_adapt_code[42] = {
	0x7C0802A6, 0x90010008, 0x9421FFC0, 0x93E1003C, 0x7C5F1378, 0x80620014, 0x38800004, 0x38A00004, 0x80C20018, 0x81820010,
	0x90410014, 0x800C0000, 0x804C0004, 0x7C0903A6, 0x4E800421, 0x80410014, 0x80A20014, 0x80C50000, 0x80E50004, 0x81050008,
	0x8125000C, 0x68C60001, 0x68E70002, 0x69080003, 0x69290004, 0x7CC33B78, 0x7C634378, 0x7C634B78, 0x7C02F800, 0x41820008,
	0x60630100, 0x83E1003C, 0x38210040, 0x80010008, 0x7C0803A6, 0x4E800020, 0x80630000, 0x80840000, 0x80A2001C, 0x7C641850,
	0x7C6329D6, 0x4E800020
};

/* Data (r2 at its start): +0 the vector of main, +8 the vector of cmp, +16 the TOC slot of the import, +20 and +24 slots with the
   addresses of the array and of cmp's vector, +28 the factor 1, +32 the array 3 1 4 2. The relocations make the vectors
   {code, data}, add the import to the first slot and the data address to the next two. The loader imports sym from StdCLib. */
static size_t fx_adapt(uint8_t *b, const char *sym)
{
	uint8_t *ld = fx_frame(b, FX_AD_CODE_LEN, FX_AD_DATA_LEN, FX_HELLO_LOADER_LEN, 4, FX_HELLO_STRINGS);
	uint8_t *data = b + FX_CODE_AT + FX_AD_CODE_LEN;
	static const uint32_t array[4] = { 3, 1, 4, 2 };
	unsigned i;

	if (!fx_names(ld, FX_HELLO_STRINGS, "StdCLib", sym))
		return 0;
	for (i = 0; i < 42; i++)
		fx_put32(b + FX_CODE_AT + 4 * i, fx_adapt_code[i]);
	fx_put32(data + 8, FX_AD_CMP_AT);
	fx_put32(data + 20, FX_AD_ARRAY_AT);
	fx_put32(data + 24, 8);
	fx_put32(data + 28, 1);
	for (i = 0; i < 4; i++)
		fx_put32(data + FX_AD_ARRAY_AT + 4 * i, array[i]);
	fx_put16(ld + FX_RELOC_AREA, 0x4601);      /* RelocTVector8, two vectors */
	fx_put16(ld + FX_RELOC_AREA + 2, 0x6000);  /* RelocSmByImport, import 0 */
	fx_put16(ld + FX_RELOC_AREA + 4, 0x6601);  /* RelocSmBySection, section 1 */
	fx_put16(ld + FX_RELOC_AREA + 6, 0x6601);
	return FX_AD_LEN;
}

#endif
