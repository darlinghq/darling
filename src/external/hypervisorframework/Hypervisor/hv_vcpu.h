/*
 * hv_vcpu.h — Hypervisor.framework (portable reimplementation)
 *
 * vCPU lifecycle, register access, execution and interrupt control.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_VCPU__
#define HVF_HV_VCPU__

#if defined(__aarch64__) || defined(__arm64__)

#include <Hypervisor/hv_base.h>
#include <Hypervisor/hv_vcpu_types.h>

HV_EXTERN_C_BEGIN

/*!
 * @abstract Creates a vCPU instance for the current thread.
 * @param vcpu   Pointer to the vCPU ID (written on success).
 * @param exit   Pointer to the vCPU exit information pointer.
 * @param config Configuration, or NULL for the default.
 * @result HV_SUCCESS on success, an error code otherwise.
 * @discussion
 *   Each thread can only have one vCPU associated at a time. The exit
 *   structure stays owned by the framework and remains valid until
 *   hv_vcpu_destroy().
 */
HV_EXPORT hv_return_t hv_vcpu_create(hv_vcpu_t *vcpu,
                                     hv_vcpu_exit_t **exit,
                                     hv_vcpu_config_t config);

/*!
 * @abstract Destroys the vCPU instance associated with the current thread.
 */
HV_EXPORT hv_return_t hv_vcpu_destroy(hv_vcpu_t vcpu);

/*!
 * @abstract Read a vCPU general purpose register.
 */
HV_EXPORT hv_return_t hv_vcpu_get_reg(hv_vcpu_t vcpu, hv_reg_t reg,
                                      uint64_t *value);

/*!
 * @abstract Write a vCPU general purpose register.
 */
HV_EXPORT hv_return_t hv_vcpu_set_reg(hv_vcpu_t vcpu, hv_reg_t reg,
                                      uint64_t value);

/*!
 * @abstract Read a vCPU SIMD&FP register.
 */
HV_EXPORT hv_return_t hv_vcpu_get_simd_fp_reg(hv_vcpu_t vcpu,
                                              hv_simd_fp_reg_t reg,
                                              hv_simd_fp_uchar16_t *value);

/*!
 * @abstract Write a vCPU SIMD&FP register.
 */
HV_EXPORT hv_return_t hv_vcpu_set_simd_fp_reg(hv_vcpu_t vcpu,
                                              hv_simd_fp_reg_t reg,
                                              hv_simd_fp_uchar16_t value);

/*!
 * @abstract Read a vCPU system register.
 */
HV_EXPORT hv_return_t hv_vcpu_get_sys_reg(hv_vcpu_t vcpu, hv_sys_reg_t reg,
                                          uint64_t *value);

/*!
 * @abstract Write a vCPU system register.
 */
HV_EXPORT hv_return_t hv_vcpu_set_sys_reg(hv_vcpu_t vcpu, hv_sys_reg_t reg,
                                          uint64_t value);

/*!
 * @abstract Get the pending state of an interrupt type.
 */
HV_EXPORT hv_return_t hv_vcpu_get_pending_interrupt(hv_vcpu_t vcpu,
                                                    hv_interrupt_type_t type,
                                                    bool *pending);

/*!
 * @abstract Set the pending state of an interrupt type.
 */
HV_EXPORT hv_return_t hv_vcpu_set_pending_interrupt(hv_vcpu_t vcpu,
                                                    hv_interrupt_type_t type,
                                                    bool pending);

/*!
 * @abstract Get whether debug exceptions are trapped to the VMM.
 */
HV_EXPORT hv_return_t hv_vcpu_get_trap_debug_exceptions(hv_vcpu_t vcpu,
                                                        bool *value);

/*!
 * @abstract Set whether debug exceptions are trapped to the VMM.
 */
HV_EXPORT hv_return_t hv_vcpu_set_trap_debug_exceptions(hv_vcpu_t vcpu,
                                                        bool value);

/*!
 * @abstract Get whether debug register accesses are trapped to the VMM.
 */
HV_EXPORT hv_return_t hv_vcpu_get_trap_debug_reg_accesses(hv_vcpu_t vcpu,
                                                          bool *value);

