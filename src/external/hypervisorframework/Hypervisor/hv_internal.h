/*
 * hv_internal.h — internal interfaces shared by the framework and its backends.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HV_INTERNAL_H
#define HV_INTERNAL_H

#include <Hypervisor/Hypervisor.h>

#include <pthread.h>
#include <stdatomic.h>

#define HV_PAGE_SIZE      4096u
#define HV_MAX_VCPUS      512u
#define HV_MAX_MEM_SLOTS  512u

/* ------------------------------------------------------------------ */
/* Register encoding                                                    */
/* ------------------------------------------------------------------ */

/*
 * The arm64 system-register encoding is:
 *
 *     bits [15:14] op0   bits [13:11] op1   bits [10:7] CRn
 *     bits  [6:3]  CRm   bits  [2:0]  op2
 *
 * This is exactly the packing the Linux KVM ONE_REG ABI uses for
 * KVM_REG_ARM64_SYSREG, so an Apple hv_sys_reg_t value can be carried
 * across verbatim.
 */
#define HV_SYSREG_OP0(v) (((v) >> 14) & 0x3u)
#define HV_SYSREG_OP1(v) (((v) >> 11) & 0x7u)
#define HV_SYSREG_CRN(v) (((v) >> 7) & 0xfu)
#define HV_SYSREG_CRM(v) (((v) >> 3) & 0xfu)
#define HV_SYSREG_OP2(v) ((v) & 0x7u)

/* Does a value carry a well-formed system-register encoding? */
static inline bool hv_sysreg_is_valid(uint16_t v)
{
    /* op0 must be 2 (EL1) or 3 (EL2); CRn and CRm are 4-bit by construction. */
    return HV_SYSREG_OP0(v) == 2u || HV_SYSREG_OP0(v) == 3u;
}

/* ------------------------------------------------------------------ */
/* vCPU bookkeeping                                                     */
/* ------------------------------------------------------------------ */

typedef struct hv_vcpu_state {
    uint32_t          id;          /* dense public handle (hv_vcpu_t) */
    /*
     * KVM vCPU id. KVM keeps a destroyed vCPU in kvm->vcpu_array until the
     * whole VM is destroyed (kvm_vcpu_release only drops the kvm reference;
     * kvm_destroy_vcpus runs at VM teardown), so an id can never be reused
     * within one VM lifetime. A fresh id is therefore issued per create.
     */
    uint32_t          kvm_id;
    int               run_fd;      /* KVM vcpu fd, owned by the creating thread */
    void             *run_mmap;    /* kvm_run, shared with the kernel */
    size_t            run_mmap_sz;
    hv_vcpu_exit_t    exit_info;   /* handed to the caller by hv_vcpu_create */
    hv_vcpu_config_t  config;
    bool              created;
    bool              vtimer_masked;
    uint64_t          vtimer_offset;
    bool              trap_debug_exceptions;
    bool              trap_debug_reg_accesses;
    uint64_t          exec_time_ns;
    pthread_t         owner;
    uint64_t          mp_state_ready;
    /*
     * GIC redistributor affinity. KVM keys redistributor and CPU-interface
     * accesses by the vCPU's MPIDR (Aff3..Aff0), carried in the high word of
     * the device attribute.
     */
    uint32_t          affinity;
} hv_vcpu_state_t;

typedef struct hv_mem_slot {
    hv_ipa_t ipa;      /* guest physical base */
    size_t   size;
    int      slot;     /* KVM memory slot index */
    void    *addr;     /* host virtual base (needed to re-register) */
    bool     used;
} hv_mem_slot_t;

typedef struct hv_vm_state {
    pthread_mutex_t lock;
    int             kvm_fd;      /* /dev/kvm */
    int             vm_fd;       /* KVM_CREATE_VM */
    uint32_t        ipa_size;    /* bits */
    hv_ipa_granule_t granule;
    bool            el2_enabled;
    bool            created;
    uint32_t        max_vcpus;
    hv_mem_slot_t   slots[HV_MAX_MEM_SLOTS];
    int             next_slot;
    uint32_t        next_kvm_vcpu_id;
    bool            gic_present;
} hv_vm_state_t;

hv_vm_state_t *hv_vm_state(void);

/* vCPU registry (locked). */
hv_return_t hv_vcpu_register(hv_vcpu_state_t *st);
hv_return_t hv_vcpu_unregister(hv_vcpu_state_t *st);
hv_vcpu_state_t *hv_vcpu_lookup(hv_vcpu_t vcpu);
hv_vcpu_state_t *hv_vcpu_current(void);
void hv_vcpu_set_current(hv_vcpu_state_t *st);

/* ------------------------------------------------------------------ */
/* Backend: guest memory                                                */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_mem_map(void *addr, hv_ipa_t ipa, size_t size,
                               hv_memory_flags_t flags);
hv_return_t hv_backend_mem_unmap(hv_ipa_t ipa, size_t size);
hv_return_t hv_backend_mem_protect(hv_ipa_t ipa, size_t size,
                                   hv_memory_flags_t flags);
hv_return_t hv_backend_invalidate_tlb(hv_ipa_t ipa, size_t size);

