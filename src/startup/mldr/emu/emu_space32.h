#ifndef _MLDR_EMU_SPACE32_H_
#define _MLDR_EMU_SPACE32_H_

#include "../loader.h"

#ifdef __cplusplus
extern "C" {
#endif

// The parts of an i386 guest's address space that mldr lays out before it loads the image: the guest space (the
// allocator of emu_guest_alloc32.h) is created first, then the commpage is mapped as the host's own read-only
// page at 0xffff0000 (outside the guest's reach: it cannot unmap or change it), and the main thread's stack is mapped
// in full right below it, with a guard page at its low end. The stack is the size of RLIMIT_STACK, at most 8 MiB and at
// least `min_stack_size`. It sets lr->stack_top (the end of the mapping: the commpage address, or where the mapping
// could be placed if that range is taken) and lr->stack_map_size (without the guard page). Exits on failure.
void emu_space32_setup(struct load_results* lr, unsigned long min_stack_size);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_SPACE32_H_
