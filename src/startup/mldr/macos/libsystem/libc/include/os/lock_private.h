/* SPDX-License-Identifier: GPL-3.0-only */
/* The private os_unfair_lock additions objc4 uses, written clean-room from the public names. The inline forms call the
 * exported functions: nothing here reads thread-local state. */
#ifndef LS_OS_LOCK_PRIVATE_H
#define LS_OS_LOCK_PRIVATE_H

#include <os/lock.h>

typedef uint32_t os_unfair_lock_options_t;
#define OS_UNFAIR_LOCK_NONE 0u
#define OS_UNFAIR_LOCK_DATA_SYNCHRONIZATION 0x00010000u
#define OS_UNFAIR_LOCK_ADAPTIVE_SPIN 0x00040000u

typedef struct os_unfair_recursive_lock_s {
	os_unfair_lock ourl_lock;
	uint32_t ourl_count;
} os_unfair_recursive_lock, *os_unfair_recursive_lock_t;

#define OS_UNFAIR_RECURSIVE_LOCK_INIT ((os_unfair_recursive_lock){ OS_UNFAIR_LOCK_INIT, 0 })

__BEGIN_DECLS
void os_unfair_lock_lock_with_options(os_unfair_lock_t lock, os_unfair_lock_options_t options);
void os_unfair_recursive_lock_lock_with_options(os_unfair_recursive_lock_t lock, os_unfair_lock_options_t options);
bool os_unfair_recursive_lock_trylock(os_unfair_recursive_lock_t lock);
void os_unfair_recursive_lock_unlock(os_unfair_recursive_lock_t lock);
bool os_unfair_recursive_lock_tryunlock4objc(os_unfair_recursive_lock_t lock);

static inline void os_unfair_lock_lock_with_options_inline(os_unfair_lock_t lock, os_unfair_lock_options_t options)
{
	os_unfair_lock_lock_with_options(lock, options);
}
static inline void os_unfair_lock_unlock_inline(os_unfair_lock_t lock) { os_unfair_lock_unlock(lock); }
static inline void os_unfair_recursive_lock_lock(os_unfair_recursive_lock_t lock)
{
	os_unfair_recursive_lock_lock_with_options(lock, OS_UNFAIR_LOCK_NONE);
}
__END_DECLS

#endif
