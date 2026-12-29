/*
 * hv_vm_types.h — Hypervisor.framework (portable reimplementation)
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_VM_TYPES__
#define HVF_HV_VM_TYPES__

#if defined(__aarch64__) || defined(__arm64__)

#include <Hypervisor/hv_base.h>

HV_EXTERN_C_BEGIN

/*!
 * @abstract Configuration object for hv_vm_create().
 * @discussion Retained/released with hv_vm_config_retain()/_release().
 */
typedef struct hv_vm_config_s *hv_vm_config_t;

/*!
 * @abstract Type of an Intermediate Physical Address (guest physical address).
 */
typedef uint64_t hv_ipa_t;

/*!
 * @abstract Guest physical memory region permissions for hv_vm_map()
 *           and hv_vm_protect().
 */
typedef uint64_t hv_memory_flags_t;

enum {
    HV_MEMORY_READ  = (1ull << 0),
    HV_MEMORY_WRITE = (1ull << 1),
    HV_MEMORY_EXEC  = (1ull << 2)
};

/*!
 * @abstract Granularity of the guest IPA space.
 */
typedef uint32_t hv_ipa_granule_t;

enum {
    HV_IPA_GRANULE_4KB  = 0,
    HV_IPA_GRANULE_16KB = 1,
    HV_IPA_GRANULE_64KB = 2
};

HV_EXTERN_C_END

#endif /* defined(__aarch64__) || defined(__arm64__) */

#endif /* HVF_HV_VM_TYPES__ */
