/*
 * No-device backend.  Active on macOS for the supported slices (arm64 and
 * x86_64) and on Linux for any of them the KVM backends do not cover: Linux
 * arm64 is served by hv_backend_linux.c and Linux x86_64 by
 * hv_backend_linux_x86.c.  For every supported slice exactly one of the
 * backend files is non-empty; on an unsupported architecture (Apple never
 * shipped a 32-bit slice) all of them are empty.
 */
#if (defined(__APPLE__) || defined(__linux__)) && \
    (defined(__aarch64__) || defined(__arm64__) || defined(__x86_64__)) && \
    !(defined(__linux__) && (defined(__aarch64__) || defined(__arm64__) || \
                             defined(__x86_64__)))

#if defined(__x86_64__) && !defined(__aarch64__) && !defined(__arm64__)

/*
 * hv_backend_macos.c — no-device x86_64 backend.
 *
 * macOS has no /dev/kvm and this framework must not recurse into Apple's own
 * hypervisor, so the x86_64 slice reports HV_NO_DEVICE from hv_vm_create().
 * The backend exists so the framework builds, links and exposes the x86_64
 * entry points on macOS, matching the arm64 conformance harness below.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#include "hv_x86_internal.h"

hv_return_t hv_x86_backend_probe_vm(void)
{
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_capability(uint32_t capability, uint64_t *value)
{
    if (value == NULL)
        return HV_BAD_ARGUMENT;
    if (capability == HV_CAP_VCPUMAX) {
        *value = 0;
        return HV_SUCCESS;
    }
    if (capability == HV_CAP_ADDRSPACEMAX) {
        *value = 1;
        return HV_SUCCESS;
    }
    return HV_BAD_ARGUMENT;
}

hv_return_t hv_x86_backend_create_vm(hv_x86_vm_t *vm, hv_vm_options_t flags)
{
    (void)flags;
    vm->kvm_fd = -1;
    vm->vm_fd = -1;
    vm->max_vcpus = 0;
    vm->irqchip = false;
    return HV_NO_DEVICE;
}

void hv_x86_backend_destroy_vm(hv_x86_vm_t *vm)
{
    vm->kvm_fd = -1;
    vm->vm_fd = -1;
}

hv_return_t hv_x86_backend_mem_map(void *addr, hv_gpaddr_t gpa, size_t size,
                                   hv_memory_flags_t flags)
{
    (void)addr; (void)gpa; (void)size; (void)flags;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_mem_unmap(hv_gpaddr_t gpa, size_t size)
{
    (void)gpa; (void)size;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_mem_protect(hv_gpaddr_t gpa, size_t size,
                                       hv_memory_flags_t flags)
{
    (void)gpa; (void)size; (void)flags;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_create(hv_x86_vcpu_t *st, uint32_t kvm_id)
{
    (void)st; (void)kvm_id;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_destroy(hv_x86_vcpu_t *st)
{
    (void)st;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_run(hv_x86_vcpu_t *st)
{
    (void)st;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_kick(hv_x86_vcpu_t *st)
{
    (void)st;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_invalidate_tlb(hv_x86_vcpu_t *st)
{
    (void)st;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_set_tsc(hv_x86_vcpu_t *st, uint64_t tsc)
{
    (void)st; (void)tsc;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_set_tsc_relative(hv_x86_vcpu_t *st,
                                                 int64_t offset)
{
    (void)st; (void)offset;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_vmx_status(hv_x86_vcpu_t *st, uint32_t *status)
{
    (void)st; (void)status;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_read_fpstate(hv_x86_vcpu_t *st, void *buffer,
                                             size_t size)
{
    (void)st; (void)buffer; (void)size;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_write_fpstate(hv_x86_vcpu_t *st,
                                              const void *buffer, size_t size)
{
    (void)st; (void)buffer; (void)size;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_read_msr(hv_x86_vcpu_t *st, uint32_t msr,
                                         uint64_t *value)
{
    (void)st; (void)msr; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_write_msr(hv_x86_vcpu_t *st, uint32_t msr,
                                          uint64_t value)
{
    (void)st; (void)msr; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_msr_supported(hv_x86_vcpu_t *st, uint32_t msr,
                                              bool *readable, bool *writable)
{
    (void)st; (void)msr; (void)readable; (void)writable;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vmcs_read(hv_x86_vcpu_t *st, uint32_t field,
                                     uint64_t *value)
{
    (void)st; (void)field; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vmcs_write(hv_x86_vcpu_t *st, uint32_t field,
                                      uint64_t value)
{
    (void)st; (void)field; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vmcs_cap_write(hv_x86_vcpu_t *st, uint32_t field,
                                          uint64_t *allowed_0,
                                          uint64_t *allowed_1)
{
    (void)st; (void)field; (void)allowed_0; (void)allowed_1;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vmx_read_capability(hv_vmx_capability_t field,
                                               uint64_t *value)
{
    (void)field; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vmx_get_msr_info(hv_vmx_msr_info_t field,
                                            uint64_t *value)
{
    (void)field; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vmx_set_apic_address(hv_x86_vcpu_t *st,
                                                hv_gpaddr_t gpa)
{
    (void)st; (void)gpa;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_exit_info(hv_x86_vcpu_t *st,
                                          hv_vm_exitinfo_t *code)
{
    (void)st; (void)code;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_lapic_set_intr(hv_x86_vcpu_t *st, uint8_t vector,
                                          hv_apic_intr_trigger_t trigger)
{
    (void)st; (void)vector; (void)trigger;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_lapic_msi(uint64_t addr, uint64_t data)
{
    (void)addr; (void)data;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_ioapic_assert_irq(int intin, bool level)
{
    (void)intin; (void)level;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_send_ioapic_intr(uint64_t data)
{
    (void)data;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_ioapic_read(hv_gpaddr_t gpa, uint32_t *data)
{
    (void)gpa; (void)data;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_ioapic_write(hv_gpaddr_t gpa, uint32_t data)
{
    (void)gpa; (void)data;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_ioapic_get_state(hv_ioapic_state_ext_t *state)
{
    (void)state;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_ioapic_put_state(
    const hv_ioapic_state_ext_t *state)
{
    (void)state;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_atpic_assert_irq(int irq, bool level)
{
    (void)irq; (void)level;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_apic_read(hv_x86_vcpu_t *st, uint32_t offset,
                                          uint32_t *data)
{
    (void)st; (void)offset; (void)data;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_apic_write(hv_x86_vcpu_t *st, uint32_t offset,
                                           uint32_t data, bool *no_side_effect)
{
    (void)st; (void)offset; (void)data; (void)no_side_effect;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_apic_get_state(hv_x86_vcpu_t *st,
                                               hv_apic_state_ext_t *state)
{
    (void)st; (void)state;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_apic_put_state(
    hv_x86_vcpu_t *st, const hv_apic_state_ext_t *state)
{
    (void)st; (void)state;
    return HV_NO_DEVICE;
}

hv_return_t hv_x86_backend_vcpu_inject_extint(hv_x86_vcpu_t *st)
{
    (void)st;
    return HV_NO_DEVICE;
}

#else  /* arm64 no-device conformance harness */

