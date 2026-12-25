/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal POSIX syslog.h for the private libSystem, written clean-room from POSIX. */
#ifndef LS_SYSLOG_H
#define LS_SYSLOG_H

#include <sys/cdefs.h>

#define LOG_EMERG   0
#define LOG_ALERT   1
#define LOG_CRIT    2
#define LOG_ERR     3
#define LOG_WARNING 4
#define LOG_NOTICE  5
#define LOG_INFO    6
#define LOG_DEBUG   7

#define LOG_PID    0x01
#define LOG_CONS   0x02
#define LOG_NDELAY 0x08

__BEGIN_DECLS
void openlog(const char *, int, int);
void syslog(int, const char *, ...) __printflike(2, 3);
void closelog(void);
__END_DECLS

#endif
