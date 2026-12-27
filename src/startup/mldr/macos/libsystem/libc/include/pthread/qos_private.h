/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin pthread/qos_private.h for libdispatch clean-room compile probing. */
#ifndef LS_PTHREAD_QOS_PRIVATE_H
#define LS_PTHREAD_QOS_PRIVATE_H

#include <stdint.h>
#include <pthread/qos.h>

typedef unsigned long pthread_priority_t;
#define QOS_CLASS_MAINTENANCE 0x05
#define PTHREAD_MAX_PARALLELISM_PHYSICAL 0x1
#define _PTHREAD_PRIORITY_FLAGS_MASK (~0xfffffful)
#define _PTHREAD_PRIORITY_QOS_CLASS_MASK 0x00ffff00ul
#define _PTHREAD_PRIORITY_QOS_CLASS_SHIFT (8ull)
#define _PTHREAD_PRIORITY_PRIORITY_MASK 0x000000fful
#define _PTHREAD_PRIORITY_ENFORCE_FLAG  0x10000000ul

__BEGIN_DECLS
int pthread_qos_max_parallelism(qos_class_t qos, unsigned long flags);
int _pthread_workloop_destroy(uint64_t workloop_id);
__END_DECLS

#endif
