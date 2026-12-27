/* SPDX-License-Identifier: GPL-3.0-only */
/* The private libSystem's pthread.h plus the Darwin names for its mutex and rwlock types, which objc-os.h uses. */
#ifndef LS_OBJC_PTHREAD_H
#define LS_OBJC_PTHREAD_H
#include_next <pthread.h>
typedef pthread_mutex_t __darwin_pthread_mutex_t;
typedef pthread_rwlock_t __darwin_pthread_rwlock_t;
#endif
