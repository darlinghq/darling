/*
 * hv_x86_internal.h — internal interfaces of the x86_64 slice.
 *
 * Private to the framework: the public x86_64 API lives in hv.h / hv_vmx.h,
 * and everything here is shared between hv_x86_core.c and the platform
 * backends (KVM on Linux, the no-device contract harness elsewhere).
 *
 * The guest architectural state is cached here so that clients can write VMCS
 * guest-state fields and MSRs in any order, exactly as the VMX contract allows,
 * and have the complete, coherent state applied to the backend immediately
 * before the vCPU is run.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_X86_INTERNAL_H
#define HVF_HV_X86_INTERNAL_H

#if defined(__x86_64__)

#include <Hypervisor/Hypervisor.h>

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HV_X86_PAGE_SIZE      4096u
#define HV_X86_MAX_VCPUS      512u
#define HV_X86_MAX_MEM_SLOTS  512u
#define HV_X86_MAX_MSR_CACHE  48u

/* Indices into hv_x86_vcpu_t.seg[]. */
enum {
    HV_X86_SEG_CS = 0,
    HV_X86_SEG_DS,
    HV_X86_SEG_ES,
    HV_X86_SEG_FS,
    HV_X86_SEG_GS,
    HV_X86_SEG_SS,
    HV_X86_SEG_TR,
    HV_X86_SEG_LDTR,
    HV_X86_SEG_COUNT
};

typedef struct hv_x86_segment {
    uint64_t base;
    uint32_t limit;
    uint16_t selector;
    uint8_t  type;      /* descriptor type nibble */
    uint8_t  s;         /* system/segment descriptor */
    uint8_t  dpl;
    uint8_t  present;
    uint8_t  avl;
    uint8_t  l;         /* long mode (code segments) */
    uint8_t  db;        /* default operand size / 32-bit segment */
    uint8_t  g;         /* limit is in 4 KiB units */
    uint8_t  unusable;
} hv_x86_segment_t;

typedef struct hv_x86_msr_entry {
    uint32_t index;
    uint64_t value;
    bool     valid;
} hv_x86_msr_entry_t;

typedef struct hv_x86_mem_slot {
    hv_gpaddr_t       gpa;
    size_t            size;
    void             *addr;
    hv_memory_flags_t flags;
    int               slot;
    bool              used;
} hv_x86_mem_slot_t;

typedef struct hv_x86_vm {
    pthread_mutex_t lock;

    int      kvm_fd;
    int      vm_fd;
    bool     created;
    bool     irqchip;
    bool     tss_configured;
    uint32_t max_vcpus;
    uint32_t next_kvm_vcpu_id;

    hv_x86_mem_slot_t slots[HV_X86_MAX_MEM_SLOTS];
    int               next_slot;

    /* hv_vm_sync_tsc() state, used to seed vCPUs created afterwards. */
    uint64_t tsc_sync_target;
    uint64_t tsc_sync_host;
    bool     tsc_sync_valid;

    uint64_t apic_bus_freq;

    void *backend_priv;
} hv_x86_vm_t;

