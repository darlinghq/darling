/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin sys/sysctl.h for the private libSystem, written clean-room from public BSD/Darwin sysctl numbers. */
#ifndef LS_SYS_SYSCTL_H
#define LS_SYS_SYSCTL_H

#include <sys/types.h>

#define CTL_KERN 1
#define CTL_HW   6

#define KERN_OSVERSION 65
#define HW_NCPU        3
#define HW_PAGESIZE    7
#define HW_MEMSIZE     24
#define HW_AVAILCPU    25

__BEGIN_DECLS
int sysctl(int *, u_int, void *, size_t *, void *, size_t);
int sysctlbyname(const char *, void *, size_t *, void *, size_t);
__END_DECLS

#endif
