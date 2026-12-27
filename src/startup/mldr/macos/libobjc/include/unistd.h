/* SPDX-License-Identifier: GPL-3.0-only */
/* The private libSystem's unistd.h plus geteuid, which libSystem exports and its header does not yet declare. */
#ifndef LS_OBJC_UNISTD_H
#define LS_OBJC_UNISTD_H
#include_next <unistd.h>
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
uid_t geteuid(void);
#ifdef __cplusplus
}
#endif
#endif
