/*
 * hv_gic.h — Hypervisor.framework (portable reimplementation)
 *
 * GICv3 device control. On Linux this drives the in-kernel KVM vGICv3
 * through the device-control API.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_GIC__
#define HVF_HV_GIC__

#if defined(__aarch64__) || defined(__arm64__)

#include <Hypervisor/hv_base.h>
#include <Hypervisor/hv_gic_types.h>

HV_EXTERN_C_BEGIN

/*!
 * @abstract Create and configure the virtual GIC for the current VM.
 * @param gic_config GIC configuration, or NULL for the default.
 * @result HV_SUCCESS on success, an error code otherwise.
 * @discussion Must be called after hv_vm_create().
 */
HV_EXPORT hv_return_t hv_gic_create(hv_gic_config_t gic_config);

/*!
 * @abstract Sets the level of a shared peripheral interrupt.
 * @param intid Interrupt identifier (must be an SPI).
 * @param level true for asserted, false for deasserted.
 */
HV_EXPORT hv_return_t hv_gic_set_spi(uint32_t intid, bool level);

/*!
 * @abstract Sends a message-signalled interrupt.
 * @param address Guest physical address of the MSI frame register.
 * @param intid   Interrupt identifier to signal.
 */
HV_EXPORT hv_return_t hv_gic_send_msi(hv_ipa_t address, uint32_t intid);

/*!
 * @abstract Read a GIC distributor register.
 */
HV_EXPORT hv_return_t hv_gic_get_distributor_reg(hv_gic_distributor_reg_t reg,
                                                 uint64_t *value);

/*!
 * @abstract Write a GIC distributor register.
 */
HV_EXPORT hv_return_t hv_gic_set_distributor_reg(hv_gic_distributor_reg_t reg,
                                                 uint64_t value);

/*!
 * @abstract Get the redistributor base address of a vCPU.
 */
HV_EXPORT hv_return_t hv_gic_get_redistributor_base(
    hv_vcpu_t vcpu, hv_ipa_t *redistributor_base_address);

/*!
 * @abstract Read a GIC redistributor register for a vCPU.
 */
HV_EXPORT hv_return_t hv_gic_get_redistributor_reg(
    hv_vcpu_t vcpu, hv_gic_redistributor_reg_t reg, uint64_t *value);

/*!
 * @abstract Write a GIC redistributor register for a vCPU.
 */
HV_EXPORT hv_return_t hv_gic_set_redistributor_reg(
    hv_vcpu_t vcpu, hv_gic_redistributor_reg_t reg, uint64_t value);

/*!
 * @abstract Read a GIC CPU interface system register.
 */
HV_EXPORT hv_return_t hv_gic_get_icc_reg(hv_vcpu_t vcpu, hv_gic_icc_reg_t reg,
                                         uint64_t *value);

/*!
 * @abstract Write a GIC CPU interface system register.
 */
HV_EXPORT hv_return_t hv_gic_set_icc_reg(hv_vcpu_t vcpu, hv_gic_icc_reg_t reg,
                                         uint64_t value);

/*!
 * @abstract Read a GIC virtualization control system register.
 */
HV_EXPORT hv_return_t hv_gic_get_ich_reg(hv_vcpu_t vcpu, hv_gic_ich_reg_t reg,
                                         uint64_t *value);

/*!
 * @abstract Write a GIC virtualization control system register.
 */
HV_EXPORT hv_return_t hv_gic_set_ich_reg(hv_vcpu_t vcpu, hv_gic_ich_reg_t reg,
                                         uint64_t value);

/*!
 * @abstract Read a GIC virtual CPU interface system register.
 */
HV_EXPORT hv_return_t hv_gic_get_icv_reg(hv_vcpu_t vcpu, hv_gic_icv_reg_t reg,
                                         uint64_t *value);

/*!
 * @abstract Write a GIC virtual CPU interface system register.
 */
HV_EXPORT hv_return_t hv_gic_set_icv_reg(hv_vcpu_t vcpu, hv_gic_icv_reg_t reg,
                                         uint64_t value);

/*!
 * @abstract Read a GIC MSI frame register.
 */
HV_EXPORT hv_return_t hv_gic_get_msi_reg(hv_gic_msi_reg_t reg, uint64_t *value);

/*!
 * @abstract Write a GIC MSI frame register.
 */
HV_EXPORT hv_return_t hv_gic_set_msi_reg(hv_gic_msi_reg_t reg, uint64_t value);

/*!
 * @abstract Restore GIC state from a previously captured buffer.
 */
HV_EXPORT hv_return_t hv_gic_set_state(const void *gic_state_data,
                                       size_t gic_state_size);

/*!
 * @abstract Reset the GIC to its initial state.
 */
HV_EXPORT hv_return_t hv_gic_reset(void);

HV_EXTERN_C_END

#endif /* defined(__aarch64__) || defined(__arm64__) */

#endif /* HVF_HV_GIC__ */
