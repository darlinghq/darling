// Written by hand in hostlib-gen.py's format from trivial.hostlib and trivial.h (the generator does not run on macOS):
// trivial_gen_check.py rebuilds it and fails on any difference, so change it with that script's --write.
// The functions libtrivial.dylib exports, with their types in the i386, x86_64 and ppc32 ABIs.

#include "../../../../../src/startup/mldr/emu/emu_hostlib.h"

static const char strings[] =
	"\0"
	"int (int, int, int *)\0"
	"int\0"
	"int *\0"
	"int (unsigned int *)\0"
	"unsigned int *\0"
	"unsigned int\0"
	"int (unsigned int)\0"
	"int (struct th_rec *)\0"
	"struct th_rec *\0"
	"struct th_rec\0"
	"short\0"
	"unsigned char[4]\0"
	"unsigned char\0"
	"int (int, unsigned int *)\0"
	"int (unsigned int, unsigned char *, unsigned int, unsigned int *)\0"
	"unsigned char *\0"
	"int (unsigned int, const unsigned char *, unsigned int, unsigned int *)\0"
	"const unsigned char *\0"
	"const unsigned char\0"
	"int (struct th_rec *, int)\0"
	"int (const char *, unsigned int *)\0"
	"const char *\0"
	"const char\0"
	"int (const unsigned char *, unsigned int, unsigned int *)\0"
	"int (unsigned int, unsigned int)\0"
	"a\0"
	"b\0"
	"c\0"
	"d\0"
	"e\0"
	"th_add\0"
	"th_allocs\0"
	"th_close\0"
	"th_fill\0"
	"th_open\0"
	"th_ring_read\0"
	"th_ring_write\0"
	"th_scale\0"
	"th_strlen\0"
	"th_sum\0"
	"th_wait\0"
	;

static const struct emu_hl_type types[] = {
	/* 0 */ { EMU_HL_FUNCTION, 0, 1, 0, 3, { 0, 0, 0 }, { 0, 0, 0 }, 1 /* int (int, int, int *) */ },
	/* 1 */ { EMU_HL_SINT, EMU_HL_F_SAME, 0, 0, 0, { 4, 4, 4 }, { 4, 4, 4 }, 23 /* int */ },
	/* 2 */ { EMU_HL_POINTER, 0, 1, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 27 /* int * */ },
	/* 3 */ { EMU_HL_FUNCTION, 0, 1, 3, 1, { 0, 0, 0 }, { 0, 0, 0 }, 33 /* int (unsigned int *) */ },
	/* 4 */ { EMU_HL_POINTER, 0, 5, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 54 /* unsigned int * */ },
	/* 5 */ { EMU_HL_UINT, EMU_HL_F_SAME, 0, 0, 0, { 4, 4, 4 }, { 4, 4, 4 }, 69 /* unsigned int */ },
	/* 6 */ { EMU_HL_FUNCTION, 0, 1, 4, 1, { 0, 0, 0 }, { 0, 0, 0 }, 82 /* int (unsigned int) */ },
	/* 7 */ { EMU_HL_FUNCTION, 0, 1, 5, 1, { 0, 0, 0 }, { 0, 0, 0 }, 101 /* int (struct th_rec *) */ },
	/* 8 */ { EMU_HL_POINTER, 0, 9, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 123 /* struct th_rec * */ },
	/* 9 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 0, 5, { 16, 16, 16 }, { 4, 4, 4 }, 139 /* struct th_rec */ },
	/* 10 */ { EMU_HL_SINT, EMU_HL_F_SAME, 0, 0, 0, { 2, 2, 2 }, { 2, 2, 2 }, 153 /* short */ },
	/* 11 */ { EMU_HL_ARRAY, EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32, 12, 0, 4, { 4, 4, 4 }, { 1, 1, 1 }, 159 /* unsigned char[4] */ },
	/* 12 */ { EMU_HL_UINT, EMU_HL_F_CHAR | EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32, 0, 0, 0, { 1, 1, 1 }, { 1, 1, 1 }, 176 /* unsigned char */ },
	/* 13 */ { EMU_HL_FUNCTION, 0, 1, 6, 2, { 0, 0, 0 }, { 0, 0, 0 }, 190 /* int (int, unsigned int *) */ },
	/* 14 */ { EMU_HL_FUNCTION, 0, 1, 8, 4, { 0, 0, 0 }, { 0, 0, 0 }, 216 /* int (unsigned int, unsigned char *, unsigned int, unsigned int *) */ },
	/* 15 */ { EMU_HL_POINTER, 0, 12, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 282 /* unsigned char * */ },
	/* 16 */ { EMU_HL_FUNCTION, 0, 1, 12, 4, { 0, 0, 0 }, { 0, 0, 0 }, 298 /* int (unsigned int, const unsigned char *, unsigned int, unsigned int *) */ },
	/* 17 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 18, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 370 /* const unsigned char * */ },
	/* 18 */ { EMU_HL_UINT, EMU_HL_F_CHAR | EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32, 0, 0, 0, { 1, 1, 1 }, { 1, 1, 1 }, 392 /* const unsigned char */ },
	/* 19 */ { EMU_HL_FUNCTION, 0, 1, 16, 2, { 0, 0, 0 }, { 0, 0, 0 }, 412 /* int (struct th_rec *, int) */ },
	/* 20 */ { EMU_HL_FUNCTION, 0, 1, 18, 2, { 0, 0, 0 }, { 0, 0, 0 }, 439 /* int (const char *, unsigned int *) */ },
	/* 21 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 22, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 474 /* const char * */ },
	/* 22 */ { EMU_HL_SINT, EMU_HL_F_CHAR | EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32, 0, 0, 0, { 1, 1, 1 }, { 1, 1, 1 }, 487 /* const char */ },
	/* 23 */ { EMU_HL_FUNCTION, 0, 1, 20, 3, { 0, 0, 0 }, { 0, 0, 0 }, 498 /* int (const unsigned char *, unsigned int, unsigned int *) */ },
	/* 24 */ { EMU_HL_FUNCTION, 0, 1, 23, 2, { 0, 0, 0 }, { 0, 0, 0 }, 556 /* int (unsigned int, unsigned int) */ },
};