typedef struct hv_x86_vcpu {
    uint32_t id;        /* dense public handle (hv_vcpuid_t) */
    uint32_t kvm_id;    /* KVM vCPU id; never reused within a VM */
    int      run_fd;
    void    *run_mmap;
    size_t   run_mmap_sz;
    bool     created;
    pthread_t owner;

    /* ---- guest architectural state (applied before run) ---- */
    uint64_t gpr[HV_X86_R15 + 1];       /* indexed by hv_x86_reg_t, RIP..R15 */
    hv_x86_segment_t seg[HV_X86_SEG_COUNT];
    uint64_t gdt_base;
    uint64_t idt_base;
    uint32_t gdt_limit;
    uint32_t idt_limit;
    uint64_t cr[5];                     /* CR0..CR4; CR1 is software-only */
    uint64_t cr8_tpr;
    uint64_t efer;
    uint64_t apic_base;
    uint64_t dr[4];
    uint64_t dr6;
    uint64_t dr7;
    uint64_t xcr0;
    hv_x86_msr_entry_t msr_cache[HV_X86_MAX_MSR_CACHE];
    bool state_dirty;

    /* ---- accounting ---- */
    uint64_t exec_time_ns;
    uint64_t idle_time_ns;
    uint64_t hlt_since_ns;
    bool     hlt_tracking;

    /* ---- last VM exit ---- */
    uint64_t exit_reason;
    uint64_t exit_qualification;
    uint64_t exit_instr_len;
    uint64_t exit_guest_phys;
    uint64_t exit_guest_linear;
    uint64_t exit_irq_info;
    uint64_t exit_irq_error;
    uint64_t exit_idt_vec_info;
    uint64_t exit_idt_vec_error;
    uint64_t exit_instr_error;
    uint64_t exit_vmx_instr_info;
    bool     exit_guest_phys_valid;
    bool     exit_guest_linear_valid;
    bool     last_run_failed;
    uint32_t vmx_status;

    /* ---- cross-thread run control ---- */
    _Atomic bool in_run;
    _Atomic bool kick_pending;

    /* ---- TSC bookkeeping ---- */
    uint64_t tsc_shadow_offset;
    bool     tsc_shadow_offset_valid;

    void *backend_priv;
} hv_x86_vcpu_t;

/* Process-wide VM state and the vCPU registry (hv_x86_core.c). */
hv_x86_vm_t   *hv_x86_vm_state(void);
hv_return_t    hv_x86_vcpu_register(hv_x86_vcpu_t *st);
hv_return_t    hv_x86_vcpu_unregister(hv_x86_vcpu_t *st);
hv_x86_vcpu_t *hv_x86_vcpu_lookup(hv_vcpuid_t vcpu);
hv_x86_vcpu_t *hv_x86_vcpu_first_live(void);
void           hv_x86_vcpu_for_each(void (*fn)(hv_x86_vcpu_t *, void *), void *arg);
uint32_t       hv_x86_vcpu_live_count(void);

/* VMCS access-permission masks returned by hv_vmx_vcpu_get_cap_write_vmcs(). */
#define HV_X86_VMCS_ANY   (~0ull)

/* Access-rights packing shared by the register and VMCS interfaces. */
uint32_t hv_x86_ar_pack(const hv_x86_segment_t *seg);
void     hv_x86_ar_unpack(uint32_t ar, hv_x86_segment_t *seg);

hv_return_t hv_x86_errno_to_hv(int err);

static inline bool hv_x86_is_page_aligned(uint64_t v)
{
    return (v & (HV_X86_PAGE_SIZE - 1)) == 0;
}

/* ------------------------------------------------------------------ */
/* Backend interface                                                    */
/* ------------------------------------------------------------------ */

hv_return_t hv_x86_backend_probe_vm(void);
hv_return_t hv_x86_backend_capability(uint32_t capability, uint64_t *value);

hv_return_t hv_x86_backend_create_vm(hv_x86_vm_t *vm, hv_vm_options_t flags);
void        hv_x86_backend_destroy_vm(hv_x86_vm_t *vm);

hv_return_t hv_x86_backend_mem_map(void *addr, hv_gpaddr_t gpa, size_t size,
                                   hv_memory_flags_t flags);
hv_return_t hv_x86_backend_mem_unmap(hv_gpaddr_t gpa, size_t size);
hv_return_t hv_x86_backend_mem_protect(hv_gpaddr_t gpa, size_t size,
                                       hv_memory_flags_t flags);

hv_return_t hv_x86_backend_vcpu_create(hv_x86_vcpu_t *st, uint32_t kvm_id);
hv_return_t hv_x86_backend_vcpu_destroy(hv_x86_vcpu_t *st);
hv_return_t hv_x86_backend_vcpu_run(hv_x86_vcpu_t *st);
hv_return_t hv_x86_backend_vcpu_kick(hv_x86_vcpu_t *st);
hv_return_t hv_x86_backend_vcpu_invalidate_tlb(hv_x86_vcpu_t *st);
hv_return_t hv_x86_backend_vcpu_set_tsc(hv_x86_vcpu_t *st, uint64_t tsc);
hv_return_t hv_x86_backend_vcpu_set_tsc_relative(hv_x86_vcpu_t *st,
                                                 int64_t offset);
