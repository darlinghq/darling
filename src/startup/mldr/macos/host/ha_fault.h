/* SPDX-License-Identifier: GPL-3.0-only */
/* HA-fault: what a host fault context says. Only the JIT harness needs it, and FEX is arm64-host only. */
#ifndef MACMLDR_HA_FAULT_H
#define MACMLDR_HA_FAULT_H

#include <stdint.h>
#include <sys/ucontext.h>

#if defined(__aarch64__)
/* ESR data fault status: 0x21 is alignment (also on a PROT_NONE page), 0x07 is a denied page */
#define HA_FAULT_ALIGN 0x21
static inline unsigned ha_fault_status(const void *uc) { return ((const ucontext_t *)uc)->uc_mcontext->__es.__esr & 0x3f; }
static inline int ha_fault_is_write(const void *uc) { return (((const ucontext_t *)uc)->uc_mcontext->__es.__esr >> 6) & 1; }
static inline uint64_t ha_fault_pc(const void *uc) { return ((const ucontext_t *)uc)->uc_mcontext->__ss.__pc; }
static inline void ha_fault_set_pc(void *uc, uint64_t pc) { ((ucontext_t *)uc)->uc_mcontext->__ss.__pc = pc; }
/* x0..x30 then sp, contiguous */
static inline uint64_t *ha_fault_gprs(void *uc) { return (uint64_t *)&((ucontext_t *)uc)->uc_mcontext->__ss.__x[0]; }
#else
#error "unsupported host architecture"
#endif

#endif
