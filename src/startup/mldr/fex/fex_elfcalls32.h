#ifndef _MLDR_FEX_ELFCALLS32_H_
#define _MLDR_FEX_ELFCALLS32_H_

#include <stdint.h>
#include "fex_bridge.h"

#ifdef __cplusplus
extern "C" {
#endif

// The elf_calls table of an i386 guest: what Darwin's i386 libsystem_kernel calls back into mldr for. struct elf_calls
// holds 64-bit host function pointers, so the guest gets a table of 32-bit pointers to guest code instead: one 8-byte
// stub per entry (`mov $nr, %eax; int $0x80; ret`), which the i386 syscall dispatcher answers with the same host
// function, on arguments it reads from the guest's stack (cdecl). `nr` is DARLING_FEX_ELFCALL_SYSCALL_BASE plus the
// entry's index in struct elf_calls.
//
// Implemented: dlopen, dlclose, dlerror, dlopen_fatal and dlclose_fatal (32-bit refcounted handles and per-thread
// guest dlerror buffers), exit, get_errno, sysconf, darling_thread_create, darling_thread_terminate,
// darling_thread_get_stack (the host's main stack, which must be below 4 GiB), sem_*, shm_*, malloc, free and realloc
// (guest memory, below 4 GiB), dserver_socket_address (a guest copy), inherited_nofile_limit (copied out to the guest
// fault-safely), native_fork, postfork_child, and the darlingserver per-thread socket and process lifetime pipe calls.
// Not implemented: dlsym and dlsym_fatal. Calling one says so on stderr, once per entry, and fails the way the host
// function does: NULL for dlsym; dlsym_fatal aborts, as it does when it fails.
//
// Builds the table, in guest memory, on the first call and returns its guest address; later calls return the same one
// (updating the host table if `host` is non-NULL). Aborts, with a message, if the guest space cannot give it a page.
uint32_t fex_elfcalls32_table(const struct elf_calls* host);

// Answers the call of entry `index` (a syscall number minus DARLING_FEX_ELFCALL_SYSCALL_BASE) made by the guest in
// `state`: reads its arguments from the guest stack, stores the result in state->eax and returns it.
long fex_elfcalls32_dispatch(uint32_t index, struct fex_i386_state* state);

void fex_elfcalls32_fork_lock(void);
void fex_elfcalls32_fork_unlock_parent(void);
void fex_elfcalls32_fork_reset_child(void);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_FEX_ELFCALLS32_H_
