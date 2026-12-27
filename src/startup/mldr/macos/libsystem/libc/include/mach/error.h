/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach error.h for the private libSystem, written clean-room from public Mach error encoding constants. */
#ifndef LS_MACH_ERROR_CODES_H
#define LS_MACH_ERROR_CODES_H

#define err_system(x)       ((signed)((((unsigned)(x)) & 0x3fu) << 26))
#define err_sub(x)          (((x) & 0xfff) << 14)
#define err_get_system(err) (((err) >> 26) & 0x3f)
#define err_get_sub(err)    (((err) >> 14) & 0xfff)
#define system_emask        ((signed)0xfc000000u)
#define code_emask          0x3fff
#define err_get_code(err)   ((err) & code_emask)

#define err_mach_ipc        err_system(0x4)
#define err_local           err_system(0x3e)

#endif