static const struct emu_hl_field fields[] = {
	{ 1, 0, 0, 0, { 0, 0, 0 }, 589 /* a */ },
	{ 5, 0, 0, 0, { 32, 32, 32 }, 591 /* b */ },
	{ 10, 0, 0, 0, { 64, 64, 64 }, 593 /* c */ },
	{ 10, 0, 0, 0, { 80, 80, 80 }, 595 /* d */ },
	{ 11, 0, 0, 0, { 96, 96, 96 }, 597 /* e */ },
};

static const uint16_t params[] = {
	1, 1, 2, 4, 5, 8, 1, 4, 5, 15, 5, 4, 5, 17, 5, 4,
	8, 1, 21, 4, 17, 5, 4, 5, 5,
};

static const struct emu_hl_ann anns[] = {
	{ 3, EMU_HL_A_OUT, 0 },
	{ 1, EMU_HL_A_OUT, 0 },
	{ 1, EMU_HL_A_OUT, 0 },
	{ 2, EMU_HL_A_OUT, 0 },
	{ 2, EMU_HL_A_OUT, 0 },
	{ 2, EMU_HL_A_COUNT_ARG, 3 },
	{ 4, EMU_HL_A_OUT, 0 },
	{ 2, EMU_HL_A_COUNT_ARG, 3 },
	{ 4, EMU_HL_A_OUT, 0 },
	{ 1, EMU_HL_A_INOUT, 0 },
	{ 1, EMU_HL_A_STRING, 0 },
	{ 2, EMU_HL_A_OUT, 0 },
	{ 1, EMU_HL_A_COUNT_ARG, 2 },
	{ 3, EMU_HL_A_OUT, 0 },
};

static const struct emu_hl_named named[] = {
	{ 0, 0 },
};

static const struct emu_hl_func funcs[] = {
	{ 599 /* th_add */, 0, 0, 1 },
	{ 606 /* th_allocs */, 3, 1, 1 },
	{ 616 /* th_close */, 6, 2, 0 },
	{ 625 /* th_fill */, 7, 2, 1 },
	{ 633 /* th_open */, 13, 3, 1 },
	{ 641 /* th_ring_read */, 14, 4, 3 },
	{ 654 /* th_ring_write */, 16, 7, 2 },
	{ 668 /* th_scale */, 19, 9, 1 },
	{ 677 /* th_strlen */, 20, 10, 2 },
	{ 687 /* th_sum */, 23, 12, 2 },
	{ 694 /* th_wait */, 24, 14, 0 },
};

const struct emu_hl_library emu_hl_lib_trivial = {
	"trivial", "libtrivial.dylib", strings,
	types, sizeof(types) / sizeof(types[0]),
	fields, params, anns,
	funcs, sizeof(funcs) / sizeof(funcs[0]),
	named, 0,
};
