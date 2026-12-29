/*
 * hv_error.h — Hypervisor.framework x86_64 public API (portable reimplementation)
 *
 * Error-subsystem identifiers for the x86_64 return codes. The hv_return_t
 * type and HV_* values themselves are shared and live in hv_base.h.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_ERROR__
#define HVF_HV_ERROR__

#if defined(__x86_64__)

#include <Hypervisor/hv_base.h>

/* Mach error subsystem used by the x86_64 Hypervisor return codes. */
#ifndef err_sub_hypervisor
#define err_sub_hypervisor (0xba5 << 14)
#endif

#ifndef err_common_hypervisor
#define err_common_hypervisor ((int)0xfae94000u)
#endif

#endif /* __x86_64__ */

#endif /* HVF_HV_ERROR__ */
