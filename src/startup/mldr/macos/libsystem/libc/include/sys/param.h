/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal BSD sys/param.h for the private libSystem, written clean-room. */
#ifndef LS_SYS_PARAM_H
#define LS_SYS_PARAM_H

#include <limits.h>
#include <sys/types.h>

#define MAXPATHLEN     1024
#define MAXHOSTNAMELEN 256
#ifndef MIN
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef MAX
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#endif
#ifndef howmany
#define howmany(x, y) (((x) + ((y) - 1)) / (y))
#endif
#ifndef roundup
#define roundup(x, y) (howmany((x), (y)) * (y))
#endif
#ifndef powerof2
#define powerof2(x) ((((x) - 1) & (x)) == 0)
#endif

#endif
