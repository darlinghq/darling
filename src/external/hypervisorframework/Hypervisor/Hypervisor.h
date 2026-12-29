/*
 * Hypervisor.h — Hypervisor.framework (portable reimplementation)
 *
 * Umbrella header. Selects the public API surface for the target
 * architecture: the arm64 slice (KVM/GICv3) or the x86_64 slice (VMX).
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HYPERVISOR__
#define HVF_HYPERVISOR__

#if defined(__aarch64__) || defined(__arm64__)

#include <Hypervisor/hv_base.h>
#include <Hypervisor/hv_vm_types.h>
#include <Hypervisor/hv_vcpu_types.h>

#include <Hypervisor/hv_vm.h>
#include <Hypervisor/hv_vm_allocate.h>
#include <Hypervisor/hv_vm_config.h>
#include <Hypervisor/hv_vcpu.h>
#include <Hypervisor/hv_vcpu_config.h>

#include <Hypervisor/hv_gic.h>
#include <Hypervisor/hv_gic_config.h>
#include <Hypervisor/hv_gic_parameters.h>
#include <Hypervisor/hv_gic_state.h>
#include <Hypervisor/hv_gic_types.h>

#include <Hypervisor/hv_sme_config.h>

#elif defined(__x86_64__)

#include <Hypervisor/hv_base.h>
#include <Hypervisor/hv_vm_allocate.h>

#include <Hypervisor/hv.h>
#include <Hypervisor/hv_arch_vmx.h>
#include <Hypervisor/hv_arch_x86.h>
#include <Hypervisor/hv_error.h>
#include <Hypervisor/hv_intr.h>
#include <Hypervisor/hv_types.h>
#include <Hypervisor/hv_vmx.h>

#endif /* __aarch64__ || __arm64__ / __x86_64__ */

#endif /* HVF_HYPERVISOR__ */
