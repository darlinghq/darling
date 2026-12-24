/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin sys/mount.h for the private libSystem, written clean-room. */
#ifndef LS_SYS_MOUNT_H
#define LS_SYS_MOUNT_H

#include <sys/types.h>
#include <sys/param.h>

#define VQ_NOTRESP      0x0001
#define VQ_NEEDAUTH     0x0002
#define VQ_LOWDISK      0x0004
#define VQ_MOUNT        0x0008
#define VQ_UNMOUNT      0x0010
#define VQ_DEAD         0x0020
#define VQ_ASSIST       0x0040
#define VQ_NOTRESPLOCK  0x0080
#define VQ_UPDATE       0x0100
#define VQ_VERYLOWDISK  0x0200
#define VQ_SYNCEVENT    0x0400
#define VQ_SERVEREVENT  0x0800
#define VQ_QUOTA        0x1000
#define VQ_NEARLOWDISK  0x2000
#define VQ_DESIRED_DISK 0x4000

#endif
