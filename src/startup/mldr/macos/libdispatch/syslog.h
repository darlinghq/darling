/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room BSD vsyslog declaration for libdispatch compile probing. */
#ifndef LS_LD_SYSLOG_H
#define LS_LD_SYSLOG_H

#include <stdarg.h>
#include_next <syslog.h>

#ifdef __cplusplus
extern "C" {
#endif
void vsyslog(int, const char *, va_list);
#ifdef __cplusplus
}
#endif

#endif