/* ------------------------------------------------------------------ */
/* Backend: vCPU                                                        */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_vcpu_create(hv_vcpu_state_t *st, uint32_t id);
hv_return_t hv_backend_vcpu_destroy(hv_vcpu_state_t *st);
hv_return_t hv_backend_vcpu_run(hv_vcpu_state_t *st);
hv_return_t hv_backend_vcpu_kick(hv_vcpu_state_t *st);
hv_return_t hv_backend_vcpu_set_pending_interrupt(hv_vcpu_state_t *st,
                                                  hv_interrupt_type_t type,
                                                  bool pending);

hv_return_t hv_backend_get_reg(hv_vcpu_state_t *st, hv_reg_t reg,
                               uint64_t *value);
hv_return_t hv_backend_set_reg(hv_vcpu_state_t *st, hv_reg_t reg,
                               uint64_t value);
hv_return_t hv_backend_get_sys_reg(hv_vcpu_state_t *st, hv_sys_reg_t reg,
                                   uint64_t *value);
hv_return_t hv_backend_set_sys_reg(hv_vcpu_state_t *st, hv_sys_reg_t reg,
                                   uint64_t value);
hv_return_t hv_backend_get_simd_fp(hv_vcpu_state_t *st, hv_simd_fp_reg_t reg,
                                   hv_simd_fp_uchar16_t *value);
hv_return_t hv_backend_set_simd_fp(hv_vcpu_state_t *st, hv_simd_fp_reg_t reg,
                                   hv_simd_fp_uchar16_t value);

/* ------------------------------------------------------------------ */
/* Backend: VM capability queries                                       */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_probe_vm(void);
hv_return_t hv_backend_create_vm(hv_vm_state_t *vm);
void        hv_backend_destroy_vm(hv_vm_state_t *vm);

/* ------------------------------------------------------------------ */
/* Backend: GIC                                                         */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_gic_create(const hv_ipa_t *dist_base,
                                  const hv_ipa_t *redist_base,
                                  const hv_ipa_t *msi_base,
                                  uint32_t msi_base_intid,
                                  uint32_t msi_count);
hv_return_t hv_backend_gic_set_spi(uint32_t intid, bool level);
hv_return_t hv_backend_gic_send_msi(hv_ipa_t address, uint32_t intid);
hv_return_t hv_backend_gic_reset(void);
hv_return_t hv_backend_gic_get_distributor_reg(hv_gic_distributor_reg_t reg,
                                               uint64_t *value);
hv_return_t hv_backend_gic_set_distributor_reg(hv_gic_distributor_reg_t reg,
                                               uint64_t value);
hv_return_t hv_backend_gic_get_redistributor_base(hv_vcpu_state_t *st,
                                                  hv_ipa_t *base);
hv_return_t hv_backend_gic_get_redistributor_reg(hv_vcpu_state_t *st,
                                                 hv_gic_redistributor_reg_t reg,
                                                 uint64_t *value);
hv_return_t hv_backend_gic_set_redistributor_reg(hv_vcpu_state_t *st,
                                                 hv_gic_redistributor_reg_t reg,
                                                 uint64_t value);
hv_return_t hv_backend_gic_get_icc_reg(hv_vcpu_state_t *st, hv_gic_icc_reg_t reg,
                                       uint64_t *value);
hv_return_t hv_backend_gic_set_icc_reg(hv_vcpu_state_t *st, hv_gic_icc_reg_t reg,
                                       uint64_t value);
hv_return_t hv_backend_gic_get_ich_reg(hv_vcpu_state_t *st, hv_gic_ich_reg_t reg,
                                       uint64_t *value);
hv_return_t hv_backend_gic_set_ich_reg(hv_vcpu_state_t *st, hv_gic_ich_reg_t reg,
                                       uint64_t value);
hv_return_t hv_backend_gic_get_icv_reg(hv_vcpu_state_t *st, hv_gic_icv_reg_t reg,
                                       uint64_t *value);
hv_return_t hv_backend_gic_set_icv_reg(hv_vcpu_state_t *st, hv_gic_icv_reg_t reg,
                                       uint64_t value);
hv_return_t hv_backend_gic_get_msi_reg(hv_gic_msi_reg_t reg, uint64_t *value);
hv_return_t hv_backend_gic_set_msi_reg(hv_gic_msi_reg_t reg, uint64_t value);
hv_return_t hv_backend_gic_state_size(size_t *size);
hv_return_t hv_backend_gic_state_get_data(void *buf, size_t size);
hv_return_t hv_backend_gic_set_state(const void *buf, size_t size);

/* ------------------------------------------------------------------ */
/* Backend: CPU feature discovery                                       */
/* ------------------------------------------------------------------ */

/*
 * Read an ID/feature register from a scratch vCPU. Feature registers are
 * read-only and identical for every vCPU of a given host CPU model, so this
 * is answerable before any guest vCPU exists.
 */
hv_return_t hv_backend_get_feature_reg(hv_sys_reg_t reg, uint64_t *value);

/* ------------------------------------------------------------------ */
/* Utilities                                                            */
/* ------------------------------------------------------------------ */

static inline bool hv_is_page_aligned(uint64_t v)
{
    return (v & (HV_PAGE_SIZE - 1)) == 0;
}

hv_return_t hv_errno_to_hv(int err);

/* Print a diagnostic when HV_DEBUG is defined. */
#ifdef HV_DEBUG
#include <stdio.h>
#define hv_debug(...) fprintf(stderr, "[hv] " __VA_ARGS__)
#else
#define hv_debug(...) ((void)0)
#endif

#endif /* HV_INTERNAL_H */
