#ifndef _MLDR_FEX_SYSCALL32_H_
#define _MLDR_FEX_SYSCALL32_H_

#include <stdint.h>
#include "fex_bridge.h"

#ifdef __cplusplus
extern "C" {
#endif

// The syscall dispatcher of an i386 guest: Linux i386 `int $0x80` calls translated to the aarch64 host kernel's,
// through a table keyed by the i386 syscall number. A call the table does not translate fails with -ENOSYS and
// a message on stderr that names it (once per number); it never succeeds silently.
#define FEX_SYSCALL32_MAX 400

// Handles the call in state->eax (arguments in ebx, ecx, edx, esi, edi, ebp), stores the result in eax (a
// negative errno as the kernel returns it) and returns it.
long fex_linux_syscall32_dispatch(struct fex_i386_state* state);

// The name of the i386 syscall `nr` if the table knows it, translated or not, else NULL.
const char* fex_syscall32_name(uint32_t nr);
int fex_syscall32_is_translated(uint32_t nr);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_FEX_SYSCALL32_H_