/*
 * hv_backend_macos.c — no-device backend for Hypervisor.framework.
 *
 * NOTE ON SCOPE
 *   The production target of this framework is Darwin-on-Linux (Darling),
 *   where the backend is KVM (see linux/hv_backend_linux.c).
 *
 *   macOS itself has no /dev/kvm, and a process may not recurse into Apple's
 *   own hypervisor from inside this framework without nesting privileges.
 *   This backend therefore implements enough of the contract for the
 *   framework to build, link, load and be exercised on macOS: lifecycle
 *   state, memory-slot bookkeeping, register storage for the general purpose
 *   and SIMD/FP registers, and a deterministic run() transition.
 *
 *   It is a conformance harness, not a hypervisor. hv_backend_probe_vm()
 *   reports HV_NO_DEVICE so callers can detect that no real virtualization
 *   backend is present.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hv_internal.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/mman.h>

/* ------------------------------------------------------------------ */
/* error mapping                                                        */
/* ------------------------------------------------------------------ */

hv_return_t hv_errno_to_hv(int err)
{
    switch (err) {
    case 0:          return HV_SUCCESS;
    case EINVAL:     return HV_BAD_ARGUMENT;
    case ENOENT:     return HV_NO_DEVICE;
    case ENODEV:     return HV_NO_DEVICE;
    case EACCES:     return HV_BAD_ARGUMENT;
    case EPERM:      return HV_DENIED;
    case EBUSY:      return HV_BUSY;
    case ENOMEM:     return HV_NO_RESOURCES;
    case EFAULT:     return HV_FAULT;
    default:         return HV_ERROR;
    }
}

/* ------------------------------------------------------------------ */
/* capability probe                                                     */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_probe_vm(void)
{
    /* No userspace KVM on macOS. */
    return HV_NO_DEVICE;
}

