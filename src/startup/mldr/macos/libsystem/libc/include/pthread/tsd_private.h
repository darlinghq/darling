/* SPDX-License-Identifier: GPL-3.0-only */
/* Thread-specific data names objc4 and CoreFoundation use, written clean-room from the public names and key numbers. This libSystem has
 * no kernel-set TSD slots, so the direct forms are the plain calls. */
#ifndef LS_PTHREAD_TSD_PRIVATE_H
#define LS_PTHREAD_TSD_PRIVATE_H

#include <pthread.h>

/* Apple's framework key ranges: objc 40-49, CoreFoundation 50-59 */
#define __PTK_FRAMEWORK_OBJC_KEY0 40
#define __PTK_FRAMEWORK_OBJC_KEY1 41
#define __PTK_FRAMEWORK_OBJC_KEY2 42
#define __PTK_FRAMEWORK_OBJC_KEY3 43
#define __PTK_FRAMEWORK_OBJC_KEY4 44
#define __PTK_FRAMEWORK_OBJC_KEY5 45
#define __PTK_FRAMEWORK_OBJC_KEY6 46
#define __PTK_FRAMEWORK_OBJC_KEY7 47
#define __PTK_FRAMEWORK_OBJC_KEY8 48
#define __PTK_FRAMEWORK_OBJC_KEY9 49
#define __PTK_FRAMEWORK_COREFOUNDATION_KEY0 50
#define __PTK_FRAMEWORK_COREFOUNDATION_KEY1 51
#define __PTK_FRAMEWORK_COREFOUNDATION_KEY2 52
#define __PTK_FRAMEWORK_COREFOUNDATION_KEY3 53
#define __PTK_FRAMEWORK_COREFOUNDATION_KEY4 54
#define __PTK_FRAMEWORK_COREFOUNDATION_KEY5 55
#define __PTK_FRAMEWORK_COREFOUNDATION_KEY6 56
#define __PTK_FRAMEWORK_COREFOUNDATION_KEY7 57
#define __PTK_FRAMEWORK_COREFOUNDATION_KEY8 58
#define __PTK_FRAMEWORK_COREFOUNDATION_KEY9 59

#define _PTHREAD_TSD_SLOT_PTHREAD_SELF 0 /* no kernel-set slots: objc4 only names it */

#ifdef __cplusplus
extern "C" {
#endif
int pthread_key_init_np(int, void (*)(void *));
int pthread_main_np(void);
int pthread_is_threaded_np(void);
int pthread_getname_np(pthread_t, char *, size_t);

static inline void *_pthread_getspecific_direct(unsigned long k) { return pthread_getspecific((pthread_key_t)k); }
static inline int _pthread_setspecific_direct(unsigned long k, void *v) { return pthread_setspecific((pthread_key_t)k, v); }
static inline int _pthread_has_direct_tsd(void) { return 0; }
#ifdef __cplusplus
}
#endif

#endif
