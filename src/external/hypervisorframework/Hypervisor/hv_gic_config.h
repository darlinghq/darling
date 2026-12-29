/*
 * hv_gic_config.h — Hypervisor.framework (portable reimplementation)
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_GIC_CONFIG__
#define HVF_HV_GIC_CONFIG__

#if defined(__aarch64__) || defined(__arm64__)

#include <Hypervisor/hv_base.h>
#include <Hypervisor/hv_gic_types.h>

HV_EXTERN_C_BEGIN

/*!
 * @abstract Create a GIC configuration object.
 * @result A new GIC configuration object. Release with
 *         hv_gic_config_release() when no longer needed.
 * @discussion Create the GIC configuration after the VM has been created.
 */
HV_EXPORT hv_gic_config_t hv_gic_config_create(void);

/*!
 * @abstract Retains a GIC configuration object.
 */
HV_EXPORT void hv_gic_config_retain(hv_gic_config_t config);

/*!
 * @abstract Releases a GIC configuration object.
 */
HV_EXPORT void hv_gic_config_release(hv_gic_config_t config);

/*!
 * @abstract Set the GIC distributor region base address.
 * @discussion Aligned to hv_gic_get_distributor_base_alignment().
 */
HV_EXPORT hv_return_t hv_gic_config_set_distributor_base(
    hv_gic_config_t config, hv_ipa_t distributor_base_address);

/*!
 * @abstract Set the GIC redistributor region base address.
 * @discussion Aligned to hv_gic_get_redistributor_base_alignment().
 */
HV_EXPORT hv_return_t hv_gic_config_set_redistributor_base(
    hv_gic_config_t config, hv_ipa_t redistributor_base_address);

/*!
 * @abstract Set the GIC MSI region base address.
 * @discussion Also set the interrupt range with
 *             hv_gic_config_set_msi_interrupt_range().
 */
HV_EXPORT hv_return_t hv_gic_config_set_msi_region_base(
    hv_gic_config_t config, hv_ipa_t msi_region_base_address);

/*!
 * @abstract Sets the range of MSIs supported.
 * @param msi_intid_base Lowest MSI interrupt number.
 * @param msi_intid_count Number of MSIs.
 * @discussion Must fall inside hv_gic_get_spi_interrupt_range().
 */
HV_EXPORT hv_return_t hv_gic_config_set_msi_interrupt_range(
    hv_gic_config_t config, uint32_t msi_intid_base, uint32_t msi_intid_count);

HV_EXTERN_C_END

#endif /* defined(__aarch64__) || defined(__arm64__) */

#endif /* HVF_HV_GIC_CONFIG__ */
