/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach policy.h for the private libSystem, written clean-room from public XNU policy constants. */
#ifndef LS_MACH_POLICY_H
#define LS_MACH_POLICY_H

typedef int policy_t;

#define POLICY_NULL          0
#define POLICY_TIMESHARE     1
#define POLICY_RR            2
#define POLICY_FIFO          4
#define POLICYCLASS_FIXEDPRI (POLICY_RR | POLICY_FIFO)

#endif