/*!
 * @abstract Set whether debug register accesses are trapped to the VMM.
 */
HV_EXPORT hv_return_t hv_vcpu_set_trap_debug_reg_accesses(hv_vcpu_t vcpu,
                                                          bool value);

/*!
 * @abstract Executes the vCPU until an exit condition occurs.
 * @result HV_SUCCESS on success, an error code otherwise.
 * @discussion On success the vCPU exit structure passed to
 *             hv_vcpu_create() describes why the guest exited.
 */
HV_EXPORT hv_return_t hv_vcpu_run(hv_vcpu_t vcpu);

/*!
 * @abstract Forces an immediate return from hv_vcpu_run() on the given vCPUs.
 */
HV_EXPORT hv_return_t hv_vcpus_exit(hv_vcpu_t *vcpus, uint32_t vcpu_count);

/*!
 * @abstract Get the cumulative execution time of the vCPU in nanoseconds.
 */
HV_EXPORT hv_return_t hv_vcpu_get_exec_time(hv_vcpu_t vcpu, uint64_t *time);

/*!
 * @abstract Get whether the virtual timer is masked.
 */
HV_EXPORT hv_return_t hv_vcpu_get_vtimer_mask(hv_vcpu_t vcpu,
                                              bool *vtimer_is_masked);

/*!
 * @abstract Set whether the virtual timer is masked.
 */
HV_EXPORT hv_return_t hv_vcpu_set_vtimer_mask(hv_vcpu_t vcpu,
                                              bool vtimer_is_masked);

/*!
 * @abstract Get the virtual timer offset in nanoseconds.
 */
HV_EXPORT hv_return_t hv_vcpu_get_vtimer_offset(hv_vcpu_t vcpu,
                                                uint64_t *vtimer_offset);

/*!
 * @abstract Set the virtual timer offset in nanoseconds.
 */
HV_EXPORT hv_return_t hv_vcpu_set_vtimer_offset(hv_vcpu_t vcpu,
                                                uint64_t vtimer_offset);

/* ---- SME (optional; HV_UNSUPPORTED where the backend cannot provide it) ---- */

HV_EXPORT hv_return_t hv_vcpu_get_sme_state(hv_vcpu_t vcpu,
                                            hv_vcpu_sme_state_t *sme_state);
HV_EXPORT hv_return_t hv_vcpu_set_sme_state(hv_vcpu_t vcpu,
                                            const hv_vcpu_sme_state_t *sme_state);
HV_EXPORT hv_return_t hv_vcpu_get_sme_z_reg(hv_vcpu_t vcpu, hv_sme_z_reg_t reg,
                                            uint8_t *value, size_t length);
HV_EXPORT hv_return_t hv_vcpu_set_sme_z_reg(hv_vcpu_t vcpu, hv_sme_z_reg_t reg,
                                            const uint8_t *value, size_t length);
HV_EXPORT hv_return_t hv_vcpu_get_sme_p_reg(hv_vcpu_t vcpu, hv_sme_p_reg_t reg,
                                            uint8_t *value, size_t length);
HV_EXPORT hv_return_t hv_vcpu_set_sme_p_reg(hv_vcpu_t vcpu, hv_sme_p_reg_t reg,
                                            const uint8_t *value, size_t length);
HV_EXPORT hv_return_t hv_vcpu_get_sme_za_reg(hv_vcpu_t vcpu, uint8_t *value,
                                             size_t length);
HV_EXPORT hv_return_t hv_vcpu_set_sme_za_reg(hv_vcpu_t vcpu,
                                             const uint8_t *value,
                                             size_t length);
HV_EXPORT hv_return_t hv_vcpu_get_sme_zt0_reg(hv_vcpu_t vcpu,
                                              hv_sme_zt0_uchar64_t *value);
HV_EXPORT hv_return_t hv_vcpu_set_sme_zt0_reg(hv_vcpu_t vcpu,
                                              const hv_sme_zt0_uchar64_t *value);

HV_EXTERN_C_END

#endif /* defined(__aarch64__) || defined(__arm64__) */

#endif /* HVF_HV_VCPU__ */
