/* SPDX-License-Identifier: GPL-3.0-only */
/* Host tool: prints a bridged library's stub manifest from its gen/<lib>.c, so hostlib-stubgen.py needs neither python
 * clang bindings nor a copy of the table. Build: cc -DHL_LIB=trivial -DHL_LIB_INDEX=HL_LIB_TEST_TRIVIAL hl_dump.c
 * tests/mldr/macos/hostlib/gen/trivial.c (the index is the library's number in hl_slots.h).
 * Output: "hash <16 hex digits>", "base 0x<the first trap number>", then "func <slot> <name>" for every function in slot
 * order (the table's name order).
 * Dies unless the names are strictly sorted: the host binary-searches them, so any other order would drift the slots. */
#include "hl_abi_hash.h"
#include "hl_slots.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LIB_SYM_(n) emu_hl_lib_##n
#define LIB_SYM(n) LIB_SYM_(n)
extern const struct emu_hl_library LIB_SYM(HL_LIB);

int main(void)
{
	const struct emu_hl_library *l = &LIB_SYM(HL_LIB);
	if (HL_LIB_INDEX >= HL_LIB_COUNT || l->nfuncs > HL_LIB_SLOTS) {
		fprintf(stderr, "hl_dump: %s: library index %u (of %u) or %zu functions (of %u slots) do not fit\n", l->name, (unsigned)HL_LIB_INDEX, HL_LIB_COUNT, l->nfuncs, HL_LIB_SLOTS);
		return 1;
	}
	for (size_t i = 1; i < l->nfuncs; i++)
		if (strcmp(emu_hl_name(l, l->funcs[i - 1].name), emu_hl_name(l, l->funcs[i].name)) >= 0) {
			fprintf(stderr, "hl_dump: funcs[] is not strictly sorted at %zu: slots would not match the host's lookup\n", i);
			return 1;
		}
	printf("hash %016llx\n", (unsigned long long)hl_abi_hash(l, HL_LIB_BASE(HL_LIB_INDEX)));
	printf("base 0x%08x\n", HL_LIB_BASE(HL_LIB_INDEX));
	for (size_t i = 0; i < l->nfuncs; i++) printf("func %zu %s\n", i, emu_hl_name(l, l->funcs[i].name));
	return 0;
}
