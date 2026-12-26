/* SPDX-License-Identifier: GPL-3.0-only */
/* Host tool: prints a bridged library's stub manifest from its gen/<lib>.c, so hostlib-stubgen.py needs neither python
 * clang bindings nor a copy of the table. Build: cc -DHL_LIB=trivial hl_dump.c tests/mldr/macos/hostlib/gen/trivial.c
 * Output: "hash <16 hex digits>", then "func <slot> <name>" for every function in slot order (the table's name order).
 * Dies unless the names are strictly sorted: the host binary-searches them, so any other order would drift the slots. */
#include "hl_abi_hash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LIB_SYM_(n) emu_hl_lib_##n
#define LIB_SYM(n) LIB_SYM_(n)
extern const struct emu_hl_library LIB_SYM(HL_LIB);

int main(void)
{
	const struct emu_hl_library *l = &LIB_SYM(HL_LIB);
	for (size_t i = 1; i < l->nfuncs; i++)
		if (strcmp(emu_hl_name(l, l->funcs[i - 1].name), emu_hl_name(l, l->funcs[i].name)) >= 0) {
			fprintf(stderr, "hl_dump: funcs[] is not strictly sorted at %zu: slots would not match the host's lookup\n", i);
			return 1;
		}
	printf("hash %016llx\n", (unsigned long long)hl_abi_hash(l));
	for (size_t i = 0; i < l->nfuncs; i++) printf("func %zu %s\n", i, emu_hl_name(l, l->funcs[i].name));
	return 0;
}
