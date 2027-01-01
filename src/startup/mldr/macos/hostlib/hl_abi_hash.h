/* SPDX-License-Identifier: GPL-3.0-only */
/* The description hash of a bridged library: FNV-1a (64 bit) over its function names in slot order and every type
 * size, alignment, flag, field offset and annotation, parameter and Darwin arm64 layout of its gen/<lib>.c table.
 * hl_dump.c prints it for the stub generator; the host computes it again from the table it links and compares it
 * with the stub's ___dh_abi_hash, so a stub generated from another table is refused at start-up instead of calling
 * the wrong slot. It starts with the library's name and its first trap number (the base), so a stub of another library,
 * or of the same functions at other numbers, is refused too. Words are fed as little-endian bytes, so the value does not depend on the host or guest byte
 * order. */
#ifndef HL_ABI_HASH_H
#define HL_ABI_HASH_H
#include "../../emu/emu_hostlib.h"

static inline uint64_t hl_fnv(uint64_t h, uint32_t v)
{
	for (int i = 0; i < 4; i++) { h ^= (uint8_t)(v >> (8 * i)); h *= 0x100000001b3ull; }
	return h;
}

static inline uint64_t hl_abi_hash(const struct emu_hl_library *l, uint32_t base)
{
	uint64_t h = 0xcbf29ce484222325ull;
	for (const char *s = l->name; ; s++) { h = hl_fnv(h, (uint8_t)*s); if (!*s) break; }
	h = hl_fnv(h, base);
	for (size_t i = 0; i < l->nfuncs; i++) {
		for (const char *s = emu_hl_name(l, l->funcs[i].name); ; s++) { h = hl_fnv(h, (uint8_t)*s); if (!*s) break; }
		h = hl_fnv(h, l->funcs[i].type);
		for (unsigned a = 0; a < l->funcs[i].ann_count; a++) {
			const struct emu_hl_ann *n = &l->anns[l->funcs[i].ann_first + a];
			h = hl_fnv(hl_fnv(hl_fnv(h, n->arg), n->kind), n->value);
		}
	}
	for (size_t i = 0; i < l->ntypes; i++) {
		const struct emu_hl_type *t = &l->types[i];
		h = hl_fnv(hl_fnv(hl_fnv(hl_fnv(hl_fnv(h, t->kind), t->flags), t->ref), t->first), t->count);
		for (int k = 0; k < EMU_HL_ABI_COUNT; k++) h = hl_fnv(hl_fnv(h, t->size[k]), t->align[k]);
		if (t->kind == EMU_HL_FUNCTION)
			for (uint32_t p = 0; p < t->count; p++) h = hl_fnv(h, l->params[t->first + p]);
		if (t->kind == EMU_HL_STRUCT || t->kind == EMU_HL_UNION)
			for (uint32_t f = 0; f < t->count; f++) {
				const struct emu_hl_field *fl = &l->fields[t->first + f];
				h = hl_fnv(hl_fnv(hl_fnv(hl_fnv(h, fl->type), fl->bits), fl->ann), fl->count);
				for (int k = 0; k < EMU_HL_ABI_COUNT; k++) h = hl_fnv(h, fl->offset_bits[k]);
			}
	}
	const struct emu_hl_layout *a = l->darwin_arm64;
	if (a) {
		for (size_t i = 0; i < l->ntypes; i++) h = hl_fnv(hl_fnv(h, a->types[i].size), a->types[i].align);
		size_t nf = 0; /* the fields of all structs and unions: the table has no count of its own */
		for (size_t i = 0; i < l->ntypes; i++)
			if (l->types[i].kind == EMU_HL_STRUCT || l->types[i].kind == EMU_HL_UNION) nf += l->types[i].count;
		for (size_t i = 0; i < nf; i++) h = hl_fnv(hl_fnv(h, a->field_offsets[i]), a->field_bytes ? a->field_bytes[i] : 0);
		for (size_t i = 0; i < l->nfuncs; i++) h = hl_fnv(h, a->unsupported_functions[i]);
	}
	return h;
}
#endif
