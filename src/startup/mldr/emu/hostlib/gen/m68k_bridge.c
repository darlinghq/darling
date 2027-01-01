// Written by hand in hostlib-gen.py's format from m68k_bridge.hostlib and m68k_bridge_flat.h (the generator does not run on macOS):
// hostlib_gen_check.py rebuilds it and fails on any difference, so change it with that script's --write.
// The functions libm68k_bridge.dylib exports, with their types in the i386, x86_64 and ppc32 ABIs.

#include "../../emu_hostlib.h"

static const char strings[] =
	"\0" "int (unsigned int)\0" "int\0" "unsigned int\0"
	"int (unsigned int, unsigned int, unsigned int, unsigned int, unsigned int, unsigned int *)\0" "unsigned int *\0"
	"int (unsigned int, unsigned int *)\0" "int (unsigned int, unsigned int, unsigned int, unsigned int *)\0"
	"int (unsigned int, unsigned int, unsigned int *)\0" "int (unsigned int, unsigned int)\0"
	"int (unsigned int, unsigned int, unsigned int)\0" "m68kb_clock_sync\0" "m68kb_create\0" "m68kb_destroy\0"
	"m68kb_fault_address\0" "m68kb_run\0" "m68kb_set_address_bits\0" "m68kb_set_stub\0" "m68kb_set_time_zone\0"
	"m68kb_trace_enabled\0" "m68kb_trace_set_lowmem_map\0" "m68kb_trace_set_traps\0"
	;

static const struct emu_hl_type types[] = {
	/* 0 */ { EMU_HL_FUNCTION, 0, 1, 0, 1, { 0, 0, 0 }, { 0, 0, 0 }, 1 /* int (unsigned int) */ },
	/* 1 */ { EMU_HL_SINT, EMU_HL_F_SAME, 0, 0, 0, { 4, 4, 4 }, { 4, 4, 4 }, 20 /* int */ },
	/* 2 */ { EMU_HL_UINT, EMU_HL_F_SAME, 0, 0, 0, { 4, 4, 4 }, { 4, 4, 4 }, 24 /* unsigned int */ },
	/* 3 */ { EMU_HL_FUNCTION, 0, 1, 1, 6, { 0, 0, 0 }, { 0, 0, 0 }, 37 /* int (unsigned int, unsigned int, unsigned int, unsigned int, unsigned int, unsigned int *) */ },
	/* 4 */ { EMU_HL_POINTER, 0, 2, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 128 /* unsigned int * */ },
	/* 5 */ { EMU_HL_FUNCTION, 0, 1, 7, 2, { 0, 0, 0 }, { 0, 0, 0 }, 143 /* int (unsigned int, unsigned int *) */ },
	/* 6 */ { EMU_HL_FUNCTION, 0, 1, 9, 4, { 0, 0, 0 }, { 0, 0, 0 }, 178 /* int (unsigned int, unsigned int, unsigned int, unsigned int *) */ },
	/* 7 */ { EMU_HL_FUNCTION, 0, 1, 13, 3, { 0, 0, 0 }, { 0, 0, 0 }, 241 /* int (unsigned int, unsigned int, unsigned int *) */ },
	/* 8 */ { EMU_HL_FUNCTION, 0, 1, 16, 2, { 0, 0, 0 }, { 0, 0, 0 }, 290 /* int (unsigned int, unsigned int) */ },
	/* 9 */ { EMU_HL_FUNCTION, 0, 1, 18, 3, { 0, 0, 0 }, { 0, 0, 0 }, 323 /* int (unsigned int, unsigned int, unsigned int) */ },
};

static const struct emu_hl_field fields[] = {
};

static const uint16_t params[] = {
	2, 2, 2, 2, 2, 2, 4, 2, 4, 2, 2, 2, 4, 2, 2, 4,
	2, 2, 2, 2, 2,
};

static const struct emu_hl_ann anns[] = {
	{ 6, EMU_HL_A_OUT, 0 },
	{ 2, EMU_HL_A_OUT, 0 },
	{ 4, EMU_HL_A_OUT, 0 },
	{ 3, EMU_HL_A_OUT, 0 },
	{ 4, EMU_HL_A_OUT, 0 },
	{ 2, EMU_HL_A_OUT, 0 },
};

static const struct emu_hl_named named[] = {
	{ 0, 0 },
};

static const struct emu_hl_func funcs[] = {
	{ 370 /* m68kb_clock_sync */, 0, 0, 0 },
	{ 387 /* m68kb_create */, 3, 0, 1 },
	{ 400 /* m68kb_destroy */, 0, 1, 0 },
	{ 414 /* m68kb_fault_address */, 5, 1, 1 },
	{ 434 /* m68kb_run */, 6, 2, 1 },
	{ 444 /* m68kb_set_address_bits */, 7, 3, 1 },
	{ 467 /* m68kb_set_stub */, 6, 4, 1 },
	{ 482 /* m68kb_set_time_zone */, 8, 5, 0 },
	{ 502 /* m68kb_trace_enabled */, 5, 5, 1 },
	{ 522 /* m68kb_trace_set_lowmem_map */, 9, 6, 0 },
	{ 549 /* m68kb_trace_set_traps */, 9, 6, 0 },
};

const struct emu_hl_library emu_hl_lib_m68k_bridge = {
	"m68k_bridge", "libm68k_bridge.dylib", strings,
	types, sizeof(types) / sizeof(types[0]),
	fields, params, anns,
	funcs, sizeof(funcs) / sizeof(funcs[0]),
	named, 0,
};
