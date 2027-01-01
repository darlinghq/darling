// Written by hand in hostlib-gen.py's format from trivial.hostlib and trivial.h (the generator does not run on macOS):
// hostlib_gen_check.py rebuilds it and fails on any difference, so change it with that script's --write.
// The functions libtrivial.dylib exports, with their types in the i386, x86_64 and ppc32 ABIs.

#include "../../../../../src/startup/mldr/emu/emu_hostlib.h"

static const char strings[] =
	"\0" "int (int, int, int *)\0" "int\0" "int *\0" "int (unsigned int *)\0" "unsigned int *\0" "unsigned int\0"
	"int (unsigned int)\0" "int (struct th_rec *)\0" "struct th_rec *\0" "struct th_rec\0" "short\0" "unsigned char[4]\0"
	"unsigned char\0" "int (int, int, int, int, int, int, int, int *)\0" "int (int, unsigned int *)\0"
	"int (struct th_pl *)\0" "struct th_pl *\0" "struct th_pl\0" "unsigned int[3]\0" "int[3]\0"
	"int (const struct th_pt *, unsigned int, unsigned int *)\0" "const struct th_pt *\0" "struct th_pt\0"
	"const struct th_pt\0" "int (unsigned int, unsigned char *, unsigned int, unsigned int *)\0" "unsigned char *\0"
	"int (unsigned int, const unsigned char *, unsigned int, unsigned int *)\0" "const unsigned char *\0"
	"const unsigned char\0" "int (struct th_rec *, int)\0" "int (const char *, unsigned int *)\0" "const char *\0"
	"const char\0" "int (const unsigned char *, unsigned int, unsigned int *)\0" "int (unsigned int, unsigned int)\0"
	"a\0" "b\0" "c\0" "d\0" "e\0" "n\0" "off\0" "row\0" "x\0" "y\0" "w\0" "h\0" "th_add\0" "th_allocs\0" "th_close\0"
	"th_fill\0" "th_mix\0" "th_open\0" "th_planes\0" "th_rects\0" "th_ring_read\0" "th_ring_write\0" "th_scale\0"
	"th_strlen\0" "th_sum\0" "th_wait\0"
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
	/* 13 */ { EMU_HL_FUNCTION, 0, 1, 6, 8, { 0, 0, 0 }, { 0, 0, 0 }, 190 /* int (int, int, int, int, int, int, int, int *) */ },
	/* 14 */ { EMU_HL_FUNCTION, 0, 1, 14, 2, { 0, 0, 0 }, { 0, 0, 0 }, 237 /* int (int, unsigned int *) */ },
	/* 15 */ { EMU_HL_FUNCTION, 0, 1, 16, 1, { 0, 0, 0 }, { 0, 0, 0 }, 263 /* int (struct th_pl *) */ },
	/* 16 */ { EMU_HL_POINTER, 0, 17, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 284 /* struct th_pl * */ },
	/* 17 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 5, 3, { 28, 28, 28 }, { 4, 4, 4 }, 299 /* struct th_pl */ },
	/* 18 */ { EMU_HL_ARRAY, EMU_HL_F_SAME, 5, 0, 3, { 12, 12, 12 }, { 4, 4, 4 }, 312 /* unsigned int[3] */ },
	/* 19 */ { EMU_HL_ARRAY, EMU_HL_F_SAME, 1, 0, 3, { 12, 12, 12 }, { 4, 4, 4 }, 328 /* int[3] */ },
	/* 20 */ { EMU_HL_FUNCTION, 0, 1, 17, 3, { 0, 0, 0 }, { 0, 0, 0 }, 335 /* int (const struct th_pt *, unsigned int, unsigned int *) */ },
	/* 21 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 23, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 392 /* const struct th_pt * */ },
	/* 22 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 8, 4, { 16, 16, 16 }, { 4, 4, 4 }, 413 /* struct th_pt */ },
	/* 23 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 8, 4, { 16, 16, 16 }, { 4, 4, 4 }, 426 /* const struct th_pt */ },
	/* 24 */ { EMU_HL_FUNCTION, 0, 1, 20, 4, { 0, 0, 0 }, { 0, 0, 0 }, 445 /* int (unsigned int, unsigned char *, unsigned int, unsigned int *) */ },
	/* 25 */ { EMU_HL_POINTER, 0, 12, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 511 /* unsigned char * */ },
	/* 26 */ { EMU_HL_FUNCTION, 0, 1, 24, 4, { 0, 0, 0 }, { 0, 0, 0 }, 527 /* int (unsigned int, const unsigned char *, unsigned int, unsigned int *) */ },
	/* 27 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 28, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 599 /* const unsigned char * */ },
	/* 28 */ { EMU_HL_UINT, EMU_HL_F_CHAR | EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32, 0, 0, 0, { 1, 1, 1 }, { 1, 1, 1 }, 621 /* const unsigned char */ },
	/* 29 */ { EMU_HL_FUNCTION, 0, 1, 28, 2, { 0, 0, 0 }, { 0, 0, 0 }, 641 /* int (struct th_rec *, int) */ },
	/* 30 */ { EMU_HL_FUNCTION, 0, 1, 30, 2, { 0, 0, 0 }, { 0, 0, 0 }, 668 /* int (const char *, unsigned int *) */ },
	/* 31 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 32, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 703 /* const char * */ },
	/* 32 */ { EMU_HL_SINT, EMU_HL_F_CHAR | EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32, 0, 0, 0, { 1, 1, 1 }, { 1, 1, 1 }, 716 /* const char */ },
	/* 33 */ { EMU_HL_FUNCTION, 0, 1, 32, 3, { 0, 0, 0 }, { 0, 0, 0 }, 727 /* int (const unsigned char *, unsigned int, unsigned int *) */ },
	/* 34 */ { EMU_HL_FUNCTION, 0, 1, 35, 2, { 0, 0, 0 }, { 0, 0, 0 }, 785 /* int (unsigned int, unsigned int) */ },
};

