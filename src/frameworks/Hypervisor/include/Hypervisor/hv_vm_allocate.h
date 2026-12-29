/*
 * hv_vm_allocate.h — Hypervisor.framework (portable reimplementation)
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_VM_ALLOCATE__
#define HVF_HV_VM_ALLOCATE__

#include <Hypervisor/hv_base.h>

#if defined(__x86_64__)
#include <Hypervisor/hv_error.h>
#endif

HV_EXTERN_C_BEGIN

/*!
 * @abstract Memory allocation flags.
 */
enum {
    HV_ALLOCATE_DEFAULT = 0
};

typedef uint64_t hv_allocate_flags_t;

#if defined(__x86_64__)

/* Allocates anonymous memory suitable for mapping as guest memory. */
HV_EXPORT hv_return_t hv_vm_allocate(void **uvap, size_t size,
                                     hv_allocate_flags_t flags);

/* Releases memory obtained from hv_vm_allocate(). */
HV_EXPORT hv_return_t hv_vm_deallocate(void *uva, size_t size);

#endif /* __x86_64__ */

HV_EXTERN_C_END

#endif /* HVF_HV_VM_ALLOCATE__ */