/* ------------------------------------------------------------------ */
/* VM lifecycle                                                         */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_create_vm(hv_vm_state_t *vm)
{
    /*
     * macOS has no userspace KVM, and this framework must not recurse into
     * Apple's own hypervisor. Report honestly that no virtualization backend
     * is present so callers can fall back; see the file header.
     */
    vm->kvm_fd = -1;
    vm->vm_fd = -1;
    vm->max_vcpus = 8;
    if (vm->ipa_size == 0)
        vm->ipa_size = 36;
    return HV_NO_DEVICE;
}

void hv_backend_destroy_vm(hv_vm_state_t *vm)
{
    vm->kvm_fd = -1;
    vm->vm_fd = -1;
}

/* ------------------------------------------------------------------ */
/* guest memory                                                         */
/* ------------------------------------------------------------------ */

static int host_prot_for_flags(hv_memory_flags_t flags)
{
    int prot = 0;
    if (flags & HV_MEMORY_READ)
        prot |= PROT_READ;
    if (flags & HV_MEMORY_WRITE)
        prot |= PROT_WRITE;
    if (flags & HV_MEMORY_EXEC)
        prot |= PROT_EXEC;
    return prot;
}

hv_return_t hv_backend_mem_map(void *addr, hv_ipa_t ipa, size_t size,
                               hv_memory_flags_t flags)
{
    hv_vm_state_t *vm = hv_vm_state();
    int slot;

    if (mprotect(addr, size, host_prot_for_flags(flags)) < 0)
        return hv_errno_to_hv(errno);

    pthread_mutex_lock(&vm->lock);
    slot = vm->next_slot;
    if (slot >= (int)HV_MAX_MEM_SLOTS) {
        pthread_mutex_unlock(&vm->lock);
        return HV_NO_RESOURCES;
    }
    vm->slots[slot].ipa = ipa;
    vm->slots[slot].size = size;
    vm->slots[slot].slot = slot;
    vm->slots[slot].used = true;
    vm->next_slot = slot + 1;
    pthread_mutex_unlock(&vm->lock);
    return HV_SUCCESS;
}

hv_return_t hv_backend_mem_unmap(hv_ipa_t ipa, size_t size)
{
    hv_vm_state_t *vm = hv_vm_state();
    hv_return_t rc = HV_BAD_ARGUMENT;

    pthread_mutex_lock(&vm->lock);
    for (int i = 0; i < (int)HV_MAX_MEM_SLOTS; i++) {
        if (vm->slots[i].used && vm->slots[i].ipa == ipa &&
            vm->slots[i].size == size) {
            vm->slots[i].used = false;
            rc = HV_SUCCESS;
            break;
        }
    }
    pthread_mutex_unlock(&vm->lock);
    return rc;
}

hv_return_t hv_backend_mem_protect(hv_ipa_t ipa, size_t size,
                                   hv_memory_flags_t flags)
{
    hv_vm_state_t *vm = hv_vm_state();
    hv_return_t rc = HV_BAD_ARGUMENT;

    pthread_mutex_lock(&vm->lock);
    for (int i = 0; i < (int)HV_MAX_MEM_SLOTS; i++) {
        if (vm->slots[i].used && vm->slots[i].ipa <= ipa &&
            (vm->slots[i].ipa + vm->slots[i].size) >= (ipa + size)) {
            rc = HV_SUCCESS;
            break;
        }
    }
    pthread_mutex_unlock(&vm->lock);
    (void)flags;
    return rc;
}

hv_return_t hv_backend_invalidate_tlb(hv_ipa_t ipa, size_t size)
{
    (void)ipa;
    (void)size;
    return HV_UNSUPPORTED;
}

struct mac_vcpu_regs {
    uint64_t gpr[HV_REG_MAX];
    uint8_t  simd[32][16];
    uint64_t sys[HV_MAX_VCPUS + 1];   /* keyed sparsely by encoding */
    uint64_t sys_key[HV_MAX_VCPUS + 1];
};

static struct mac_vcpu_regs *mac_regs(hv_vcpu_state_t *st, bool create)
{
    if (st->run_mmap == NULL && create) {
        struct mac_vcpu_regs *r = calloc(1, sizeof(*r));
        if (r == NULL)
            return NULL;
        st->run_mmap = r;
    }
    return (struct mac_vcpu_regs *)st->run_mmap;
}