static const struct emu_hl_field fields[] = {
	{ 1, 0, 0, 0, { 0, 0, 0 }, 818 /* a */ },
	{ 5, 0, 0, 0, { 32, 32, 32 }, 820 /* b */ },
	{ 10, 0, 0, 0, { 64, 64, 64 }, 822 /* c */ },
	{ 10, 0, 0, 0, { 80, 80, 80 }, 824 /* d */ },
	{ 11, 0, 0, 0, { 96, 96, 96 }, 826 /* e */ },
	{ 5, 0, 0, 0, { 0, 0, 0 }, 828 /* n */ },
	{ 18, 0, 0, 0, { 32, 32, 32 }, 830 /* off */ },
	{ 19, 0, 0, 0, { 128, 128, 128 }, 834 /* row */ },
	{ 1, 0, 0, 0, { 0, 0, 0 }, 838 /* x */ },
	{ 1, 0, 0, 0, { 32, 32, 32 }, 840 /* y */ },
	{ 1, 0, 0, 0, { 64, 64, 64 }, 842 /* w */ },
	{ 1, 0, 0, 0, { 96, 96, 96 }, 844 /* h */ },
};

static const uint16_t params[] = {
	1, 1, 2, 4, 5, 8, 1, 1, 1, 1, 1, 1, 1, 2, 1, 4,
	16, 21, 5, 4, 5, 25, 5, 4, 5, 27, 5, 4, 8, 1, 31, 4,
	27, 5, 4, 5, 5,
};

static const struct emu_hl_ann anns[] = {
	{ 3, EMU_HL_A_OUT, 0 },
	{ 1, EMU_HL_A_OUT, 0 },
	{ 1, EMU_HL_A_OUT, 0 },
	{ 8, EMU_HL_A_OUT, 0 },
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
	{ 846 /* th_add */, 0, 0, 1 },
	{ 853 /* th_allocs */, 3, 1, 1 },
	{ 863 /* th_close */, 6, 2, 0 },
	{ 872 /* th_fill */, 7, 2, 1 },
	{ 880 /* th_mix */, 13, 3, 1 },
	{ 887 /* th_open */, 14, 4, 1 },
	{ 895 /* th_planes */, 15, 5, 1 },
	{ 905 /* th_rects */, 20, 6, 2 },
	{ 914 /* th_ring_read */, 24, 8, 3 },
	{ 927 /* th_ring_write */, 26, 11, 2 },
	{ 941 /* th_scale */, 29, 13, 1 },
	{ 950 /* th_strlen */, 30, 14, 2 },
	{ 960 /* th_sum */, 33, 16, 2 },
	{ 967 /* th_wait */, 34, 18, 0 },
};

const struct emu_hl_library emu_hl_lib_trivial = {
	"trivial", "libtrivial.dylib", strings,
	types, sizeof(types) / sizeof(types[0]),
	fields, params, anns,
	funcs, sizeof(funcs) / sizeof(funcs[0]),
	named, 0,
};
