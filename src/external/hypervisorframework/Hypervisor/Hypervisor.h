/*
 * Hypervisor.h — Hypervisor.framework (portable reimplementation)
 *
 * Umbrella header for the arm64 API surface. On Linux the backing
 * implementation is KVM (/dev/kvm); see README for backend selection.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HYPERVISOR__
#define HVF_HYPERVISOR__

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

#endif /* HVF_HYPERVISOR__ */
