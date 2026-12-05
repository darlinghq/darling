#ifndef _MLDR_EMU_HOSTOBJ32_H_
#define _MLDR_EMU_HOSTOBJ32_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// What an i386 guest gets in place of host data: copies below 4 GiB.

// A block the guest must never free (a live Display, Screen or XImage shadow); only its host owner may.
#define EMU_ARENA32_SHADOW 1u

enum emu_arena32_free_result {
	EMU_ARENA32_FREED,
	EMU_ARENA32_NOT_ARENA,   // not the start of a block: ignored, which is what XFree does with foreign memory
	EMU_ARENA32_SHADOW_REFUSED,
	EMU_ARENA32_DOUBLE_FREE,
};

// Zeroed, 16-byte aligned block in guest memory below 4 GiB. 0 with errno set on failure (EINVAL, ENOMEM).
uint32_t emu_arena32_alloc(size_t size, unsigned flags);

// `as_host_owner` is false for the guest's XFree and true for the code that created a shadow block.
enum emu_arena32_free_result emu_arena32_free(uint32_t addr, bool as_host_owner);

// The arena lock is never held across a host call or a guest callback.
void emu_hostobj32_fork_lock(void);
void emu_hostobj32_fork_reset(void);
void emu_hostobj32_fork_unlock(bool is_child);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_HOSTOBJ32_H_
