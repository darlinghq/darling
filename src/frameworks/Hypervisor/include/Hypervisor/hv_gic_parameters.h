/*
 * hv_gic_parameters.h — Hypervisor.framework (portable reimplementation)
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_GIC_PARAMETERS__
#define HVF_HV_GIC_PARAMETERS__

#if defined(__aarch64__) || defined(__arm64__)

#include <Hypervisor/hv_base.h>
#include <Hypervisor/hv_gic_types.h>

HV_EXTERN_C_BEGIN

HV_EXPORT hv_return_t hv_gic_get_distributor_size(size_t *distributor_size);
HV_EXPORT hv_return_t hv_gic_get_distributor_base_alignment(
    size_t *distributor_base_alignment);
HV_EXPORT hv_return_t hv_gic_get_redistributor_region_size(
    size_t *redistributor_region_size);
HV_EXPORT hv_return_t hv_gic_get_redistributor_size(size_t *redistributor_size);
HV_EXPORT hv_return_t hv_gic_get_redistributor_base_alignment(
    size_t *redistributor_base_alignment);
HV_EXPORT hv_return_t hv_gic_get_msi_region_size(size_t *msi_region_size);
HV_EXPORT hv_return_t hv_gic_get_msi_region_base_alignment(
    size_t *msi_region_base_alignment);
HV_EXPORT hv_return_t hv_gic_get_spi_interrupt_range(uint32_t *spi_intid_base,
                                                     uint32_t *spi_intid_count);
HV_EXPORT hv_return_t hv_gic_get_intid(hv_gic_intid_t interrupt,
                                       uint32_t *intid);

HV_EXTERN_C_END

#endif /* defined(__aarch64__) || defined(__arm64__) */

#endif /* HVF_HV_GIC_PARAMETERS__ */
