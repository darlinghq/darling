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
// Implemented: exit, get_errno, sysconf, darling_thread_get_stack (the host's main stack, which must be below 4 GiB),
// malloc, free and realloc (guest memory, below 4 GiB), dserver_socket_address (a guest copy), inherited_nofile_limit
// (copied out to the guest fault-safely) and the darlingserver per-thread socket and process lifetime pipe calls.
// Not implemented: the dlopen family, darling_thread_create and darling_thread_terminate, sem_*, shm_*, native_fork and
// postfork_child, which need host pointers or a way to run guest code. Calling one says so on stderr, once per entry,
// and fails the way the host function does: NULL for those that return a pointer, -1 for those that return an int,
// -ENOSYS for native_fork; dlopen_fatal, dlsym_fatal and dlclose_fatal abort, as they do when they fail.
//
// Builds the table, in guest memory, on the first call and returns its guest address; later calls return the same one
// (and ignore `host`). Aborts, with a message, if the guest space cannot give it a page.
uint32_t fex_elfcalls32_table(const struct elf_calls* host);

// Answers the call of entry `index` (a syscall number minus DARLING_FEX_ELFCALL_SYSCALL_BASE) made by the guest in
// `state`: reads its arguments from the guest stack, stores the result in state->eax and returns it.
long fex_elfcalls32_dispatch(uint32_t index, struct fex_i386_state* state);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_FEX_ELFCALLS32_H_
