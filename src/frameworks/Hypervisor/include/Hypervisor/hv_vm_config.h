/*
 * hv_vm_config.h — Hypervisor.framework (portable reimplementation)
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_VM_CONFIG__
#define HVF_HV_VM_CONFIG__

#if defined(__aarch64__) || defined(__arm64__)

#include <Hypervisor/hv_base.h>
#include <Hypervisor/hv_vm_types.h>

HV_EXTERN_C_BEGIN

/*!
 * @abstract Creates a VM configuration object with default values.
 * @result A new configuration object, or NULL on failure.
 * @discussion Release with hv_vm_config_release().
 */
HV_EXPORT hv_vm_config_t hv_vm_config_create(void);

/*!
 * @abstract Retains a VM configuration object.
 */
HV_EXPORT void hv_vm_config_retain(hv_vm_config_t config);

/*!
 * @abstract Releases a VM configuration object.
 */
HV_EXPORT void hv_vm_config_release(hv_vm_config_t config);

/*!
 * @abstract Return the maximum IPA size (in bits) supported by the host.
 */
HV_EXPORT hv_return_t hv_vm_config_get_max_ipa_size(uint32_t *ipa_bit_length);

/*!
 * @abstract Return the default IPA size (in bits) for a new VM.
 */
HV_EXPORT hv_return_t hv_vm_config_get_default_ipa_size(uint32_t *ipa_bit_length);

/*!
 * @abstract Set the IPA size of a VM configuration.
 */
HV_EXPORT hv_return_t hv_vm_config_set_ipa_size(hv_vm_config_t config,
                                                uint32_t ipa_bit_length);

/*!
 * @abstract Get the IPA size of a VM configuration.
 */
HV_EXPORT hv_return_t hv_vm_config_get_ipa_size(hv_vm_config_t config,
                                                uint32_t *ipa_bit_length);

/*!
 * @abstract Report whether EL2 (nested virtualization) is supported.
 */
HV_EXPORT hv_return_t hv_vm_config_get_el2_supported(bool *el2_supported);

/*!
 * @abstract Get whether EL2 is enabled in a VM configuration.
 */
HV_EXPORT hv_return_t hv_vm_config_get_el2_enabled(hv_vm_config_t config,
                                                   bool *el2_enabled);

/*!
 * @abstract Set whether EL2 is enabled in a VM configuration.
 */
HV_EXPORT hv_return_t hv_vm_config_set_el2_enabled(hv_vm_config_t config,
                                                   bool el2_enabled);

/*!
 * @abstract Return the default IPA granule for a new VM.
 */
HV_EXPORT hv_return_t hv_vm_config_get_default_ipa_granule(
    hv_ipa_granule_t *granule);

/*!
 * @abstract Get the IPA granule of a VM configuration.
 */
HV_EXPORT hv_return_t hv_vm_config_get_ipa_granule(hv_vm_config_t config,
                                                   hv_ipa_granule_t *granule);

/*!
 * @abstract Set the IPA granule of a VM configuration.
 */
HV_EXPORT hv_return_t hv_vm_config_set_ipa_granule(hv_vm_config_t config,
                                                   hv_ipa_granule_t granule);

HV_EXTERN_C_END

#endif /* defined(__aarch64__) || defined(__arm64__) */

#endif /* HVF_HV_VM_CONFIG__ */
