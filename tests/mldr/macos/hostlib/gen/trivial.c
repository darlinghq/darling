// Written by hand in hostlib-gen.py's format from trivial.hostlib and trivial.h (the generator does not run on macOS):
// hostlib_gen_check.py rebuilds it and fails on any difference, so change it with that script's --write.
// The functions libtrivial.dylib exports, with their types in the i386, x86_64 and ppc32 ABIs.

#include "../../../../../src/startup/mldr/emu/emu_hostlib.h"

static const char strings[] =
	"\0" "int (int, int, int *)\0" "int\0" "int *\0" "int (unsigned int *)\0" "unsigned int *\0" "unsigned int\0"
	"int (unsigned int)\0" "int (struct th_rec *)\0" "struct th_rec *\0" "struct th_rec\0" "short\0" "unsigned char[4]\0"
	"unsigned char\0" "int (int, unsigned int *)\0" "int (struct th_pl *)\0" "struct th_pl *\0" "struct th_pl\0"
	"unsigned int[3]\0" "int[3]\0" "int (const struct th_pt *, unsigned int, unsigned int *)\0" "const struct th_pt *\0"
	"struct th_pt\0" "const struct th_pt\0" "int (unsigned int, unsigned char *, unsigned int, unsigned int *)\0"
	"unsigned char *\0" "int (unsigned int, const unsigned char *, unsigned int, unsigned int *)\0"
	"const unsigned char *\0" "const unsigned char\0" "int (struct th_rec *, int)\0"
	"int (const char *, unsigned int *)\0" "const char *\0" "const char\0"
	"int (const unsigned char *, unsigned int, unsigned int *)\0" "int (unsigned int, unsigned int)\0" "a\0" "b\0" "c\0"
	"d\0" "e\0" "n\0" "off\0" "row\0" "x\0" "y\0" "w\0" "h\0" "th_add\0" "th_allocs\0" "th_close\0" "th_fill\0"
	"th_open\0" "th_planes\0" "th_rects\0" "th_ring_read\0" "th_ring_write\0" "th_scale\0" "th_strlen\0" "th_sum\0"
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
	/* 14 */ { EMU_HL_FUNCTION, 0, 1, 8, 1, { 0, 0, 0 }, { 0, 0, 0 }, 216 /* int (struct th_pl *) */ },
	/* 15 */ { EMU_HL_POINTER, 0, 16, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 237 /* struct th_pl * */ },
	/* 16 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 5, 3, { 28, 28, 28 }, { 4, 4, 4 }, 252 /* struct th_pl */ },
	/* 17 */ { EMU_HL_ARRAY, EMU_HL_F_SAME, 5, 0, 3, { 12, 12, 12 }, { 4, 4, 4 }, 265 /* unsigned int[3] */ },
	/* 18 */ { EMU_HL_ARRAY, EMU_HL_F_SAME, 1, 0, 3, { 12, 12, 12 }, { 4, 4, 4 }, 281 /* int[3] */ },
	/* 19 */ { EMU_HL_FUNCTION, 0, 1, 9, 3, { 0, 0, 0 }, { 0, 0, 0 }, 288 /* int (const struct th_pt *, unsigned int, unsigned int *) */ },
	/* 20 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 22, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 345 /* const struct th_pt * */ },
	/* 21 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 8, 4, { 16, 16, 16 }, { 4, 4, 4 }, 366 /* struct th_pt */ },
	/* 22 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 8, 4, { 16, 16, 16 }, { 4, 4, 4 }, 379 /* const struct th_pt */ },
	/* 23 */ { EMU_HL_FUNCTION, 0, 1, 12, 4, { 0, 0, 0 }, { 0, 0, 0 }, 398 /* int (unsigned int, unsigned char *, unsigned int, unsigned int *) */ },
	/* 24 */ { EMU_HL_POINTER, 0, 12, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 464 /* unsigned char * */ },
	/* 25 */ { EMU_HL_FUNCTION, 0, 1, 16, 4, { 0, 0, 0 }, { 0, 0, 0 }, 480 /* int (unsigned int, const unsigned char *, unsigned int, unsigned int *) */ },
	/* 26 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 27, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 552 /* const unsigned char * */ },
	/* 27 */ { EMU_HL_UINT, EMU_HL_F_CHAR | EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32, 0, 0, 0, { 1, 1, 1 }, { 1, 1, 1 }, 574 /* const unsigned char */ },
	/* 28 */ { EMU_HL_FUNCTION, 0, 1, 20, 2, { 0, 0, 0 }, { 0, 0, 0 }, 594 /* int (struct th_rec *, int) */ },
	/* 29 */ { EMU_HL_FUNCTION, 0, 1, 22, 2, { 0, 0, 0 }, { 0, 0, 0 }, 621 /* int (const char *, unsigned int *) */ },
	/* 30 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 31, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 656 /* const char * */ },
	/* 31 */ { EMU_HL_SINT, EMU_HL_F_CHAR | EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32, 0, 0, 0, { 1, 1, 1 }, { 1, 1, 1 }, 669 /* const char */ },
	/* 32 */ { EMU_HL_FUNCTION, 0, 1, 24, 3, { 0, 0, 0 }, { 0, 0, 0 }, 680 /* int (const unsigned char *, unsigned int, unsigned int *) */ },
	/* 33 */ { EMU_HL_FUNCTION, 0, 1, 27, 2, { 0, 0, 0 }, { 0, 0, 0 }, 738 /* int (unsigned int, unsigned int) */ },
};

