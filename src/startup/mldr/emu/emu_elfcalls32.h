#ifndef _MLDR_EMU_ELFCALLS32_H_
#define _MLDR_EMU_ELFCALLS32_H_

#include <stdbool.h>
#include <stdint.h>
#include "emu_bridge.h"

#ifdef __cplusplus
extern "C" {
#endif

// The elf_calls table of an i386 guest: what Darwin's i386 libsystem_kernel calls back into mldr for. struct elf_calls
// holds 64-bit host function pointers, so the guest gets a table of 32-bit pointers to guest code instead: one stub per
// entry (emu_stub32.h), which the i386 dispatcher answers with the same host function, on arguments it reads from the
// guest's stack (cdecl). `nr` is DARLING_EMU_ELFCALL_SYSCALL_BASE plus the entry's index in struct elf_calls.
//
// Implemented: dlopen, dlclose, dlsym, dlerror and dl*_fatal (32-bit refcounted handles, < 4 GiB dlsym stubs and
// per-thread guest dlerror buffers), exit, get_errno, sysconf, darling_thread_create, darling_thread_terminate,
// darling_thread_get_stack (below 4 GiB), sem_*, shm_*, malloc, free and realloc (guest memory, below 4 GiB),
// dserver_socket_address (a guest copy), inherited_nofile_limit (copied out fault-safely), native_fork, postfork_child,
// free_host_block, and the darlingserver per-thread socket and process lifetime pipe calls. Unset host hooks log once and return NULL/-1.
//
// Builds the table, in guest memory, on the first call and returns its guest address; later calls return the same one
// (updating the host table if `host` is non-NULL). Aborts, with a message, if the guest space cannot give it a page.
uint32_t emu_elfcalls32_table(const struct elf_calls* host);
// The same for a PowerPC guest: big-endian pointers to PowerPC stubs, which the ppc backend hands to
// emu_elfcalls32_dispatch with the arguments of r3 and up in an i386 frame (emu/ppc/emu_ppc.c). A process has one
// guest architecture: only one of the two is called.
uint32_t emu_elfcalls32_ppc_table(const struct elf_calls* host);

struct darling_thread_create_callbacks;
// The host functions that call the callbacks a guest passes to darling_thread_create, given the guest address of its
// table; NULL, with errno set, if it cannot be read or no more tables fit. Without one (an i386 guest) the callbacks
// are i386 code. A PowerPC guest sets its own (emu/ppc/emu_ppc.c).
typedef const struct darling_thread_create_callbacks* (*emu_elfcalls32_wrap_callbacks_fn)(uint32_t table);
void emu_elfcalls32_set_thread_callbacks_wrapper(emu_elfcalls32_wrap_callbacks_fn wrap);

// Answers the call of entry `index` (a syscall number minus DARLING_EMU_ELFCALL_SYSCALL_BASE) made by the guest in
// `state`: reads its arguments from the guest stack, stores the result in state->eax and returns it.
long emu_elfcalls32_dispatch(uint32_t index, struct emu_i386_state* state);

// The calls of the guest's stubs into mldr (emu_stub32.h), whatever CPU backend took them: the elf_calls entries and
// the dlsym'd host functions (emu_dlsym32.h), by the number in state->eax. Returns false for a number no stub has;
// otherwise answers the call, with its result in `state` and in *ret, and returns true.
bool emu_stub32_dispatch(struct emu_i386_state* state, long* ret);

void emu_elfcalls32_fork_lock(void);
void emu_elfcalls32_fork_unlock_parent(void);
void emu_elfcalls32_fork_reset_child(void);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_ELFCALLS32_H_
