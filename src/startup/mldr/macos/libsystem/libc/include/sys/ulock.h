/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin sys/ulock.h for the private libSystem, written clean-room from public XNU ulock ABI constants. */
#ifndef LS_SYS_ULOCK_H
#define LS_SYS_ULOCK_H

#include <stdint.h>
#include <sys/cdefs.h>

#define UL_COMPARE_AND_WAIT           1
#define UL_UNFAIR_LOCK                2
#define UL_COMPARE_AND_WAIT_SHARED    3
#define UL_UNFAIR_LOCK64_SHARED       4
#define UL_COMPARE_AND_WAIT64         5
#define UL_COMPARE_AND_WAIT64_SHARED  6

#define UL_OPCODE_MASK                0x000000FFu
#define UL_FLAGS_MASK                 0xFFFFFF00u

#define ULF_WAKE_ALL                  0x00000100u
#define ULF_WAKE_THREAD               0x00000200u
#define ULF_WAKE_ALLOW_NON_OWNER      0x00000400u

#define ULF_WAIT_WORKQ_DATA_CONTENTION 0x00010000u
#define ULF_WAIT_CANCEL_POINT         0x00020000u
#define ULF_WAIT_ADAPTIVE_SPIN        0x00040000u
#define ULF_NO_ERRNO                  0x01000000u

__BEGIN_DECLS
int __ulock_wait(uint32_t operation, void *addr, uint64_t value, uint32_t timeout);
int __ulock_wake(uint32_t operation, void *addr, uint64_t wake_value);
__END_DECLS

#endif
