/*
 * hv_base.h — Hypervisor.framework (portable reimplementation)
 *
 * Public base types and error codes. Signature-compatible with Apple's
 * Hypervisor.framework arm64 surface so that existing clients (Darling,
 * emulators, VMMs) compile and run unmodified.
 *
 * The backing implementation is selectable at build time:
 *   - Linux: /dev/kvm via the kvm ioctl ABI (default)
 *   - macOS: the kernel hypervisor through Apple's own framework
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_BASE__
#define HVF_HV_BASE__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#if defined(__cplusplus)
#define HV_EXTERN_C_BEGIN extern "C" {
#define HV_EXTERN_C_END   }
#else
#define HV_EXTERN_C_BEGIN
#define HV_EXTERN_C_END
#endif

#if defined(_WIN32)
#define HV_EXPORT __declspec(dllexport)
#else
#define HV_EXPORT __attribute__((visibility("default")))
#endif

#define HV_API_AVAILABLE_ARM64(...)
#define HV_API_AVAILABLE_X86_64(...)

HV_EXTERN_C_BEGIN

/*!
 * @enum       hv_return_t
 * @abstract   Hypervisor Framework return codes.
 * @discussion
 *   The numeric values below intentionally match the historical x86_64
 *   definitions (err_common_hypervisor | n) so that code which compares
 *   against raw constants keeps working on arm64.
 */
enum {
    HV_SUCCESS            = 0,
    HV_ERROR              = (int)0xfae94001,
    HV_BUSY               = (int)0xfae94002,
    HV_BAD_ARGUMENT       = (int)0xfae94003,
    HV_NO_RESOURCES       = (int)0xfae94005,
    HV_NO_DEVICE          = (int)0xfae94006,
    HV_DENIED             = (int)0xfae94007,
    HV_FAULT              = (int)0xfae94008,
    HV_UNSUPPORTED        = (int)0xfae9400f
};

typedef int hv_return_t;

HV_EXTERN_C_END

#endif /* HVF_HV_BASE__ */