/* ------------------------------------------------------------------ */
/* vCPU lifecycle                                                       */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_vcpu_create(hv_vcpu_state_t *st, uint32_t id)
{
    (void)id;
    st->run_fd = -1;
    st->run_mmap = NULL;
    if (mac_regs(st, true) == NULL)
        return HV_NO_RESOURCES;
    st->created = true;
    return HV_SUCCESS;
}

hv_return_t hv_backend_vcpu_destroy(hv_vcpu_state_t *st)
{
    free(st->run_mmap);
    st->run_mmap = NULL;
    st->created = false;
    return HV_SUCCESS;
}

/*
 * Deterministic exit transition: the simulated guest "executes" one step,
 * advancing PC, then reports an exception exit. This gives the test suite a
 * stable, observable exit path without a hypervisor.
 */
hv_return_t hv_backend_vcpu_run(hv_vcpu_state_t *st)
{
    uint64_t pc = 0;

    if (!st->created)
        return HV_BAD_ARGUMENT;
    if (!pthread_equal(st->owner, pthread_self()))
        return HV_BAD_ARGUMENT;

    (void)hv_backend_get_reg(st, HV_REG_PC, &pc);
    pc += 4;
    (void)hv_backend_set_reg(st, HV_REG_PC, pc);

    memset(&st->exit_info, 0, sizeof(st->exit_info));
    st->exit_info.reason = HV_EXIT_REASON_EXCEPTION;
    st->exit_info.exception.syndrome = 0x96000004ull; /* data abort, DFSC=4 */
    st->exit_info.exception.virtual_address = pc;
    st->exit_info.exception.physical_address = pc;
    return HV_SUCCESS;
}

hv_return_t hv_backend_vcpu_kick(hv_vcpu_state_t *st)
{
    (void)st;
    return HV_UNSUPPORTED;
}

hv_return_t hv_backend_vcpu_set_pending_interrupt(hv_vcpu_state_t *st,
                                                  hv_interrupt_type_t type,
                                                  bool pending)
{
    (void)st;
    (void)type;
    (void)pending;
    return HV_UNSUPPORTED;
}

/* ------------------------------------------------------------------ */
/* register storage                                                     */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_get_reg(hv_vcpu_state_t *st, hv_reg_t reg,
                               uint64_t *value)
{
    struct mac_vcpu_regs *r = mac_regs(st, true);

    if (r == NULL)
        return HV_NO_RESOURCES;
    if (reg >= HV_REG_MAX)
        return HV_BAD_ARGUMENT;

    *value = r->gpr[reg];
    return HV_SUCCESS;
}

hv_return_t hv_backend_set_reg(hv_vcpu_state_t *st, hv_reg_t reg,
                               uint64_t value)
{
    struct mac_vcpu_regs *r = mac_regs(st, true);

    if (r == NULL)
        return HV_NO_RESOURCES;
    if (reg >= HV_REG_MAX)
        return HV_BAD_ARGUMENT;

    r->gpr[reg] = value;
    return HV_SUCCESS;
}

hv_return_t hv_backend_get_simd_fp(hv_vcpu_state_t *st, hv_simd_fp_reg_t reg,
                                   hv_simd_fp_uchar16_t *value)
{
    struct mac_vcpu_regs *r = mac_regs(st, true);

    if (r == NULL)
        return HV_NO_RESOURCES;
    if (reg >= 32)
        return HV_BAD_ARGUMENT;

    memcpy(value, r->simd[reg], 16);
    return HV_SUCCESS;
}

hv_return_t hv_backend_set_simd_fp(hv_vcpu_state_t *st, hv_simd_fp_reg_t reg,
                                   hv_simd_fp_uchar16_t value)
{
    struct mac_vcpu_regs *r = mac_regs(st, true);

    if (r == NULL)
        return HV_NO_RESOURCES;
    if (reg >= 32)
        return HV_BAD_ARGUMENT;

    memcpy(r->simd[reg], &value, 16);
    return HV_SUCCESS;
}

hv_return_t hv_backend_get_sys_reg(hv_vcpu_state_t *st, hv_sys_reg_t reg,
                                   uint64_t *value)
{
    struct mac_vcpu_regs *r = mac_regs(st, true);

    if (r == NULL)
        return HV_NO_RESOURCES;

    for (int i = 0; i < (int)HV_MAX_VCPUS + 1; i++) {
        if (r->sys_key[i] == reg && reg != 0) {
            *value = r->sys[i];
            return HV_SUCCESS;
        }
    }
    *value = 0;
    return HV_SUCCESS;
}