hv_return_t hv_x86_backend_vcpu_vmx_status(hv_x86_vcpu_t *st,
                                           uint32_t *status);

hv_return_t hv_x86_backend_vcpu_read_fpstate(hv_x86_vcpu_t *st, void *buffer,
                                             size_t size);
hv_return_t hv_x86_backend_vcpu_write_fpstate(hv_x86_vcpu_t *st,
                                              const void *buffer, size_t size);
hv_return_t hv_x86_backend_vcpu_read_msr(hv_x86_vcpu_t *st, uint32_t msr,
                                         uint64_t *value);
hv_return_t hv_x86_backend_vcpu_write_msr(hv_x86_vcpu_t *st, uint32_t msr,
                                          uint64_t value);
hv_return_t hv_x86_backend_vcpu_msr_supported(hv_x86_vcpu_t *st, uint32_t msr,
                                              bool *readable, bool *writable);

hv_return_t hv_x86_backend_vmcs_read(hv_x86_vcpu_t *st, uint32_t field,
                                     uint64_t *value);
hv_return_t hv_x86_backend_vmcs_write(hv_x86_vcpu_t *st, uint32_t field,
                                      uint64_t value);
hv_return_t hv_x86_backend_vmcs_cap_write(hv_x86_vcpu_t *st, uint32_t field,
                                          uint64_t *allowed_0,
                                          uint64_t *allowed_1);
hv_return_t hv_x86_backend_vmx_read_capability(hv_vmx_capability_t field,
                                               uint64_t *value);
hv_return_t hv_x86_backend_vmx_get_msr_info(hv_vmx_msr_info_t field,
                                            uint64_t *value);
hv_return_t hv_x86_backend_vmx_set_apic_address(hv_x86_vcpu_t *st,
                                                hv_gpaddr_t gpa);

hv_return_t hv_x86_backend_vcpu_exit_info(hv_x86_vcpu_t *st,
                                          hv_vm_exitinfo_t *code);

hv_return_t hv_x86_backend_lapic_set_intr(hv_x86_vcpu_t *st, uint8_t vector,
                                          hv_apic_intr_trigger_t trigger);
hv_return_t hv_x86_backend_lapic_msi(uint64_t addr, uint64_t data);
hv_return_t hv_x86_backend_ioapic_assert_irq(int intin, bool level);
hv_return_t hv_x86_backend_send_ioapic_intr(uint64_t data);
hv_return_t hv_x86_backend_ioapic_read(hv_gpaddr_t gpa, uint32_t *data);
hv_return_t hv_x86_backend_ioapic_write(hv_gpaddr_t gpa, uint32_t data);
hv_return_t hv_x86_backend_ioapic_get_state(hv_ioapic_state_ext_t *state);
hv_return_t hv_x86_backend_ioapic_put_state(
    const hv_ioapic_state_ext_t *state);
hv_return_t hv_x86_backend_atpic_assert_irq(int irq, bool level);
hv_return_t hv_x86_backend_vcpu_apic_read(hv_x86_vcpu_t *st, uint32_t offset,
                                          uint32_t *data);
hv_return_t hv_x86_backend_vcpu_apic_write(hv_x86_vcpu_t *st, uint32_t offset,
                                           uint32_t data, bool *no_side_effect);
hv_return_t hv_x86_backend_vcpu_apic_get_state(hv_x86_vcpu_t *st,
                                               hv_apic_state_ext_t *state);
hv_return_t hv_x86_backend_vcpu_apic_put_state(
    hv_x86_vcpu_t *st, const hv_apic_state_ext_t *state);
hv_return_t hv_x86_backend_vcpu_inject_extint(hv_x86_vcpu_t *st);

#endif /* __x86_64__ */

#endif /* HVF_HV_X86_INTERNAL_H */