static const struct emu_hl_field fields[] = {
	{ 1, 0, 0, 0, { 0, 0, 0 }, 771 /* a */ },
	{ 5, 0, 0, 0, { 32, 32, 32 }, 773 /* b */ },
	{ 10, 0, 0, 0, { 64, 64, 64 }, 775 /* c */ },
	{ 10, 0, 0, 0, { 80, 80, 80 }, 777 /* d */ },
	{ 11, 0, 0, 0, { 96, 96, 96 }, 779 /* e */ },
	{ 5, 0, 0, 0, { 0, 0, 0 }, 781 /* n */ },
	{ 17, 0, 0, 0, { 32, 32, 32 }, 783 /* off */ },
	{ 18, 0, 0, 0, { 128, 128, 128 }, 787 /* row */ },
	{ 1, 0, 0, 0, { 0, 0, 0 }, 791 /* x */ },
	{ 1, 0, 0, 0, { 32, 32, 32 }, 793 /* y */ },
	{ 1, 0, 0, 0, { 64, 64, 64 }, 795 /* w */ },
	{ 1, 0, 0, 0, { 96, 96, 96 }, 797 /* h */ },
};

static const uint16_t params[] = {
	1, 1, 2, 4, 5, 8, 1, 4, 15, 20, 5, 4, 5, 24, 5, 4,
	5, 26, 5, 4, 8, 1, 30, 4, 26, 5, 4, 5, 5,
};

static const struct emu_hl_ann anns[] = {
	{ 3, EMU_HL_A_OUT, 0 },
	{ 1, EMU_HL_A_OUT, 0 },
	{ 1, EMU_HL_A_OUT, 0 },
	{ 2, EMU_HL_A_OUT, 0 },
	{ 1, EMU_HL_A_INOUT, 0 },
	{ 1, EMU_HL_A_COUNT_ARG, 2 },
	{ 3, EMU_HL_A_OUT, 0 },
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
	{ 799 /* th_add */, 0, 0, 1 },
	{ 806 /* th_allocs */, 3, 1, 1 },
	{ 816 /* th_close */, 6, 2, 0 },
	{ 825 /* th_fill */, 7, 2, 1 },
	{ 833 /* th_open */, 13, 3, 1 },
	{ 841 /* th_planes */, 14, 4, 1 },
	{ 851 /* th_rects */, 19, 5, 2 },
	{ 860 /* th_ring_read */, 23, 7, 3 },
	{ 873 /* th_ring_write */, 25, 10, 2 },
	{ 887 /* th_scale */, 28, 12, 1 },
	{ 896 /* th_strlen */, 29, 13, 2 },
	{ 906 /* th_sum */, 32, 15, 2 },
	{ 913 /* th_wait */, 33, 17, 0 },
};

const struct emu_hl_library emu_hl_lib_trivial = {
	"trivial", "libtrivial.dylib", strings,
	types, sizeof(types) / sizeof(types[0]),
	fields, params, anns,
	funcs, sizeof(funcs) / sizeof(funcs[0]),
	named, 0,
};
