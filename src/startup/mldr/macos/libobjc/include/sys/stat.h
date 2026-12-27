/* SPDX-License-Identifier: GPL-3.0-only */
/* The private libSystem's sys/stat.h plus ALLPERMS, the 07777 mode mask. */
#ifndef LS_OBJC_SYS_STAT_H
#define LS_OBJC_SYS_STAT_H
#include_next <sys/stat.h>
#ifndef ALLPERMS
#define ALLPERMS 07777
#endif
#endif
