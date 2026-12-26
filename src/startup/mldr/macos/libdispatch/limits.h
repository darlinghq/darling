/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room POSIX PATH_MAX addition for libdispatch compile probing. */
#ifndef LS_LD_LIMITS_H
#define LS_LD_LIMITS_H

#include_next <limits.h>

#ifndef PATH_MAX
#define PATH_MAX 1024
#endif

#endif
