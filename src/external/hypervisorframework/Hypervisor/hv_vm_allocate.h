/*
 * hv_vm_allocate.h — Hypervisor.framework (portable reimplementation)
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_VM_ALLOCATE__
#define HVF_HV_VM_ALLOCATE__

#include <Hypervisor/hv_base.h>

HV_EXTERN_C_BEGIN

/*!
 * @abstract Memory allocation flags.
 */
enum {
    HV_ALLOCATE_DEFAULT = 0
};

typedef uint64_t hv_allocate_flags_t;

HV_EXTERN_C_END

#endif /* HVF_HV_VM_ALLOCATE__ */
