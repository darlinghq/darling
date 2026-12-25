/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach sync_policy.h for the private libSystem, written clean-room from public Mach ABI constants. */
#ifndef LS_MACH_SYNC_POLICY_H
#define LS_MACH_SYNC_POLICY_H

typedef int sync_policy_t;

#define SYNC_POLICY_FIFO           0x0
#define SYNC_POLICY_FIXED_PRIORITY 0x1
#define SYNC_POLICY_REVERSED       0x2
#define SYNC_POLICY_ORDER_MASK     0x3
#define SYNC_POLICY_LIFO           (SYNC_POLICY_FIFO | SYNC_POLICY_REVERSED)

#endif
