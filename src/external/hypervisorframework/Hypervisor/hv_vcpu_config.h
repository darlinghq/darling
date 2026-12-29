/*
 * hv_vcpu_config.h — Hypervisor.framework (portable reimplementation)
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_VCPU_CONFIG__
#define HVF_HV_VCPU_CONFIG__

#if defined(__aarch64__) || defined(__arm64__)

#include <Hypervisor/hv_base.h>
#include <Hypervisor/hv_vcpu_types.h>

HV_EXTERN_C_BEGIN

/*!
 * @abstract Creates a vcpu configuration object.
 * @result A new vcpu configuration object. Release with
 *         hv_vcpu_config_release() when no longer used.
 */
HV_EXPORT hv_vcpu_config_t hv_vcpu_config_create(void);

/*!
 * @abstract Retains a vcpu configuration object.
 */
HV_EXPORT void hv_vcpu_config_retain(hv_vcpu_config_t config);

/*!
 * @abstract Releases a vcpu configuration object.
 */
HV_EXPORT void hv_vcpu_config_release(hv_vcpu_config_t config);

/*!
 * @abstract Return the given feature register value for a configuration.
 */
HV_EXPORT hv_return_t hv_vcpu_config_get_feature_reg(hv_vcpu_config_t config,
                                                     hv_feature_reg_t feature_reg,
                                                     uint64_t *value);

/*!
 * @abstract Return the CCSIDR_EL1 values for a given cache type.
 */
HV_EXPORT hv_return_t hv_vcpu_config_get_ccsidr_el1_sys_reg_values(
    hv_vcpu_config_t config, hv_cache_type_t cache_type,
    uint64_t values[8]);

HV_EXTERN_C_END

#endif /* defined(__aarch64__) || defined(__arm64__) */

#endif /* HVF_HV_VCPU_CONFIG__ */
