/*
 * hv_gic_state.h — Hypervisor.framework (portable reimplementation)
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_GIC_STATE__
#define HVF_HV_GIC_STATE__

#if defined(__aarch64__) || defined(__arm64__)

#include <Hypervisor/hv_base.h>
#include <Hypervisor/hv_gic_types.h>

HV_EXTERN_C_BEGIN

/*!
 * @abstract Create a GIC state object representative of the current GIC state.
 * @result A new state object, or NULL if the state cannot be represented or
 *         no GIC is present. Release with hv_gic_state_release().
 * @discussion The VM must be stopped before calling.
 */
HV_EXPORT hv_gic_state_t hv_gic_state_create(void);

/*!
 * @abstract Retains a GIC state object.
 */
HV_EXPORT void hv_gic_state_retain(hv_gic_state_t state);

/*!
 * @abstract Releases a GIC state object.
 */
HV_EXPORT void hv_gic_state_release(hv_gic_state_t state);

/*!
 * @abstract Get the buffer size required to hold the GIC state.
 */
HV_EXPORT hv_return_t hv_gic_state_get_size(hv_gic_state_t state,
                                            size_t *gic_state_size);

/*!
 * @abstract Write the serialized GIC state into a caller-provided buffer.
 */
HV_EXPORT hv_return_t hv_gic_state_get_data(hv_gic_state_t state,
                                            void *gic_state_data);

HV_EXTERN_C_END

#endif /* defined(__aarch64__) || defined(__arm64__) */

#endif /* HVF_HV_GIC_STATE__ */
