/*
 * hv_sme_config.h — Hypervisor.framework (portable reimplementation)
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_SME_CONFIG__
#define HVF_HV_SME_CONFIG__

#if defined(__aarch64__) || defined(__arm64__)

#include <Hypervisor/hv_base.h>

HV_EXTERN_C_BEGIN

/*!
 * @abstract Returns the maximum streaming vector length (SVL) in bytes.
 * @result HV_SUCCESS on success, HV_UNSUPPORTED if SME is not supported.
 */
HV_EXPORT hv_return_t hv_sme_config_get_max_svl_bytes(size_t *value);

HV_EXTERN_C_END

#endif /* defined(__aarch64__) || defined(__arm64__) */

#endif /* HVF_HV_SME_CONFIG__ */
