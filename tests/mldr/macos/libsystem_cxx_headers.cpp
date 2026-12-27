// SPDX-License-Identifier: GPL-3.0-only
// objc4 is C++: every function our headers declare for it must keep its C name. libsystem_cxx_headers.sh checks the undefined symbols.
#include <os/lock.h>
#include <os/lock_private.h>
#include <pthread.h>
#include <pthread/tsd_private.h>
#include <stdlib.h>
#include <strings.h>
#include <unistd.h>

extern "C" const void *const table[];
#define F(name) reinterpret_cast<const void *>(name)
const void *const table[] = {
	F(os_unfair_lock_lock), F(os_unfair_lock_trylock), F(os_unfair_lock_unlock), F(os_unfair_lock_lock_with_options),
	F(os_unfair_recursive_lock_lock_with_options), F(os_unfair_recursive_lock_trylock), F(os_unfair_recursive_lock_unlock),
	F(os_unfair_recursive_lock_tryunlock4objc), F(pthread_key_init_np), F(arc4random_buf), F(arc4random_uniform), F(_Exit), F(fls),
	F(fsync), F(ftruncate), F(issetugid),
};
