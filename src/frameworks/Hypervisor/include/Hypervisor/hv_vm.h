/*
 * hv_vm.h — Hypervisor.framework (portable reimplementation)
 *
 * VM lifecycle and guest physical memory management.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_VM__
#define HVF_HV_VM__

#if defined(__aarch64__) || defined(__arm64__)

#include <Hypervisor/hv_base.h>
#include <Hypervisor/hv_vm_types.h>

HV_EXTERN_C_BEGIN

/*!
 * @abstract Return the maximum number of vcpus supported.
 * @param max_vcpu_count Pointer to the max vcpu count (written on success).
 * @result HV_SUCCESS on success, an error code otherwise.
 */
HV_EXPORT hv_return_t hv_vm_get_max_vcpu_count(uint32_t *max_vcpu_count);

/*!
 * @abstract Creates a VM instance for the current process.
 * @param config Configuration. Pass NULL for the default configuration.
 * @result HV_SUCCESS on success, an error code otherwise.
 * @discussion There can be at most one VM per process.
 */
HV_EXPORT hv_return_t hv_vm_create(hv_vm_config_t config);

/*!
 * @abstract Destroys the VM instance associated with the current process.
 * @result HV_SUCCESS on success, an error code otherwise.
 * @discussion Requires all vCPUs be destroyed.
 */
HV_EXPORT hv_return_t hv_vm_destroy(void);

/*!
 * @abstract Maps a region of the current process into guest physical address
 *           space.
 * @param addr  Page aligned virtual address in the current process.
 * @param ipa   Page aligned address in the guest physical address space.
 * @param size  Size in bytes (must be a multiple of the page size).
 * @param flags READ, WRITE and EXECUTE permissions of the region.
 * @result HV_SUCCESS on success, an error code otherwise.
 */
HV_EXPORT hv_return_t hv_vm_map(void *addr, hv_ipa_t ipa, size_t size,
                                hv_memory_flags_t flags);

/*!
 * @abstract Unmaps a region in the guest physical address space of the VM.
 */
HV_EXPORT hv_return_t hv_vm_unmap(hv_ipa_t ipa, size_t size);

/*!
 * @abstract Modifies the permissions of a region in the guest physical
 *           address space of the VM.
 */
HV_EXPORT hv_return_t hv_vm_protect(hv_ipa_t ipa, size_t size,
                                    hv_memory_flags_t flags);

/*!
 * @abstract Allocate anonymous memory suitable to be mapped as guest memory.
 * @param uvap  Returned virtual address of the allocated memory.
 * @param size  Size in bytes (must be a multiple of the page size).
 * @param flags Memory allocation flags (HV_ALLOCATE_DEFAULT).
 * @result HV_SUCCESS on success, an error code otherwise.
 * @discussion Deallocate with hv_vm_deallocate().
 */
HV_EXPORT hv_return_t hv_vm_allocate(void **uvap, size_t size,
                                     uint64_t flags);

/*!
 * @abstract Deallocate memory previously allocated by hv_vm_allocate().
 */
HV_EXPORT hv_return_t hv_vm_deallocate(void *uva, size_t size);

/*!
 * @abstract Invalidate stage-1 TLB entries overlapping a guest address range.
 * @discussion
 *   Implemented with the KVM guest-memory-cache flush. Optional for a correct
 *   VMM, but avoids stale translations after the guest rewrites its own page
 *   tables.
 */
HV_EXPORT hv_return_t hv_vm_invalidate_tlb(hv_ipa_t ipa, size_t size);

HV_EXTERN_C_END

#endif /* defined(__aarch64__) || defined(__arm64__) */

#endif /* HVF_HV_VM__ */
