/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room wrapper around libSystem pthread.h for C++ sources in darling-libdispatch.
 * Upstream shims/tsd.h:332 passes (uintptr_t)pthread_self() to pthread_mach_thread_np(). */
#ifndef LS_LD_PTHREAD_H
#define LS_LD_PTHREAD_H

#include_next <pthread.h>

#ifdef __cplusplus
#include <stdint.h>
static inline mach_port_t
pthread_mach_thread_np(uintptr_t t)
{
	return pthread_mach_thread_np((pthread_t)t);
}
extern "C" pthread_key_t _dispatch_mach_special_reply_key(void);
#else
extern pthread_key_t _dispatch_mach_special_reply_key(void);
#endif

#ifndef __TSD_MACH_SPECIAL_REPLY
#define __TSD_MACH_SPECIAL_REPLY _dispatch_mach_special_reply_key()
#endif

#endif
