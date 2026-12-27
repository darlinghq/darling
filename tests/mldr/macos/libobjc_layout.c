// SPDX-License-Identifier: GPL-3.0-only
// Sizes and offsets of the types libobjc reads through headers that were not written for our libSystem (the wrapped APSL and LLVM ones). Built
// against the host SDK and against our header set (libobjc_run.sh); the two outputs must be equal.
#include <libunwind.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <mach/machine.h>
#include <stddef.h>
#include <stdio.h>
#ifdef GUEST
// Block_private.h is not in the host SDK. libobjc reads blocks through the xnu copy and libdispatch's runtime builds them, so the two must agree:
// these are libdispatch's values for the same names.
#include <Block_private.h>
_Static_assert(sizeof(struct Block_layout) == 32, "Block_layout");
_Static_assert(BLOCK_NEEDS_FREE == (1 << 24) && BLOCK_HAS_COPY_DISPOSE == (1 << 25) && BLOCK_IS_GLOBAL == (1 << 28) &&
	BLOCK_HAS_SIGNATURE == (1 << 30) && BLOCK_REFCOUNT_MASK == 0xfffe && BLOCK_DEALLOCATING == 1, "Block flags");
_Static_assert(sizeof(struct Block_descriptor_1) == 16, "Block_descriptor_1");
#endif
#define P(x) printf("%s=%zu\n", #x, (size_t)(x))
int main(void)
{
	P(sizeof(unw_proc_info_t)); P(sizeof(unw_word_t));
	P(offsetof(unw_proc_info_t, handler)); P(offsetof(unw_proc_info_t, lsda)); P(UNW_REG_IP); P(UNW_REG_SP); P(UNW_ESUCCESS);
	P(sizeof(cpu_type_t)); P(sizeof(cpu_subtype_t)); P(CPU_TYPE_ARM64); P(CPU_TYPE_X86_64);
	P(sizeof(struct mach_header_64)); P(sizeof(struct segment_command_64)); P(sizeof(struct section_64)); P(sizeof(struct dylib_command));
	P(sizeof(struct nlist_64)); P(sizeof(struct fat_header)); P(sizeof(struct fat_arch));
	P(MH_MAGIC_64); P(LC_SEGMENT_64); P(MH_DYLIB); P(MH_BUNDLE); P(MH_EXECUTE);
	return 0;
}