hv_return_t hv_backend_set_sys_reg(hv_vcpu_state_t *st, hv_sys_reg_t reg,
                                   uint64_t value)
{
    struct mac_vcpu_regs *r = mac_regs(st, true);

    if (r == NULL)
        return HV_NO_RESOURCES;

    for (int i = 0; i < (int)HV_MAX_VCPUS + 1; i++) {
        if (r->sys_key[i] == reg && reg != 0) {
            r->sys[i] = value;
            return HV_SUCCESS;
        }
    }
    for (int i = 0; i < (int)HV_MAX_VCPUS + 1; i++) {
        if (r->sys_key[i] == 0 && reg != 0) {
            r->sys_key[i] = reg;
            r->sys[i] = value;
            return HV_SUCCESS;
        }
    }
    return HV_NO_RESOURCES;
}

/* ------------------------------------------------------------------ */
/* GIC (not provided by this backend)                                   */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_gic_create(const hv_ipa_t *dist_base,
                                  const hv_ipa_t *redist_base,
                                  const hv_ipa_t *msi_base,
                                  uint32_t msi_base_intid,
                                  uint32_t msi_count)
{
    (void)dist_base;
    (void)redist_base;
    (void)msi_base;
    (void)msi_base_intid;
    (void)msi_count;
    return HV_UNSUPPORTED;
}

hv_return_t hv_backend_gic_set_spi(uint32_t intid, bool level)
{
    (void)intid;
    (void)level;
    return HV_UNSUPPORTED;
}

hv_return_t hv_backend_gic_send_msi(hv_ipa_t address, uint32_t intid)
{
    (void)address;
    (void)intid;
    return HV_UNSUPPORTED;
}


hv_return_t hv_backend_gic_reset(void)
{
    return HV_UNSUPPORTED;
}

hv_return_t hv_backend_gic_get_distributor_reg(hv_gic_distributor_reg_t reg,
                                               uint64_t *value)
{
    (void)reg;
    (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_set_distributor_reg(hv_gic_distributor_reg_t reg,
                                               uint64_t value)
{
    (void)reg;
    (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_get_redistributor_base(hv_vcpu_state_t *st,
                                                  hv_ipa_t *base)
{
    (void)st;
    (void)base;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_get_redistributor_reg(hv_vcpu_state_t *st,
                                                 hv_gic_redistributor_reg_t reg,
                                                 uint64_t *value)
{
    (void)st; (void)reg; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_set_redistributor_reg(hv_vcpu_state_t *st,
                                                 hv_gic_redistributor_reg_t reg,
                                                 uint64_t value)
{
    (void)st; (void)reg; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_get_icc_reg(hv_vcpu_state_t *st, hv_gic_icc_reg_t reg,
                                       uint64_t *value)
{
    (void)st; (void)reg; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_set_icc_reg(hv_vcpu_state_t *st, hv_gic_icc_reg_t reg,
                                       uint64_t value)
{
    (void)st; (void)reg; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_get_ich_reg(hv_vcpu_state_t *st, hv_gic_ich_reg_t reg,
                                       uint64_t *value)
{
    (void)st; (void)reg; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_set_ich_reg(hv_vcpu_state_t *st, hv_gic_ich_reg_t reg,
                                       uint64_t value)
{
    (void)st; (void)reg; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_get_icv_reg(hv_vcpu_state_t *st, hv_gic_icv_reg_t reg,
                                       uint64_t *value)
{
    (void)st; (void)reg; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_set_icv_reg(hv_vcpu_state_t *st, hv_gic_icv_reg_t reg,
                                       uint64_t value)
{
    (void)st; (void)reg; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_get_msi_reg(hv_gic_msi_reg_t reg, uint64_t *value)
{
    (void)reg; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_set_msi_reg(hv_gic_msi_reg_t reg, uint64_t value)
{
    (void)reg; (void)value;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_state_size(size_t *size)
{
    (void)size;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_state_get_data(void *buf, size_t size)
{
    (void)buf; (void)size;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_gic_set_state(const void *buf, size_t size)
{
    (void)buf; (void)size;
    return HV_NO_DEVICE;
}

hv_return_t hv_backend_get_feature_reg(hv_sys_reg_t reg, uint64_t *value)
{
    (void)reg;
    (void)value;
    return HV_UNSUPPORTED;
}


#endif /* x86_64 vs arm64 no-device backend */

#else  /* Linux arm64/x86_64: the KVM backends provide the backend instead */

typedef int hv_backend_macos_unused_t;

#endif
