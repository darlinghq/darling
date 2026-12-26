/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room C++ overload shim for upstream tsd.h passing uintptr_t to pthread_mach_thread_np. */
#ifndef LS_LD_PTHREAD_H
#define LS_LD_PTHREAD_H

#include_next <pthread.h>

#ifdef __cplusplus
#include <stdint.h>

static inline mach_port_t pthread_mach_thread_np(uintptr_t t) {
	return pthread_mach_thread_np(reinterpret_cast<pthread_t>(t));
}
#endif

#endif
