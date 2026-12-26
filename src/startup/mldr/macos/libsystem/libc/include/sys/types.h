/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal POSIX/BSD sys/types.h for the private libSystem, written clean-room from POSIX and Darwin LP64 widths. */
#ifndef LS_SYS_TYPES_H
#define LS_SYS_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <sys/cdefs.h>

#ifndef _LS_SSIZE_T_DEFINED
#define _LS_SSIZE_T_DEFINED
typedef long ssize_t;
#endif
#ifndef _LS_PID_T_DEFINED
#define _LS_PID_T_DEFINED
typedef int pid_t;
#endif
#ifndef _LS_OFF_T_DEFINED
#define _LS_OFF_T_DEFINED
typedef long long off_t;
#endif
#ifndef _LS_TIME_T_DEFINED
#define _LS_TIME_T_DEFINED
typedef long time_t;
#endif
#ifndef _LS_CLOCK_T_DEFINED
#define _LS_CLOCK_T_DEFINED
typedef unsigned long clock_t;
#endif
#ifndef _LS_CLOCKID_T_DEFINED
#define _LS_CLOCKID_T_DEFINED
typedef int clockid_t;
#endif

typedef unsigned int uid_t;
typedef unsigned int gid_t;
typedef unsigned int id_t;
typedef unsigned short mode_t;
typedef int dev_t;
typedef uint64_t ino_t;
typedef unsigned short nlink_t;
typedef int64_t blkcnt_t;
typedef int blksize_t;
typedef int32_t suseconds_t;
typedef uint32_t useconds_t;
typedef uint32_t socklen_t;
#ifndef _LS_MACH_PORT_T_DEFINED
#define _LS_MACH_PORT_T_DEFINED
typedef unsigned int mach_port_t;
#endif
typedef uint32_t u_int32_t;
typedef uint16_t u_int16_t;
typedef uint8_t u_int8_t;
typedef uint64_t u_int64_t;
typedef unsigned char u_char;
typedef unsigned short u_short;
typedef unsigned int u_int;
typedef unsigned long u_long;
typedef char *caddr_t;
typedef int64_t register_t;
typedef uint64_t rlim_t;
typedef int key_t;

#if defined(__cplusplus)
static inline int32_t major(uint32_t x) { return (int32_t)((x >> 24) & 0xffu); }
static inline int32_t minor(uint32_t x) { return (int32_t)(x & 0xffffffu); }
static inline dev_t makedev(uint32_t x, uint32_t y) { return (dev_t)((x << 24) | (y & 0xffffffu)); }
#else
#define major(x)     ((int32_t)(((uint32_t)(x) >> 24) & 0xff))
#define minor(x)     ((int32_t)((x) & 0xffffff))
#define makedev(x, y) ((dev_t)(((uint32_t)(x) << 24) | ((uint32_t)(y) & 0xffffff)))
#endif

#endif
