/*
 * hv_backend_linux_x86.c — Linux/KVM backend for Hypervisor.framework,
 * x86_64 slice.
 *
 * Implements the x86_64 hv_* API surface on top of the KVM userspace ABI
 * (/dev/kvm):
 *
 *   hv_vm_create/destroy        KVM_CREATE_VM (+ in-kernel irqchip)
 *   hv_vm_map/unmap/protect     KVM_SET_USER_MEMORY_REGION (+ mprotect)
 *   hv_vcpu_create/destroy      KVM_CREATE_VCPU + mmap(kvm_run) + CPUID
 *   hv_vcpu_run                 KVM_RUN; exits are translated into VMCS
 *                               exit information
 *   hv_vcpu_read/write_register KVM_GET/SET_REGS, SREGS, DEBUGREGS, XCRS
 *   hv_vcpu_read/write_fpstate  KVM_GET_XSAVE2 / KVM_SET_XSAVE
 *   hv_vcpu_read/write_msr      KVM_GET/SET_MSRS (structural MSRs live in
 *                               the cached guest state)
 *   hv_vmx_vcpu_*_vmcs          guest-state fields map to the cached
 *                               architectural state; control and host fields
 *                               are kept in a software shadow; read-only exit
 *                               fields are synthesised from the KVM exit
 *   hv_vmx_read_capability      host VMX capability MSRs via KVM_GET_MSRS
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#if defined(__linux__) && defined(__x86_64__)

#include "hv_x86_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <sys/ioctl.h>
#include <sys/mman.h>

#include <linux/kvm.h>
#include <asm/kvm.h>

/* ------------------------------------------------------------------ */
/* MSR and VMX field constants not provided by <linux/kvm.h>            */
/* ------------------------------------------------------------------ */

#define HV_MSR_IA32_TSC              0x00000010u
#define HV_MSR_IA32_TSC_ADJUST       0x0000003bu
#define HV_MSR_IA32_APICBASE         0x0000001bu
#define HV_MSR_IA32_DEBUGCTL         0x000001d9u
#define HV_MSR_IA32_PAT              0x00000277u
#define HV_MSR_IA32_SYSENTER_CS      0x00000174u
#define HV_MSR_IA32_SYSENTER_ESP     0x00000175u
#define HV_MSR_IA32_SYSENTER_EIP     0x00000176u
#define HV_MSR_IA32_EFER             0xc0000080u
#define HV_MSR_IA32_STAR             0xc0000081u
#define HV_MSR_IA32_LSTAR            0xc0000082u
#define HV_MSR_IA32_CSTAR            0xc0000083u
#define HV_MSR_IA32_FMASK            0xc0000084u
#define HV_MSR_IA32_FS_BASE          0xc0000100u
#define HV_MSR_IA32_GS_BASE          0xc0000101u
#define HV_MSR_IA32_KERNEL_GS_BASE   0xc0000102u
#define HV_MSR_IA32_TSC_AUX          0xc0000103u
#define HV_MSR_IA32_TSC_DEADLINE     0x000006e0u
#define HV_MSR_IA32_ARCH_CAPABILITIES 0x0000010au
#define HV_MSR_IA32_PERF_CAPABILITIES 0x00000345u
#define HV_MSR_IA32_PERF_GLOBAL_CTRL 0x0000038fu
#define HV_MSR_IA32_BNDCFGS          0x0000010du
#define HV_MSR_IA32_RTIT_CTL         0x00000570u
#define HV_MSR_IA32_PKRS             0x000006e1u

#define HV_CR4_PGE                   (1ull << 7)

/* VMX capability MSR indices. */
#define HV_MSR_VMX_BASIC             0x00000480u
#define HV_MSR_VMX_PINBASED_CTLS     0x00000481u
#define HV_MSR_VMX_PROCBASED_CTLS    0x00000482u
#define HV_MSR_VMX_EXIT_CTLS         0x00000483u
#define HV_MSR_VMX_ENTRY_CTLS        0x00000484u
#define HV_MSR_VMX_MISC              0x00000485u
#define HV_MSR_VMX_CR0_FIXED0        0x00000486u
#define HV_MSR_VMX_CR0_FIXED1        0x00000487u
#define HV_MSR_VMX_CR4_FIXED0        0x00000488u
#define HV_MSR_VMX_CR4_FIXED1        0x00000489u
#define HV_MSR_VMX_VMCS_ENUM         0x0000048au
#define HV_MSR_VMX_PROCBASED_CTLS2   0x0000048bu
#define HV_MSR_VMX_EPT_VPID_CAP      0x0000048cu
#define HV_MSR_VMX_TRUE_PINBASED     0x0000048du
#define HV_MSR_VMX_TRUE_PROCBASED    0x0000048eu
#define HV_MSR_VMX_TRUE_EXIT         0x0000048fu
#define HV_MSR_VMX_TRUE_ENTRY        0x00000490u

/* EPT violation exit-qualification bits (Intel SDM). */
#define HV_EPT_READ                  (1ull << 0)
#define HV_EPT_WRITE                 (1ull << 1)
#define HV_EPT_EXEC                  (1ull << 2)
#define HV_EPT_READABLE              (1ull << 3)
#define HV_EPT_WRITEABLE             (1ull << 4)
#define HV_EPT_EXECUTABLE            (1ull << 5)
#define HV_EPT_GLA_VALID             (1ull << 7)
#define HV_EPT_XLAT_VALID            (1ull << 8)

/* Interruptibility-state bits exposed through VMCS_GUEST_INTERRUPTIBILITY. */
#define HV_INTR_STI_BLOCKING         (1ull << 0)
#define HV_INTR_MOVSS_BLOCKING       (1ull << 1)
#define HV_INTR_NMI_BLOCKING         (1ull << 3)

/* ------------------------------------------------------------------ */
/* per-vCPU backend state                                               */
/* ------------------------------------------------------------------ */

#define HV_VMCS_SHADOW_MAX 160

typedef struct vmcs_shadow_entry {
    uint32_t field;
    uint64_t value;
    bool     valid;
} vmcs_shadow_entry_t;

typedef struct hv_x86_linux_vcpu_priv {
    struct kvm_vcpu_events events;
    bool     events_valid;

    void    *fpstate;
    size_t   fpstate_size;
    bool     fpstate_valid;
    bool     fpstate_dirty;

    vmcs_shadow_entry_t shadow[HV_VMCS_SHADOW_MAX];
    uint32_t shadow_count;

    /* Last task-priority value programmed into the in-kernel LAPIC. */
    uint32_t tpr_synced;
} hv_x86_linux_vcpu_priv_t;

/* ------------------------------------------------------------------ */
/* thin ioctl wrappers                                                  */
/* ------------------------------------------------------------------ */

static int x86_ioctl(int fd, unsigned long req, void *arg)
{
    int r;

    do {
        r = ioctl(fd, req, arg);
    } while (r < 0 && errno == EINTR && req != KVM_RUN);
    return r;
}

static int x86_vcpu_ioctl(int fd, unsigned long req, void *arg)
{
    int r;

    do {
        r = ioctl(fd, req, arg);
    } while (r < 0 && errno == EINTR && req != KVM_RUN);
    return r;
}

static uint64_t backend_monotonic_ns(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

/* ------------------------------------------------------------------ */
/* MSR helpers                                                          */
/* ------------------------------------------------------------------ */

/*
 * struct kvm_msrs ends in a flexible array member, so a fixed-size request
 * buffer is built by hand rather than nesting the struct in another struct
 * (which would be a non-standard extension).
 */
#define HV_KVM_MSRS_ONE_BYTES \
    (sizeof(struct kvm_msrs) + sizeof(struct kvm_msr_entry))

static struct kvm_msrs *msrs_one(void *buffer)
{
    memset(buffer, 0, HV_KVM_MSRS_ONE_BYTES);
    return (struct kvm_msrs *)buffer;
}

/* Returns 1 on success, 0 if KVM does not support the MSR, -1 on error. */
static int kvm_get_one_msr(int fd, uint32_t index, uint64_t *value)
{
    uint8_t buffer[HV_KVM_MSRS_ONE_BYTES] __attribute__((aligned(8)));
    struct kvm_msrs *msrs = msrs_one(buffer);
    int r;

    msrs->nmsrs = 1;
    msrs->entries[0].index = index;
    r = x86_vcpu_ioctl(fd, KVM_GET_MSRS, msrs);
    if (r < 0)
        return -1;
    if (r == 0)
        return 0;
    *value = msrs->entries[0].data;
    return 1;
}

/* Returns 1 on success, 0 if KVM does not support the MSR, -1 on error. */
static int kvm_set_one_msr(int fd, uint32_t index, uint64_t value)
{
    uint8_t buffer[HV_KVM_MSRS_ONE_BYTES] __attribute__((aligned(8)));
    struct kvm_msrs *msrs = msrs_one(buffer);
    int r;

    msrs->nmsrs = 1;
    msrs->entries[0].index = index;
    msrs->entries[0].data = value;
    r = x86_vcpu_ioctl(fd, KVM_SET_MSRS, msrs);
    if (r < 0)
        return -1;
    if (r == 0)
        return 0;
    return 1;
}

/* ------------------------------------------------------------------ */
/* guest state conversion                                               */
/* ------------------------------------------------------------------ */

static void seg_from_kvm(const struct kvm_segment *k, hv_x86_segment_t *s)
{
    s->base = k->base;
    s->limit = k->limit;
    s->selector = k->selector;
    s->type = k->type;
    s->s = k->s;
    s->dpl = k->dpl;
    s->present = k->present;
    s->avl = k->avl;
    s->l = k->l;
    s->db = k->db;
    s->g = k->g;
    s->unusable = k->unusable;
}

static void seg_to_kvm(const hv_x86_segment_t *s, struct kvm_segment *k)
{
    memset(k, 0, sizeof(*k));
    k->base = s->base;
    k->limit = s->limit;
    k->selector = s->selector;
    k->type = s->type;
    k->s = s->s;
    k->dpl = s->dpl;
    k->present = s->present;
    k->avl = s->avl;
    k->l = s->l;
    k->db = s->db;
    k->g = s->g;
    k->unusable = s->unusable;
}

static void gpr_to_kvm(const hv_x86_vcpu_t *st, struct kvm_regs *r)
{
    memset(r, 0, sizeof(*r));
    r->rax = st->gpr[HV_X86_RAX];
    r->rbx = st->gpr[HV_X86_RBX];
    r->rcx = st->gpr[HV_X86_RCX];
    r->rdx = st->gpr[HV_X86_RDX];
    r->rsi = st->gpr[HV_X86_RSI];
    r->rdi = st->gpr[HV_X86_RDI];
    r->rsp = st->gpr[HV_X86_RSP];
    r->rbp = st->gpr[HV_X86_RBP];
    r->r8 = st->gpr[HV_X86_R8];
    r->r9 = st->gpr[HV_X86_R9];
    r->r10 = st->gpr[HV_X86_R10];
    r->r11 = st->gpr[HV_X86_R11];
    r->r12 = st->gpr[HV_X86_R12];
    r->r13 = st->gpr[HV_X86_R13];
    r->r14 = st->gpr[HV_X86_R14];
    r->r15 = st->gpr[HV_X86_R15];
    r->rip = st->gpr[HV_X86_RIP];
    r->rflags = st->gpr[HV_X86_RFLAGS];
}

static void kvm_to_gpr(const struct kvm_regs *r, hv_x86_vcpu_t *st)
{
    st->gpr[HV_X86_RAX] = r->rax;
    st->gpr[HV_X86_RBX] = r->rbx;
    st->gpr[HV_X86_RCX] = r->rcx;
    st->gpr[HV_X86_RDX] = r->rdx;
    st->gpr[HV_X86_RSI] = r->rsi;
    st->gpr[HV_X86_RDI] = r->rdi;
    st->gpr[HV_X86_RSP] = r->rsp;
    st->gpr[HV_X86_RBP] = r->rbp;
    st->gpr[HV_X86_R8] = r->r8;
    st->gpr[HV_X86_R9] = r->r9;
    st->gpr[HV_X86_R10] = r->r10;
    st->gpr[HV_X86_R11] = r->r11;
    st->gpr[HV_X86_R12] = r->r12;
    st->gpr[HV_X86_R13] = r->r13;
    st->gpr[HV_X86_R14] = r->r14;
    st->gpr[HV_X86_R15] = r->r15;
    st->gpr[HV_X86_RIP] = r->rip;
    st->gpr[HV_X86_RFLAGS] = r->rflags;
}

/* ------------------------------------------------------------------ */
/* VMCS shadow storage                                                  */
/* ------------------------------------------------------------------ */

static bool shadow_get(const hv_x86_linux_vcpu_priv_t *priv, uint32_t field,
                       uint64_t *value)
{
    for (uint32_t i = 0; i < priv->shadow_count; i++) {
        if (priv->shadow[i].valid && priv->shadow[i].field == field) {
            *value = priv->shadow[i].value;
            return true;
        }
    }
    return false;
}

static bool shadow_put(hv_x86_linux_vcpu_priv_t *priv, uint32_t field,
                       uint64_t value)
{
    for (uint32_t i = 0; i < priv->shadow_count; i++) {
        if (priv->shadow[i].valid && priv->shadow[i].field == field) {
            priv->shadow[i].value = value;
            return true;
        }
    }
    if (priv->shadow_count >= HV_VMCS_SHADOW_MAX)
        return false;
    priv->shadow[priv->shadow_count].field = field;
    priv->shadow[priv->shadow_count].value = value;
    priv->shadow[priv->shadow_count].valid = true;
    priv->shadow_count++;
    return true;
}

static uint64_t shadow_get_or_zero(const hv_x86_linux_vcpu_priv_t *priv,
                                   uint32_t field)
{
    uint64_t v = 0;

    (void)shadow_get(priv, field, &v);
    return v;
}

/* ------------------------------------------------------------------ */
/* vCPU state synchronisation                                           */
/* ------------------------------------------------------------------ */

/*
 * The task-priority register is eight bits in the local APIC page, while
 * KVM's CR8 view of it is only the top nibble.  With an in-kernel LAPIC the
 * full value is therefore exchanged through the LAPIC page (offset 0x80) when
 * it changes; without one, CR8 is all KVM has.
 */
static int lapic_tpr_get(hv_x86_vcpu_t *st, uint8_t *tpr)
{
    struct kvm_lapic_state lapic;

    if (x86_vcpu_ioctl(st->run_fd, KVM_GET_LAPIC, &lapic) < 0)
        return -1;
    memcpy(tpr, lapic.regs + 0x80, 1);
    return 0;
}

static int lapic_tpr_set(hv_x86_vcpu_t *st, uint8_t tpr)
{
    struct kvm_lapic_state lapic;

    if (x86_vcpu_ioctl(st->run_fd, KVM_GET_LAPIC, &lapic) < 0)
        return -1;
    memcpy(lapic.regs + 0x80, &tpr, 1);
    if (x86_vcpu_ioctl(st->run_fd, KVM_SET_LAPIC, &lapic) < 0)
        return -1;
    return 0;
}

static int fetch_fpstate(hv_x86_vcpu_t *st, hv_x86_linux_vcpu_priv_t *priv)
{
    int r;

    if (priv->fpstate_size > 4096) {
        r = x86_vcpu_ioctl(st->run_fd, KVM_GET_XSAVE2, priv->fpstate);
        if (r == 0) {
            priv->fpstate_valid = true;
            return 0;
        }
    }
    r = x86_vcpu_ioctl(st->run_fd, KVM_GET_XSAVE, priv->fpstate);
    if (r == 0)
        priv->fpstate_valid = true;
    return r;
}

static hv_return_t sync_in(hv_x86_vcpu_t *st)
{
    hv_x86_linux_vcpu_priv_t *priv = st->backend_priv;
    struct kvm_regs regs;
    struct kvm_sregs sregs;
    struct kvm_debugregs dbg;
    struct kvm_xcrs xcrs;
    struct kvm_vcpu_events ev;
    uint64_t efer;
    int r;

    gpr_to_kvm(st, &regs);
    if (x86_vcpu_ioctl(st->run_fd, KVM_SET_REGS, &regs) < 0)
        return hv_x86_errno_to_hv(errno);

    memset(&sregs, 0, sizeof(sregs));
    seg_to_kvm(&st->seg[HV_X86_SEG_CS], &sregs.cs);
    seg_to_kvm(&st->seg[HV_X86_SEG_DS], &sregs.ds);
    seg_to_kvm(&st->seg[HV_X86_SEG_ES], &sregs.es);
    seg_to_kvm(&st->seg[HV_X86_SEG_FS], &sregs.fs);
    seg_to_kvm(&st->seg[HV_X86_SEG_GS], &sregs.gs);
    seg_to_kvm(&st->seg[HV_X86_SEG_SS], &sregs.ss);
    seg_to_kvm(&st->seg[HV_X86_SEG_TR], &sregs.tr);
    seg_to_kvm(&st->seg[HV_X86_SEG_LDTR], &sregs.ldt);
    sregs.gdt.base = st->gdt_base;
    sregs.gdt.limit = (uint16_t)st->gdt_limit;
    sregs.idt.base = st->idt_base;
    sregs.idt.limit = (uint16_t)st->idt_limit;
    sregs.cr0 = st->cr[0];
    sregs.cr2 = st->cr[2];
    sregs.cr3 = st->cr[3];
    sregs.cr4 = st->cr[4];
    sregs.cr8 = (st->cr8_tpr >> 4) & 0xfu;
    sregs.apic_base = st->apic_base;

    /*
     * EFER.LMA is derived from LME and CR0.PG; KVM requires the two to agree
     * at the moment the state is installed.  Normalise it so that a client
     * writing EFER.LME and CR0.PG in either order reaches a valid long-mode
     * state.
     */
    efer = st->efer;
    if ((efer & 0x100ull) && (st->cr[0] & 1ull))
        efer |= 0x400ull;
    else
        efer &= ~0x400ull;
    sregs.efer = efer;

    if (x86_vcpu_ioctl(st->run_fd, KVM_SET_SREGS, &sregs) < 0)
        return hv_x86_errno_to_hv(errno);

    if (hv_x86_vm_state()->irqchip &&
        (((uint32_t)st->cr8_tpr & 0xffu) != priv->tpr_synced)) {
        uint8_t tpr = (uint8_t)st->cr8_tpr;

        if (lapic_tpr_set(st, tpr) == 0)
            priv->tpr_synced = tpr;
    }

    memset(&dbg, 0, sizeof(dbg));
    dbg.db[0] = st->dr[0];
    dbg.db[1] = st->dr[1];
    dbg.db[2] = st->dr[2];
    dbg.db[3] = st->dr[3];
    dbg.dr6 = st->dr6;
    dbg.dr7 = st->dr7;
    if (x86_vcpu_ioctl(st->run_fd, KVM_SET_DEBUGREGS, &dbg) < 0)
        return hv_x86_errno_to_hv(errno);

    if (st->xcr0 != 0) {
        memset(&xcrs, 0, sizeof(xcrs));
        xcrs.nr_xcrs = 1;
        xcrs.xcrs[0].xcr = 0;
        xcrs.xcrs[0].value = st->xcr0;
        if (x86_vcpu_ioctl(st->run_fd, KVM_SET_XCRS, &xcrs) < 0)
            return hv_x86_errno_to_hv(errno);
    }

    if (priv->fpstate_dirty && priv->fpstate_valid) {
        if (x86_vcpu_ioctl(st->run_fd, KVM_SET_XSAVE, priv->fpstate) < 0)
            return hv_x86_errno_to_hv(errno);
        priv->fpstate_dirty = false;
    }

    /* Build the vCPU-events state, including pending event injection. */
    ev = priv->events;
    ev.flags = 0;
    {
        uint64_t info = shadow_get_or_zero(priv,
                                           VMCS_CTRL_VMENTRY_IRQ_INFO);
        uint64_t intrb = shadow_get_or_zero(priv,
                                            VMCS_GUEST_INTERRUPTIBILITY);

        if (info & IRQ_INFO_VALID) {
            uint8_t vec = (uint8_t)(info & 0xffu);
            uint32_t type = (uint32_t)((info >> 8) & 7u);
            bool err_valid = (info & IRQ_INFO_ERROR_VALID) != 0;
            uint32_t err_code = (uint32_t)shadow_get_or_zero(
                priv, VMCS_CTRL_VMENTRY_EXC_ERROR);

            switch (type) {
            case 0:     /* external interrupt */
                ev.interrupt.injected = 1;
                ev.interrupt.nr = vec;
                ev.interrupt.soft = 0;
                break;
            case 2:     /* NMI */
                ev.nmi.injected = 1;
                break;
            case 3:     /* hardware exception */
            case 5:     /* privileged software exception */
            case 6:     /* software exception */
                ev.exception.injected = 1;
                ev.exception.nr = vec;
                ev.exception.has_error_code = err_valid ? 1 : 0;
                ev.exception.error_code = err_valid ? err_code : 0;
                break;
            case 4:     /* software interrupt */
                ev.interrupt.injected = 1;
                ev.interrupt.nr = vec;
                ev.interrupt.soft = 1;
                break;
            default:
                break;
            }
            /* Consume the VM-entry event information, as VMX does. */
            (void)shadow_put(priv, VMCS_CTRL_VMENTRY_IRQ_INFO, 0);
        }

        ev.interrupt.shadow = 0;
        if (intrb & HV_INTR_STI_BLOCKING)
            ev.interrupt.shadow |= KVM_X86_SHADOW_INT_STI;
        if (intrb & HV_INTR_MOVSS_BLOCKING)
            ev.interrupt.shadow |= KVM_X86_SHADOW_INT_MOV_SS;
        ev.flags = KVM_VCPUEVENT_VALID_SHADOW;
    }

    r = x86_vcpu_ioctl(st->run_fd, KVM_SET_VCPU_EVENTS, &ev);
    if (r < 0)
        return hv_x86_errno_to_hv(errno);
    priv->events = ev;

    st->state_dirty = false;
    return HV_SUCCESS;
}

static void sync_out(hv_x86_vcpu_t *st)
{
    hv_x86_linux_vcpu_priv_t *priv = st->backend_priv;
    struct kvm_regs regs;
    struct kvm_sregs sregs;
    struct kvm_debugregs dbg;
    struct kvm_xcrs xcrs;
    struct kvm_vcpu_events ev;

    if (x86_vcpu_ioctl(st->run_fd, KVM_GET_REGS, &regs) == 0)
        kvm_to_gpr(&regs, st);

    if (x86_vcpu_ioctl(st->run_fd, KVM_GET_SREGS, &sregs) == 0) {
        seg_from_kvm(&sregs.cs, &st->seg[HV_X86_SEG_CS]);
        seg_from_kvm(&sregs.ds, &st->seg[HV_X86_SEG_DS]);
        seg_from_kvm(&sregs.es, &st->seg[HV_X86_SEG_ES]);
        seg_from_kvm(&sregs.fs, &st->seg[HV_X86_SEG_FS]);
        seg_from_kvm(&sregs.gs, &st->seg[HV_X86_SEG_GS]);
        seg_from_kvm(&sregs.ss, &st->seg[HV_X86_SEG_SS]);
        seg_from_kvm(&sregs.tr, &st->seg[HV_X86_SEG_TR]);
        seg_from_kvm(&sregs.ldt, &st->seg[HV_X86_SEG_LDTR]);
        st->gdt_base = sregs.gdt.base;
        st->gdt_limit = sregs.gdt.limit;
        st->idt_base = sregs.idt.base;
        st->idt_limit = sregs.idt.limit;
        st->cr[0] = sregs.cr0;
        st->cr[2] = sregs.cr2;
        st->cr[3] = sregs.cr3;
        st->cr[4] = sregs.cr4;
        st->cr8_tpr = sregs.cr8;
        st->efer = sregs.efer;
        st->apic_base = sregs.apic_base;
    }

    if (hv_x86_vm_state()->irqchip) {
        uint8_t tpr = 0;

        if (lapic_tpr_get(st, &tpr) == 0) {
            st->cr8_tpr = tpr;
            priv->tpr_synced = tpr;
        }
    }

    if (x86_vcpu_ioctl(st->run_fd, KVM_GET_DEBUGREGS, &dbg) == 0) {
        st->dr[0] = dbg.db[0];
        st->dr[1] = dbg.db[1];
        st->dr[2] = dbg.db[2];
        st->dr[3] = dbg.db[3];
        st->dr6 = dbg.dr6;
        st->dr7 = dbg.dr7;
    }

    if (x86_vcpu_ioctl(st->run_fd, KVM_GET_XCRS, &xcrs) == 0) {
        for (uint32_t i = 0; i < xcrs.nr_xcrs && i < KVM_MAX_XCRS; i++) {
            if (xcrs.xcrs[i].xcr == 0) {
                st->xcr0 = xcrs.xcrs[i].value;
                break;
            }
        }
    }

    if (x86_vcpu_ioctl(st->run_fd, KVM_GET_VCPU_EVENTS, &ev) == 0) {
        uint64_t intrb;

        priv->events = ev;
        priv->events_valid = true;
        intrb = shadow_get_or_zero(priv, VMCS_GUEST_INTERRUPTIBILITY);
        intrb &= ~(HV_INTR_STI_BLOCKING | HV_INTR_MOVSS_BLOCKING);
        if (ev.interrupt.shadow & KVM_X86_SHADOW_INT_STI)
            intrb |= HV_INTR_STI_BLOCKING;
        if (ev.interrupt.shadow & KVM_X86_SHADOW_INT_MOV_SS)
            intrb |= HV_INTR_MOVSS_BLOCKING;
        (void)shadow_put(priv, VMCS_GUEST_INTERRUPTIBILITY, intrb);
    }

    priv->fpstate_valid = false;
    priv->fpstate_dirty = false;
    st->state_dirty = false;
}

/* ------------------------------------------------------------------ */
/* capability probes                                                    */
/* ------------------------------------------------------------------ */

hv_return_t hv_x86_backend_probe_vm(void)
{
    int fd = open("/dev/kvm", O_RDWR | O_CLOEXEC);
    int api;

    if (fd < 0)
        return hv_x86_errno_to_hv(errno);
    api = x86_ioctl(fd, KVM_GET_API_VERSION, NULL);
    close(fd);
    if (api < 0)
        return hv_x86_errno_to_hv(errno);
    if (api != KVM_API_VERSION)
        return HV_UNSUPPORTED;
    return HV_SUCCESS;
}

static int kvm_max_vcpus(int kvm_fd)
{
    int max = x86_ioctl(kvm_fd, KVM_CHECK_EXTENSION,
                        (void *)(uintptr_t)KVM_CAP_MAX_VCPUS);

    if (max <= 0)
        max = x86_ioctl(kvm_fd, KVM_CHECK_EXTENSION,
                        (void *)(uintptr_t)KVM_CAP_NR_VCPUS);
    if (max <= 0)
        max = 8;
    if ((uint32_t)max > HV_X86_MAX_VCPUS)
        max = (int)HV_X86_MAX_VCPUS;
    return max;
}

hv_return_t hv_x86_backend_capability(uint32_t capability, uint64_t *value)
{
    int fd;
    int max;

    if (value == NULL)
        return HV_BAD_ARGUMENT;
    if (capability != HV_CAP_VCPUMAX)
        return HV_BAD_ARGUMENT;

    fd = open("/dev/kvm", O_RDWR | O_CLOEXEC);
    if (fd < 0)
        return hv_x86_errno_to_hv(errno);
    max = kvm_max_vcpus(fd);
    close(fd);
    *value = (uint64_t)max;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* VM lifecycle                                                         */
/* ------------------------------------------------------------------ */

hv_return_t hv_x86_backend_create_vm(hv_x86_vm_t *vm, hv_vm_options_t flags)
{
    int fd;
    int vm_fd;
    int api;
    uint64_t ident = 0xfffbc000ull;

    (void)flags;

    fd = open("/dev/kvm", O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        int e = errno;
        if (e == ENOENT || e == ENODEV || e == ENXIO)
            return HV_NO_DEVICE;
        return hv_x86_errno_to_hv(e);
    }

    api = x86_ioctl(fd, KVM_GET_API_VERSION, NULL);
    if (api < 0) {
        int e = errno;
        close(fd);
        return hv_x86_errno_to_hv(e);
    }
    if (api != KVM_API_VERSION) {
        close(fd);
        return HV_UNSUPPORTED;
    }

    vm_fd = x86_ioctl(fd, KVM_CREATE_VM, (void *)(uintptr_t)0);
    if (vm_fd < 0) {
        int e = errno;
        close(fd);
        return hv_x86_errno_to_hv(e);
    }

    vm->kvm_fd = fd;
    vm->vm_fd = vm_fd;
    vm->max_vcpus = (uint32_t)kvm_max_vcpus(fd);
    vm->irqchip = false;
    vm->tss_configured = false;

    /*
     * An in-kernel irqchip gives the guest a real virtual LAPIC/IOAPIC/8259A
     * and is what the APIC-facing entry points build on.  Some hosts or
     * kernels do not provide it; in that case the VM still runs and the APIC
     * helpers report HV_UNSUPPORTED.
     */
    if (x86_ioctl(vm_fd, KVM_CREATE_IRQCHIP, NULL) == 0) {
        vm->irqchip = true;
        if (x86_ioctl(vm_fd, KVM_SET_TSS_ADDR,
                      (void *)(uintptr_t)0xfffbd000ul) == 0)
            vm->tss_configured = true;
        (void)x86_ioctl(vm_fd, KVM_SET_IDENTITY_MAP_ADDR, &ident);
    }

    vm->next_kvm_vcpu_id = 0;
    return HV_SUCCESS;
}

void hv_x86_backend_destroy_vm(hv_x86_vm_t *vm)
{
    if (vm->vm_fd >= 0) {
        close(vm->vm_fd);
        vm->vm_fd = -1;
    }
    if (vm->kvm_fd >= 0) {
        close(vm->kvm_fd);
        vm->kvm_fd = -1;
    }
    vm->irqchip = false;
    vm->tss_configured = false;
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
    if (flags & (HV_MEMORY_EXEC | HV_MEMORY_UEXEC))
        prot |= PROT_EXEC;
    return prot;
}

static hv_return_t slot_install(hv_x86_vm_t *vm, int slot, void *addr,
                                hv_gpaddr_t gpa, size_t size,
                                hv_memory_flags_t flags)
{
    struct kvm_userspace_memory_region mem;

    memset(&mem, 0, sizeof(mem));
    mem.slot = (uint32_t)slot;
    mem.guest_phys_addr = (uint64_t)gpa;
    mem.memory_size = (uint64_t)size;
    mem.userspace_addr = (uint64_t)(uintptr_t)addr;
    if (!(flags & HV_MEMORY_WRITE))
        mem.flags |= KVM_MEM_READONLY;

    if (x86_ioctl(vm->vm_fd, KVM_SET_USER_MEMORY_REGION, &mem) < 0)
        return hv_x86_errno_to_hv(errno);
    return HV_SUCCESS;
}

static int find_free_slot(const hv_x86_vm_t *vm)
{
    for (int i = 0; i < (int)HV_X86_MAX_MEM_SLOTS; i++) {
        if (!vm->slots[i].used)
            return i;
    }
    return -1;
}

static int count_free_slots(const hv_x86_vm_t *vm)
{
    int n = 0;

    for (int i = 0; i < (int)HV_X86_MAX_MEM_SLOTS; i++) {
        if (!vm->slots[i].used)
            n++;
    }
    return n;
}

static hv_return_t slot_add(hv_x86_vm_t *vm, void *addr, hv_gpaddr_t gpa,
                            size_t size, hv_memory_flags_t flags)
{
    int slot = find_free_slot(vm);
    hv_return_t rc;

    if (slot < 0)
        return HV_NO_RESOURCES;
    rc = slot_install(vm, slot, addr, gpa, size, flags);
    if (rc != HV_SUCCESS)
        return rc;
    vm->slots[slot].gpa = gpa;
    vm->slots[slot].size = size;
    vm->slots[slot].addr = addr;
    vm->slots[slot].flags = flags;
    vm->slots[slot].slot = slot;
    vm->slots[slot].used = true;
    return HV_SUCCESS;
}

static hv_return_t slot_remove(hv_x86_vm_t *vm, int slot)
{
    struct kvm_userspace_memory_region mem;

    memset(&mem, 0, sizeof(mem));
    mem.slot = (uint32_t)slot;
    if (x86_ioctl(vm->vm_fd, KVM_SET_USER_MEMORY_REGION, &mem) < 0)
        return hv_x86_errno_to_hv(errno);
    vm->slots[slot].used = false;
    vm->slots[slot].gpa = 0;
    vm->slots[slot].size = 0;
    vm->slots[slot].addr = NULL;
    vm->slots[slot].flags = 0;
    return HV_SUCCESS;
}

/*
 * Check that [gpa, gpa + size) is covered without holes by mapped slots.
 */
static bool range_is_covered(const hv_x86_vm_t *vm, hv_gpaddr_t gpa,
                             size_t size)
{
    hv_gpaddr_t cur = gpa;
    hv_gpaddr_t end = gpa + size;

    while (cur < end) {
        bool found = false;

        for (int i = 0; i < (int)HV_X86_MAX_MEM_SLOTS; i++) {
            const hv_x86_mem_slot_t *s = &vm->slots[i];

            if (!s->used)
                continue;
            if (s->gpa <= cur && cur < s->gpa + s->size) {
                cur = s->gpa + s->size;
                if (cur > end)
                    cur = end;
                found = true;
                break;
            }
        }
        if (!found)
            return false;
    }
    return true;
}

hv_return_t hv_x86_backend_mem_map(void *addr, hv_gpaddr_t gpa, size_t size,
                                   hv_memory_flags_t flags)
{
    hv_x86_vm_t *vm = hv_x86_vm_state();
    hv_return_t rc;

    pthread_mutex_lock(&vm->lock);

    for (int i = 0; i < (int)HV_X86_MAX_MEM_SLOTS; i++) {
        const hv_x86_mem_slot_t *s = &vm->slots[i];

        if (!s->used)
            continue;
        if (gpa < s->gpa + s->size && s->gpa < gpa + size) {
            pthread_mutex_unlock(&vm->lock);
            return HV_BAD_ARGUMENT;
        }
    }

    if (mprotect(addr, size, host_prot_for_flags(flags)) < 0) {
        rc = hv_x86_errno_to_hv(errno);
        pthread_mutex_unlock(&vm->lock);
        return rc;
    }

    rc = slot_add(vm, addr, gpa, size, flags);
    pthread_mutex_unlock(&vm->lock);
    return rc;
}

hv_return_t hv_x86_backend_mem_unmap(hv_gpaddr_t gpa, size_t size)
{
    hv_x86_vm_t *vm = hv_x86_vm_state();
    int overlaps[HV_X86_MAX_MEM_SLOTS];
    int n_overlaps = 0;
    hv_gpaddr_t end = gpa + size;
    hv_return_t rc = HV_SUCCESS;

    pthread_mutex_lock(&vm->lock);

    if (!range_is_covered(vm, gpa, size)) {
        pthread_mutex_unlock(&vm->lock);
        return HV_BAD_ARGUMENT;
    }

    for (int i = 0; i < (int)HV_X86_MAX_MEM_SLOTS; i++) {
        const hv_x86_mem_slot_t *s = &vm->slots[i];

        if (s->used && s->gpa < end && gpa < s->gpa + s->size)
            overlaps[n_overlaps++] = i;
    }

    for (int k = 0; k < n_overlaps && rc == HV_SUCCESS; k++) {
        hv_x86_mem_slot_t old = vm->slots[overlaps[k]];
        hv_gpaddr_t ov_start = old.gpa > gpa ? old.gpa : gpa;
        hv_gpaddr_t ov_end = old.gpa + old.size < end ? old.gpa + old.size : end;

        rc = slot_remove(vm, overlaps[k]);
        if (rc != HV_SUCCESS)
            break;
        if (old.gpa < ov_start) {
            rc = slot_add(vm, old.addr, old.gpa, (size_t)(ov_start - old.gpa),
                          old.flags);
            if (rc != HV_SUCCESS)
                break;
        }
        if (ov_end < old.gpa + old.size) {
            size_t off = (size_t)(ov_end - old.gpa);
            rc = slot_add(vm, (char *)old.addr + off, ov_end,
                          (size_t)(old.gpa + old.size - ov_end), old.flags);
        }
    }

    pthread_mutex_unlock(&vm->lock);
    return rc;
}

hv_return_t hv_x86_backend_mem_protect(hv_gpaddr_t gpa, size_t size,
                                       hv_memory_flags_t flags)
{
    hv_x86_vm_t *vm = hv_x86_vm_state();
    int overlaps[HV_X86_MAX_MEM_SLOTS];
    int n_overlaps = 0;
    int extra = 0;
    hv_gpaddr_t end = gpa + size;
    hv_return_t rc = HV_SUCCESS;

    pthread_mutex_lock(&vm->lock);

    if (!range_is_covered(vm, gpa, size)) {
        pthread_mutex_unlock(&vm->lock);
        return HV_BAD_ARGUMENT;
    }

    for (int i = 0; i < (int)HV_X86_MAX_MEM_SLOTS; i++) {
        const hv_x86_mem_slot_t *s = &vm->slots[i];

        if (s->used && s->gpa < end && gpa < s->gpa + s->size) {
            overlaps[n_overlaps++] = i;
            if (s->gpa < gpa || s->gpa + s->size > end)
                extra += 2;
        }
    }
    if (count_free_slots(vm) < extra) {
        pthread_mutex_unlock(&vm->lock);
        return HV_NO_RESOURCES;
    }

    for (int k = 0; k < n_overlaps && rc == HV_SUCCESS; k++) {
        hv_x86_mem_slot_t old = vm->slots[overlaps[k]];
        hv_gpaddr_t ov_start = old.gpa > gpa ? old.gpa : gpa;
        hv_gpaddr_t ov_end = old.gpa + old.size < end ? old.gpa + old.size : end;
        size_t ov_len = (size_t)(ov_end - ov_start);
        size_t ov_off = (size_t)(ov_start - old.gpa);

        if (mprotect((char *)old.addr + ov_off, ov_len,
                     host_prot_for_flags(flags)) < 0) {
            rc = hv_x86_errno_to_hv(errno);
            break;
        }

        if (ov_start == old.gpa && ov_end == old.gpa + old.size) {
            /* Whole slot: re-register in place. */
            rc = slot_install(vm, old.slot, old.addr, old.gpa, old.size,
                              flags);
            if (rc == HV_SUCCESS)
                vm->slots[old.slot].flags = flags;
            break;
        }

        rc = slot_remove(vm, old.slot);
        if (rc != HV_SUCCESS)
            break;
        if (old.gpa < ov_start) {
            rc = slot_add(vm, old.addr, old.gpa,
                          (size_t)(ov_start - old.gpa), old.flags);
            if (rc != HV_SUCCESS)
                break;
        }
        rc = slot_add(vm, (char *)old.addr + ov_off, ov_start, ov_len, flags);
        if (rc != HV_SUCCESS)
            break;
        if (ov_end < old.gpa + old.size) {
            size_t off = (size_t)(ov_end - old.gpa);
            rc = slot_add(vm, (char *)old.addr + off, ov_end,
                          (size_t)(old.gpa + old.size - ov_end), old.flags);
        }
    }

    pthread_mutex_unlock(&vm->lock);
    return rc;
}

/* ------------------------------------------------------------------ */
/* vCPU lifecycle                                                       */
/* ------------------------------------------------------------------ */

static int setup_cpuid(int kvm_fd, int vcpu_fd)
{
    size_t cap = 128;
    struct kvm_cpuid2 *cpuid = NULL;
    int r = -1;

    for (int attempt = 0; attempt < 3; attempt++) {
        size_t bytes = sizeof(*cpuid) + cap * sizeof(cpuid->entries[0]);
        struct kvm_cpuid2 *p = realloc(cpuid, bytes);

        if (p == NULL)
            break;
        cpuid = p;
        memset(cpuid, 0, bytes);
        cpuid->nent = (uint32_t)cap;
        r = x86_ioctl(kvm_fd, KVM_GET_SUPPORTED_CPUID, cpuid);
        if (r == 0)
            break;
        if (errno != E2BIG)
            break;
        if (cpuid->nent > cap && cpuid->nent < 4096)
            cap = cpuid->nent;
        else
            cap *= 2;
        r = -1;
    }

    if (r == 0)
        r = x86_vcpu_ioctl(vcpu_fd, KVM_SET_CPUID2, cpuid);
    free(cpuid);
    return r;
}

hv_return_t hv_x86_backend_vcpu_create(hv_x86_vcpu_t *st, uint32_t kvm_id)
{
    hv_x86_vm_t *vm = hv_x86_vm_state();
    hv_x86_linux_vcpu_priv_t *priv;
    int fd;
    int mmap_size;
    void *run;
    int xs;

    (void)kvm_id;
    priv = calloc(1, sizeof(*priv));
    if (priv == NULL)
        return HV_NO_RESOURCES;

    fd = x86_ioctl(vm->vm_fd, KVM_CREATE_VCPU, (void *)(uintptr_t)st->kvm_id);
    if (fd < 0) {
        int e = errno;
        free(priv);
        return hv_x86_errno_to_hv(e);
    }

    mmap_size = x86_ioctl(vm->kvm_fd, KVM_GET_VCPU_MMAP_SIZE, NULL);
    if (mmap_size <= 0) {
        int e = errno;
        close(fd);
        free(priv);
        return hv_x86_errno_to_hv(e);
    }
    run = mmap(NULL, (size_t)mmap_size, PROT_READ | PROT_WRITE, MAP_SHARED,
               fd, 0);
    if (run == MAP_FAILED) {
        int e = errno;
        close(fd);
        free(priv);
        return hv_x86_errno_to_hv(e);
    }

    st->run_fd = fd;
    st->run_mmap = run;
    st->run_mmap_sz = (size_t)mmap_size;
    st->backend_priv = priv;

    if (setup_cpuid(vm->kvm_fd, fd) < 0) {
        int e = errno;
        munmap(run, (size_t)mmap_size);
        close(fd);
        st->run_fd = -1;
        st->run_mmap = NULL;
        st->backend_priv = NULL;
        free(priv);
        return hv_x86_errno_to_hv(e);
    }

    xs = x86_ioctl(vm->vm_fd, KVM_CHECK_EXTENSION,
                   (void *)(uintptr_t)KVM_CAP_XSAVE2);
    if (xs <= 0)
        xs = x86_ioctl(vm->kvm_fd, KVM_CHECK_EXTENSION,
                       (void *)(uintptr_t)KVM_CAP_XSAVE2);
    if (xs < 4096)
        xs = 4096;
    priv->fpstate_size = (size_t)xs;
    priv->fpstate = calloc(1, priv->fpstate_size);
    if (priv->fpstate == NULL) {
        munmap(run, (size_t)mmap_size);
        close(fd);
        st->run_fd = -1;
        st->run_mmap = NULL;
        st->backend_priv = NULL;
        free(priv);
        return HV_NO_RESOURCES;
    }
    (void)fetch_fpstate(st, priv);

    /*
     * Apple's API has no BSP/AP distinction: every vCPU a VMM creates must be
     * runnable when hv_vcpu_run() is called.  KVM starts non-BSP vCPUs of an
     * in-kernel-irqchip VM in the INIT-received state, waiting for a SIPI, so
     * mark the vCPU runnable explicitly.  (KVM's BSP is vCPU 0; a vCPU created
     * after an earlier one was destroyed gets a higher KVM id and would
     * otherwise wait forever.)
     */
    {
        struct kvm_mp_state mps;

        memset(&mps, 0, sizeof(mps));
        mps.mp_state = KVM_MP_STATE_RUNNABLE;
        if (x86_vcpu_ioctl(fd, KVM_SET_MP_STATE, &mps) < 0) {
            int e = errno;
            munmap(run, (size_t)mmap_size);
            close(fd);
            st->run_fd = -1;
            st->run_mmap = NULL;
            st->backend_priv = NULL;
            free(priv->fpstate);
            free(priv);
            return hv_x86_errno_to_hv(e);
        }
    }

    st->xcr0 = 1;
    st->created = true;
    sync_out(st);

    /*
     * A vCPU created after hv_vm_sync_tsc() starts at the synchronised
     * guest TSC, advanced by the time elapsed since that call.
     */
    if (vm->tsc_sync_valid) {
        uint64_t now = hv_tsc_clock();
        uint64_t tsc = vm->tsc_sync_target + (now - vm->tsc_sync_host);
        (void)kvm_set_one_msr(fd, HV_MSR_IA32_TSC, tsc);
    }

    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_vcpu_destroy(hv_x86_vcpu_t *st)
{
    hv_x86_linux_vcpu_priv_t *priv = st->backend_priv;

    if (st->run_mmap && st->run_mmap != MAP_FAILED) {
        munmap(st->run_mmap, st->run_mmap_sz);
        st->run_mmap = NULL;
    }
    if (st->run_fd >= 0) {
        close(st->run_fd);
        st->run_fd = -1;
    }
    if (priv != NULL) {
        free(priv->fpstate);
        priv->fpstate = NULL;
        free(priv);
        st->backend_priv = NULL;
    }
    st->created = false;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* run / exit translation                                               */
/* ------------------------------------------------------------------ */

static void reset_exit(hv_x86_vcpu_t *st)
{
    st->exit_reason = 0;
    st->exit_qualification = 0;
    st->exit_instr_len = 0;
    st->exit_guest_phys = 0;
    st->exit_guest_linear = 0;
    st->exit_irq_info = 0;
    st->exit_irq_error = 0;
    st->exit_idt_vec_info = 0;
    st->exit_idt_vec_error = 0;
    st->exit_instr_error = 0;
    st->exit_vmx_instr_info = 0;
    st->exit_guest_phys_valid = false;
    st->exit_guest_linear_valid = false;
    st->last_run_failed = false;
    st->vmx_status = 0;
}

static void translate_exit(hv_x86_vcpu_t *st, const struct kvm_run *run)
{
    reset_exit(st);

    switch (run->exit_reason) {
    case KVM_EXIT_MMIO:
        st->exit_reason = VMX_REASON_EPT_VIOLATION;
        st->exit_guest_phys = run->mmio.phys_addr;
        st->exit_guest_phys_valid = true;
        st->exit_guest_linear = run->mmio.phys_addr;
        st->exit_guest_linear_valid = true;
        st->exit_qualification =
            (run->mmio.is_write ? HV_EPT_WRITE : HV_EPT_READ) |
            HV_EPT_READABLE | HV_EPT_WRITEABLE | HV_EPT_EXECUTABLE |
            HV_EPT_GLA_VALID | HV_EPT_XLAT_VALID;
        break;

    case KVM_EXIT_IO:
        st->exit_reason = VMX_REASON_IO;
        st->exit_qualification =
            (uint64_t)(run->io.size - 1u) |
            (run->io.direction == KVM_EXIT_IO_IN ? 8ull : 0ull) |
            ((uint64_t)run->io.port << 16);
        break;

    case KVM_EXIT_HLT:
        st->exit_reason = VMX_REASON_HLT;
        break;

    case KVM_EXIT_SHUTDOWN:
    case KVM_EXIT_SYSTEM_EVENT:
        st->exit_reason = VMX_REASON_TRIPLE_FAULT;
        break;

    case KVM_EXIT_INTR:
        st->exit_reason = VMX_REASON_IRQ;
        break;

    case KVM_EXIT_IRQ_WINDOW_OPEN:
        st->exit_reason = VMX_REASON_IRQ_WND;
        break;

    case KVM_EXIT_X86_RDMSR:
        st->exit_reason = VMX_REASON_RDMSR;
        break;

    case KVM_EXIT_X86_WRMSR:
        st->exit_reason = VMX_REASON_WRMSR;
        break;

    case KVM_EXIT_IOAPIC_EOI:
        st->exit_reason = VMX_REASON_APIC_ACCESS;
        break;

    case KVM_EXIT_FAIL_ENTRY:
        st->exit_reason = VMX_REASON_VMENTRY_GUEST;
        st->exit_instr_error = run->fail_entry.hardware_entry_failure_reason;
        st->last_run_failed = true;
        st->vmx_status = 0x2;   /* VMfail: ZF set, CF clear */
        break;

    case KVM_EXIT_INTERNAL_ERROR:
        st->exit_reason = VMX_REASON_VMENTRY_GUEST;
        st->exit_instr_error = run->internal.suberror;
        st->last_run_failed = true;
        st->vmx_status = 0x2;
        break;

    case KVM_EXIT_DEBUG:
        st->exit_reason = VMX_REASON_EXC_NMI;
        break;

    default:
        st->exit_reason = VMX_REASON_EXC_NMI;
        break;
    }
}

hv_return_t hv_x86_backend_vcpu_run(hv_x86_vcpu_t *st)
{
    hv_x86_linux_vcpu_priv_t *priv = st->backend_priv;
    uint64_t t0, t1;
    int r, e;
    hv_return_t rc;

    if (!st->created)
        return HV_BAD_ARGUMENT;
    if (!pthread_equal(st->owner, pthread_self()))
        return HV_BAD_ARGUMENT;

    if (st->hlt_tracking) {
        st->idle_time_ns += backend_monotonic_ns() - st->hlt_since_ns;
        st->hlt_tracking = false;
    }

    if (atomic_exchange(&st->kick_pending, false)) {
        reset_exit(st);
        st->exit_reason = VMX_REASON_IRQ;
        return HV_SUCCESS;
    }

    rc = sync_in(st);
    if (rc != HV_SUCCESS) {
        st->last_run_failed = true;
        st->vmx_status = 0x2;
        return rc;
    }

    if (atomic_exchange(&st->kick_pending, false)) {
        reset_exit(st);
        st->exit_reason = VMX_REASON_IRQ;
        return HV_SUCCESS;
    }

    t0 = backend_monotonic_ns();
    r = ioctl(st->run_fd, KVM_RUN, 0);
    e = errno;
    t1 = backend_monotonic_ns();
    st->exec_time_ns += (t1 - t0);

    if (r < 0) {
        if (e == EINTR || e == EAGAIN) {
            atomic_store(&st->kick_pending, false);
            reset_exit(st);
            st->exit_reason = VMX_REASON_IRQ;
            sync_out(st);
            return HV_SUCCESS;
        }
        st->last_run_failed = true;
        st->vmx_status = 0x2;
        return hv_x86_errno_to_hv(e);
    }

    translate_exit(st, (const struct kvm_run *)st->run_mmap);
    sync_out(st);

    if (st->exit_reason == VMX_REASON_HLT) {
        st->hlt_tracking = true;
        st->hlt_since_ns = backend_monotonic_ns();
    }

    if (st->last_run_failed)
        return HV_ERROR;
    (void)priv;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* cross-thread kick                                                    */
/* ------------------------------------------------------------------ */

static pthread_once_t g_kick_signal_once = PTHREAD_ONCE_INIT;
static int g_kick_signal = 0;

static void kick_signal_handler(int sig)
{
    (void)sig;
}

static void kick_signal_init(void)
{
    struct sigaction sa;
    /*
     * Prefer a realtime signal above the libc's internal ones on Linux, but
     * fall back to SIGUSR2 where realtime signals do not exist (Darwin's
     * headers, which the Darling target compiles against, define no
     * SIGRTMIN/SIGRTMAX).
     */
#if defined(SIGRTMIN)
    int sig = SIGRTMIN + 6;
#if defined(SIGRTMAX)
    if (sig > SIGRTMAX)
        sig = SIGUSR2;
#endif
#else
    int sig = SIGUSR2;
#endif
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = kick_signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    if (sigaction(sig, &sa, NULL) == 0)
        g_kick_signal = sig;
}

hv_return_t hv_x86_backend_vcpu_kick(hv_x86_vcpu_t *st)
{
    pthread_once(&g_kick_signal_once, kick_signal_init);
    atomic_store(&st->kick_pending, true);
    if (atomic_load(&st->in_run) && g_kick_signal != 0)
        (void)pthread_kill(st->owner, g_kick_signal);
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* TLB and TSC operations                                               */
/* ------------------------------------------------------------------ */

hv_return_t hv_x86_backend_vcpu_invalidate_tlb(hv_x86_vcpu_t *st)
{
    struct kvm_sregs s;
    uint64_t old_cr4;

    if (st->state_dirty)
        return HV_SUCCESS;      /* the next sync_in installs and flushes */

    if (x86_vcpu_ioctl(st->run_fd, KVM_GET_SREGS, &s) < 0)
        return hv_x86_errno_to_hv(errno);
    old_cr4 = s.cr4;
    s.cr4 = old_cr4 ^ HV_CR4_PGE;
    if (x86_vcpu_ioctl(st->run_fd, KVM_SET_SREGS, &s) < 0)
        return hv_x86_errno_to_hv(errno);
    s.cr4 = old_cr4;
    if (x86_vcpu_ioctl(st->run_fd, KVM_SET_SREGS, &s) < 0)
        return hv_x86_errno_to_hv(errno);
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_vcpu_set_tsc(hv_x86_vcpu_t *st, uint64_t tsc)
{
    int r = kvm_set_one_msr(st->run_fd, HV_MSR_IA32_TSC, tsc);

    if (r < 0)
        return hv_x86_errno_to_hv(errno);
    if (r == 0)
        return HV_UNSUPPORTED;
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_vcpu_set_tsc_relative(hv_x86_vcpu_t *st,
                                                 int64_t offset)
{
    hv_x86_linux_vcpu_priv_t *priv = st->backend_priv;
    uint64_t target = hv_tsc_clock() + (uint64_t)offset;
    hv_return_t rc = hv_x86_backend_vcpu_set_tsc(st, target);

    (void)shadow_put(priv, VMCS_CTRL_TSC_OFFSET, (uint64_t)offset);
    return rc;
}

hv_return_t hv_x86_backend_vcpu_vmx_status(hv_x86_vcpu_t *st, uint32_t *status)
{
    *status = st->vmx_status;
    if (st->last_run_failed)
        return HV_ERROR;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* FP/SIMD state                                                        */
/* ------------------------------------------------------------------ */

hv_return_t hv_x86_backend_vcpu_read_fpstate(hv_x86_vcpu_t *st, void *buffer,
                                             size_t size)
{
    hv_x86_linux_vcpu_priv_t *priv = st->backend_priv;

    if (size < priv->fpstate_size)
        return HV_BAD_ARGUMENT;
    if (!priv->fpstate_valid) {
        if (fetch_fpstate(st, priv) < 0)
            return hv_x86_errno_to_hv(errno);
    }
    memcpy(buffer, priv->fpstate, priv->fpstate_size);
    if (size > priv->fpstate_size)
        memset((char *)buffer + priv->fpstate_size, 0,
               size - priv->fpstate_size);
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_vcpu_write_fpstate(hv_x86_vcpu_t *st,
                                              const void *buffer, size_t size)
{
    hv_x86_linux_vcpu_priv_t *priv = st->backend_priv;

    if (size < priv->fpstate_size)
        return HV_BAD_ARGUMENT;
    memcpy(priv->fpstate, buffer, priv->fpstate_size);
    priv->fpstate_valid = true;
    priv->fpstate_dirty = true;
    st->state_dirty = true;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* MSRs                                                                 */
/* ------------------------------------------------------------------ */

hv_return_t hv_x86_backend_vcpu_msr_supported(hv_x86_vcpu_t *st, uint32_t msr,
                                              bool *readable, bool *writable)
{
    uint64_t v = 0;
    int r = kvm_get_one_msr(st->run_fd, msr, &v);

    if (r < 0)
        return hv_x86_errno_to_hv(errno);
    *readable = (r == 1);
    *writable = (r == 1);
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_vcpu_read_msr(hv_x86_vcpu_t *st, uint32_t msr,
                                         uint64_t *value)
{
    int r;

    switch (msr) {
    case HV_MSR_IA32_EFER:
        *value = st->efer;
        return HV_SUCCESS;
    case HV_MSR_IA32_FS_BASE:
        *value = st->seg[HV_X86_SEG_FS].base;
        return HV_SUCCESS;
    case HV_MSR_IA32_GS_BASE:
        *value = st->seg[HV_X86_SEG_GS].base;
        return HV_SUCCESS;
    case HV_MSR_IA32_APICBASE:
        *value = st->apic_base;
        return HV_SUCCESS;
    default:
        break;
    }

    r = kvm_get_one_msr(st->run_fd, msr, value);
    if (r < 0)
        return hv_x86_errno_to_hv(errno);
    if (r == 0)
        return HV_UNSUPPORTED;
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_vcpu_write_msr(hv_x86_vcpu_t *st, uint32_t msr,
                                          uint64_t value)
{
    int r;

    switch (msr) {
    case HV_MSR_IA32_EFER:
        st->efer = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case HV_MSR_IA32_FS_BASE:
        st->seg[HV_X86_SEG_FS].base = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case HV_MSR_IA32_GS_BASE:
        st->seg[HV_X86_SEG_GS].base = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case HV_MSR_IA32_APICBASE:
        st->apic_base = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case HV_MSR_IA32_TSC:
    case HV_MSR_IA32_TSC_ADJUST:
    default:
        break;
    }

    r = kvm_set_one_msr(st->run_fd, msr, value);
    if (r < 0)
        return hv_x86_errno_to_hv(errno);
    if (r == 0)
        return HV_UNSUPPORTED;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* VMCS access                                                          */
/* ------------------------------------------------------------------ */

static int field_to_segment(uint32_t field)
{
    switch (field) {
    case VMCS_GUEST_ES: case VMCS_GUEST_ES_LIMIT: case VMCS_GUEST_ES_AR:
    case VMCS_GUEST_ES_BASE:
        return HV_X86_SEG_ES;
    case VMCS_GUEST_CS: case VMCS_GUEST_CS_LIMIT: case VMCS_GUEST_CS_AR:
    case VMCS_GUEST_CS_BASE:
        return HV_X86_SEG_CS;
    case VMCS_GUEST_SS: case VMCS_GUEST_SS_LIMIT: case VMCS_GUEST_SS_AR:
    case VMCS_GUEST_SS_BASE:
        return HV_X86_SEG_SS;
    case VMCS_GUEST_DS: case VMCS_GUEST_DS_LIMIT: case VMCS_GUEST_DS_AR:
    case VMCS_GUEST_DS_BASE:
        return HV_X86_SEG_DS;
    case VMCS_GUEST_FS: case VMCS_GUEST_FS_LIMIT: case VMCS_GUEST_FS_AR:
    case VMCS_GUEST_FS_BASE:
        return HV_X86_SEG_FS;
    case VMCS_GUEST_GS: case VMCS_GUEST_GS_LIMIT: case VMCS_GUEST_GS_AR:
    case VMCS_GUEST_GS_BASE:
        return HV_X86_SEG_GS;
    case VMCS_GUEST_LDTR: case VMCS_GUEST_LDTR_LIMIT:
    case VMCS_GUEST_LDTR_AR: case VMCS_GUEST_LDTR_BASE:
        return HV_X86_SEG_LDTR;
    case VMCS_GUEST_TR: case VMCS_GUEST_TR_LIMIT: case VMCS_GUEST_TR_AR:
    case VMCS_GUEST_TR_BASE:
        return HV_X86_SEG_TR;
    default:
        return -1;
    }
}

static bool field_is_known(uint32_t field)
{
    if (field > VMCS_MAX || (field & 1u) != 0)
        return false;
    if (field <= 0x0004u)
        return true;
    if (field >= 0x0800u && field <= 0x0812u)
        return true;
    if (field >= 0x0c00u && field <= 0x0c0cu)
        return true;
    if (field >= 0x2000u && field <= 0x2036u)
        return true;
    if (field == 0x2400u)
        return true;
    if (field >= 0x2800u && field <= 0x2818u)
        return true;
    if (field >= 0x2c00u && field <= 0x2c06u)
        return true;
    if (field >= 0x4000u && field <= 0x4022u)
        return true;
    if (field >= 0x4400u && field <= 0x440eu)
        return true;
    if (field >= 0x4800u && field <= 0x482eu)
        return true;
    if (field == 0x4c00u)
        return true;
    if (field >= 0x6000u && field <= 0x600eu)
        return true;
    if (field >= 0x6400u && field <= 0x640au)
        return true;
    if (field >= 0x6800u && field <= 0x682cu)
        return true;
    if (field >= 0x6c00u && field <= 0x6c1cu)
        return true;
    return false;
}

static bool field_is_readonly(uint32_t field)
{
    if (field == VMCS_GUEST_PHYSICAL_ADDRESS)
        return true;
    if (field >= 0x4400u && field <= 0x440eu)
        return true;
    if (field >= 0x6400u && field <= 0x640au)
        return true;
    return false;
}

/* Guest MSR-backed VMCS fields: returns MSR index or 0 if none. */
static uint32_t field_to_msr(uint32_t field)
{
    switch (field) {
    case VMCS_GUEST_IA32_SYSENTER_CS:
        return HV_MSR_IA32_SYSENTER_CS;
    case VMCS_GUEST_SYSENTER_ESP:
        return HV_MSR_IA32_SYSENTER_ESP;
    case VMCS_GUEST_SYSENTER_EIP:
        return HV_MSR_IA32_SYSENTER_EIP;
    case VMCS_GUEST_IA32_PAT:
        return HV_MSR_IA32_PAT;
    case VMCS_GUEST_IA32_DEBUGCTL:
        return HV_MSR_IA32_DEBUGCTL;
    case VMCS_GUEST_IA32_PERF_GLOBAL_CTRL:
        return HV_MSR_IA32_PERF_GLOBAL_CTRL;
    case VMCS_GUEST_IA32_BNDCFGS:
        return HV_MSR_IA32_BNDCFGS;
    case VMCS_GUEST_IA32_RTIT_CTL:
        return HV_MSR_IA32_RTIT_CTL;
    case VMCS_GUEST_IA32_PKRS:
        return HV_MSR_IA32_PKRS;
    default:
        return 0;
    }
}

static hv_return_t vmcs_read_field(hv_x86_vcpu_t *st, uint32_t field,
                                   uint64_t *value)
{
    hv_x86_linux_vcpu_priv_t *priv = st->backend_priv;
    int seg = field_to_segment(field);

    if (seg >= 0) {
        if (field >= 0x0800u && field <= 0x080eu) {
            *value = st->seg[seg].selector;
            return HV_SUCCESS;
        }
        if (field >= 0x4800u && field <= 0x480eu) {
            *value = st->seg[seg].limit;
            return HV_SUCCESS;
        }
        if (field >= 0x4814u && field <= 0x4822u) {
            *value = hv_x86_ar_pack(&st->seg[seg]);
            return HV_SUCCESS;
        }
        *value = st->seg[seg].base;
        return HV_SUCCESS;
    }

    switch (field) {
    case VMCS_GUEST_GDTR_BASE: *value = st->gdt_base; return HV_SUCCESS;
    case VMCS_GUEST_GDTR_LIMIT: *value = st->gdt_limit; return HV_SUCCESS;
    case VMCS_GUEST_IDTR_BASE: *value = st->idt_base; return HV_SUCCESS;
    case VMCS_GUEST_IDTR_LIMIT: *value = st->idt_limit; return HV_SUCCESS;
    case VMCS_GUEST_CR0: *value = st->cr[0]; return HV_SUCCESS;
    case VMCS_GUEST_CR3: *value = st->cr[3]; return HV_SUCCESS;
    case VMCS_GUEST_CR4: *value = st->cr[4]; return HV_SUCCESS;
    case VMCS_GUEST_DR7: *value = st->dr7; return HV_SUCCESS;
    case VMCS_GUEST_RSP: *value = st->gpr[HV_X86_RSP]; return HV_SUCCESS;
    case VMCS_GUEST_RIP: *value = st->gpr[HV_X86_RIP]; return HV_SUCCESS;
    case VMCS_GUEST_RFLAGS: *value = st->gpr[HV_X86_RFLAGS]; return HV_SUCCESS;
    case VMCS_GUEST_IA32_EFER: *value = st->efer; return HV_SUCCESS;

    case VMCS_RO_INSTR_ERROR: *value = st->exit_instr_error; return HV_SUCCESS;
    case VMCS_RO_EXIT_REASON: *value = st->exit_reason; return HV_SUCCESS;
    case VMCS_RO_VMEXIT_IRQ_INFO: *value = st->exit_irq_info; return HV_SUCCESS;
    case VMCS_RO_VMEXIT_IRQ_ERROR: *value = st->exit_irq_error; return HV_SUCCESS;
    case VMCS_RO_IDT_VECTOR_INFO: *value = st->exit_idt_vec_info; return HV_SUCCESS;
    case VMCS_RO_IDT_VECTOR_ERROR: *value = st->exit_idt_vec_error; return HV_SUCCESS;
    case VMCS_RO_VMEXIT_INSTR_LEN: *value = st->exit_instr_len; return HV_SUCCESS;
    case VMCS_RO_VMX_INSTR_INFO: *value = st->exit_vmx_instr_info; return HV_SUCCESS;
    case VMCS_RO_EXIT_QUALIFIC: *value = st->exit_qualification; return HV_SUCCESS;
    case VMCS_RO_IO_RCX: *value = st->gpr[HV_X86_RCX]; return HV_SUCCESS;
    case VMCS_RO_IO_RSI: *value = st->gpr[HV_X86_RSI]; return HV_SUCCESS;
    case VMCS_RO_IO_RDI: *value = st->gpr[HV_X86_RDI]; return HV_SUCCESS;
    case VMCS_RO_IO_RIP: *value = st->gpr[HV_X86_RIP]; return HV_SUCCESS;
    case VMCS_RO_GUEST_LIN_ADDR:
        *value = st->exit_guest_linear_valid ? st->exit_guest_linear : 0;
        return HV_SUCCESS;
    case VMCS_GUEST_PHYSICAL_ADDRESS:
        *value = st->exit_guest_phys_valid ? st->exit_guest_phys : 0;
        return HV_SUCCESS;

    case VMCS_CTRL_TSC_OFFSET: {
        uint64_t v;
        if (shadow_get(priv, field, &v)) {
            *value = v;
        } else {
            *value = 0;
        }
        return HV_SUCCESS;
    }

    default:
        break;
    }

    {
        uint32_t msr = field_to_msr(field);
        if (msr != 0) {
            uint64_t v = 0;
            int r = kvm_get_one_msr(st->run_fd, msr, &v);
            if (r == 1) {
                *value = v;
                return HV_SUCCESS;
            }
            if (shadow_get(priv, field, &v)) {
                *value = v;
                return HV_SUCCESS;
            }
            *value = 0;
            return HV_SUCCESS;
        }
    }

    if (field_is_readonly(field))
        return HV_BAD_ARGUMENT;

    *value = shadow_get_or_zero(priv, field);
    return HV_SUCCESS;
}

static hv_return_t vmcs_write_field(hv_x86_vcpu_t *st, uint32_t field,
                                    uint64_t value)
{
    hv_x86_linux_vcpu_priv_t *priv = st->backend_priv;
    int seg = field_to_segment(field);

    if (field_is_readonly(field))
        return HV_BAD_ARGUMENT;

    if (seg >= 0) {
        if (field >= 0x0800u && field <= 0x080eu) {
            st->seg[seg].selector = (uint16_t)value;
            st->state_dirty = true;
            return HV_SUCCESS;
        }
        if (field >= 0x4800u && field <= 0x480eu) {
            st->seg[seg].limit = (uint32_t)value;
            st->state_dirty = true;
            return HV_SUCCESS;
        }
        if (field >= 0x4814u && field <= 0x4822u) {
            uint16_t selector = st->seg[seg].selector;
            uint64_t base = st->seg[seg].base;
            uint32_t limit = st->seg[seg].limit;
            hv_x86_ar_unpack((uint32_t)value, &st->seg[seg]);
            st->seg[seg].selector = selector;
            st->seg[seg].base = base;
            st->seg[seg].limit = limit;
            st->state_dirty = true;
            return HV_SUCCESS;
        }
        st->seg[seg].base = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    }

    switch (field) {
    case VMCS_GUEST_GDTR_BASE:
        st->gdt_base = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case VMCS_GUEST_GDTR_LIMIT:
        st->gdt_limit = (uint32_t)value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case VMCS_GUEST_IDTR_BASE:
        st->idt_base = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case VMCS_GUEST_IDTR_LIMIT:
        st->idt_limit = (uint32_t)value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case VMCS_GUEST_CR0:
        st->cr[0] = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case VMCS_GUEST_CR3:
        st->cr[3] = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case VMCS_GUEST_CR4:
        st->cr[4] = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case VMCS_GUEST_DR7:
        st->dr7 = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case VMCS_GUEST_RSP:
        st->gpr[HV_X86_RSP] = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case VMCS_GUEST_RIP:
        st->gpr[HV_X86_RIP] = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case VMCS_GUEST_RFLAGS:
        st->gpr[HV_X86_RFLAGS] = value;
        st->state_dirty = true;
        return HV_SUCCESS;
    case VMCS_GUEST_IA32_EFER:
        st->efer = value;
        st->state_dirty = true;
        return HV_SUCCESS;

    case VMCS_CTRL_TSC_OFFSET: {
        int64_t off = (int64_t)value;
        (void)shadow_put(priv, field, value);
        st->tsc_shadow_offset = value;
        st->tsc_shadow_offset_valid = true;
        return hv_x86_backend_vcpu_set_tsc_relative(st, off);
    }

    case VMCS_CTRL_VMENTRY_IRQ_INFO:
    case VMCS_CTRL_VMENTRY_EXC_ERROR:
    case VMCS_CTRL_VMENTRY_INSTR_LEN:
    case VMCS_GUEST_INTERRUPTIBILITY:
    case VMCS_GUEST_ACTIVITY_STATE:
    case VMCS_CTRL_VMENTRY_CONTROLS:
    case VMCS_CTRL_CPU_BASED:
    case VMCS_CTRL_CPU_BASED2:
    case VMCS_CTRL_PIN_BASED:
        if (!shadow_put(priv, field, value))
            return HV_NO_RESOURCES;
        return HV_SUCCESS;

    default:
        break;
    }

    {
        uint32_t msr = field_to_msr(field);
        if (msr != 0) {
            int r = kvm_set_one_msr(st->run_fd, msr, value);
            if (r == 1)
                return HV_SUCCESS;
            if (r == 0) {
                /* Not exposed by KVM: keep it in the shadow. */
                if (!shadow_put(priv, field, value))
                    return HV_NO_RESOURCES;
                return HV_SUCCESS;
            }
            return hv_x86_errno_to_hv(errno);
        }
    }

    if (!shadow_put(priv, field, value))
        return HV_NO_RESOURCES;
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_vmcs_read(hv_x86_vcpu_t *st, uint32_t field,
                                     uint64_t *value)
{
    if (!field_is_known(field))
        return HV_BAD_ARGUMENT;
    return vmcs_read_field(st, field, value);
}

hv_return_t hv_x86_backend_vmcs_write(hv_x86_vcpu_t *st, uint32_t field,
                                      uint64_t value)
{
    if (!field_is_known(field))
        return HV_BAD_ARGUMENT;
    return vmcs_write_field(st, field, value);
}

hv_return_t hv_x86_backend_vmcs_cap_write(hv_x86_vcpu_t *st, uint32_t field,
                                          uint64_t *allowed_0,
                                          uint64_t *allowed_1)
{
    (void)st;

    if (!field_is_known(field))
        return HV_BAD_ARGUMENT;
    if (field_is_readonly(field)) {
        *allowed_0 = 0;
        *allowed_1 = 0;
        return HV_SUCCESS;
    }
    /*
     * The VMX control fields are accepted and remembered (KVM owns the real
     * execution controls); guest-state and shadow fields accept any bit
     * pattern.
     */
    *allowed_0 = 0;
    *allowed_1 = HV_X86_VMCS_ANY;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* VMX capabilities and MSR information                                 */
/* ------------------------------------------------------------------ */

typedef struct vmx_caps {
    bool     valid;
    uint64_t basic;
    uint64_t pinbased;
    uint64_t procbased;
    uint64_t procbased2;
    uint64_t entry;
    uint64_t exit;
    uint64_t misc;
    uint64_t cr0_fixed0;
    uint64_t cr0_fixed1;
    uint64_t cr4_fixed0;
    uint64_t cr4_fixed1;
    uint64_t vmcs_enum;
    uint64_t ept_vpid_cap;
    uint64_t true_pinbased;
    uint64_t true_procbased;
    uint64_t true_entry;
    uint64_t true_exit;
} vmx_caps_t;

static pthread_mutex_t g_caps_lock = PTHREAD_MUTEX_INITIALIZER;
static vmx_caps_t g_caps;

static void read_vmx_caps_from_fd(int fd, vmx_caps_t *caps)
{
    struct {
        uint32_t index;
        uint64_t *slot;
    } map[] = {
        { HV_MSR_VMX_BASIC, &caps->basic },
        { HV_MSR_VMX_PINBASED_CTLS, &caps->pinbased },
        { HV_MSR_VMX_PROCBASED_CTLS, &caps->procbased },
        { HV_MSR_VMX_EXIT_CTLS, &caps->exit },
        { HV_MSR_VMX_ENTRY_CTLS, &caps->entry },
        { HV_MSR_VMX_MISC, &caps->misc },
        { HV_MSR_VMX_CR0_FIXED0, &caps->cr0_fixed0 },
        { HV_MSR_VMX_CR0_FIXED1, &caps->cr0_fixed1 },
        { HV_MSR_VMX_CR4_FIXED0, &caps->cr4_fixed0 },
        { HV_MSR_VMX_CR4_FIXED1, &caps->cr4_fixed1 },
        { HV_MSR_VMX_VMCS_ENUM, &caps->vmcs_enum },
        { HV_MSR_VMX_PROCBASED_CTLS2, &caps->procbased2 },
        { HV_MSR_VMX_EPT_VPID_CAP, &caps->ept_vpid_cap },
        { HV_MSR_VMX_TRUE_PINBASED, &caps->true_pinbased },
        { HV_MSR_VMX_TRUE_PROCBASED, &caps->true_procbased },
        { HV_MSR_VMX_TRUE_EXIT, &caps->true_exit },
        { HV_MSR_VMX_TRUE_ENTRY, &caps->true_entry },
    };

    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        uint64_t v = 0;
        if (kvm_get_one_msr(fd, map[i].index, &v) == 1)
            *map[i].slot = v;
    }
}

static bool ensure_vmx_caps(vmx_caps_t *out)
{
    bool ok = false;

    pthread_mutex_lock(&g_caps_lock);
    if (!g_caps.valid) {
        int kvm_fd = open("/dev/kvm", O_RDWR | O_CLOEXEC);

        if (kvm_fd >= 0) {
            int vm_fd = x86_ioctl(kvm_fd, KVM_CREATE_VM,
                                  (void *)(uintptr_t)0);
            if (vm_fd >= 0) {
                int vcpu_fd = x86_ioctl(vm_fd, KVM_CREATE_VCPU,
                                        (void *)(uintptr_t)0);
                if (vcpu_fd >= 0) {
                    /*
                     * VMX capability MSRs are only readable when the vCPU's
                     * CPUID advertises VMX, so install the host-supported
                     * CPUID set first.
                     */
                    (void)setup_cpuid(kvm_fd, vcpu_fd);
                    read_vmx_caps_from_fd(vcpu_fd, &g_caps);
                    g_caps.valid = true;
                    close(vcpu_fd);
                }
                close(vm_fd);
            }
            close(kvm_fd);
        }
    }
    if (g_caps.valid) {
        *out = g_caps;
        ok = true;
    }
    pthread_mutex_unlock(&g_caps_lock);
    return ok;
}

hv_return_t hv_x86_backend_vmx_read_capability(hv_vmx_capability_t field,
                                               uint64_t *value)
{
    vmx_caps_t caps;

    if (value == NULL)
        return HV_BAD_ARGUMENT;
    if (!ensure_vmx_caps(&caps))
        return HV_NO_DEVICE;

    switch (field) {
    case HV_VMX_CAP_PINBASED: *value = caps.pinbased; return HV_SUCCESS;
    case HV_VMX_CAP_PROCBASED: *value = caps.procbased; return HV_SUCCESS;
    case HV_VMX_CAP_PROCBASED2: *value = caps.procbased2; return HV_SUCCESS;
    case HV_VMX_CAP_ENTRY: *value = caps.entry; return HV_SUCCESS;
    case HV_VMX_CAP_EXIT: *value = caps.exit; return HV_SUCCESS;
    case HV_VMX_CAP_BASIC: *value = caps.basic; return HV_SUCCESS;
    case HV_VMX_CAP_TRUE_PINBASED: *value = caps.true_pinbased; return HV_SUCCESS;
    case HV_VMX_CAP_TRUE_PROCBASED: *value = caps.true_procbased; return HV_SUCCESS;
    case HV_VMX_CAP_TRUE_ENTRY: *value = caps.true_entry; return HV_SUCCESS;
    case HV_VMX_CAP_TRUE_EXIT: *value = caps.true_exit; return HV_SUCCESS;
    case HV_VMX_CAP_MISC: *value = caps.misc; return HV_SUCCESS;
    case HV_VMX_CAP_CR0_FIXED0: *value = caps.cr0_fixed0; return HV_SUCCESS;
    case HV_VMX_CAP_CR0_FIXED1: *value = caps.cr0_fixed1; return HV_SUCCESS;
    case HV_VMX_CAP_CR4_FIXED0: *value = caps.cr4_fixed0; return HV_SUCCESS;
    case HV_VMX_CAP_CR4_FIXED1: *value = caps.cr4_fixed1; return HV_SUCCESS;
    case HV_VMX_CAP_VMCS_ENUM: *value = caps.vmcs_enum; return HV_SUCCESS;
    case HV_VMX_CAP_EPT_VPID_CAP: *value = caps.ept_vpid_cap; return HV_SUCCESS;
    case HV_VMX_CAP_PREEMPTION_TIMER:
        /*
         * KVM does not expose the VMX preemption timer as a deadline
         * mechanism; report no timer so callers fall back to blocking runs.
         */
        *value = 0;
        return HV_SUCCESS;
    default:
        return HV_BAD_ARGUMENT;
    }
}

static int read_host_msr(uint32_t msr, uint64_t *value)
{
    int kvm_fd = open("/dev/kvm", O_RDWR | O_CLOEXEC);
    int r = 0;

    if (kvm_fd < 0)
        return -1;
    {
        int vm_fd = x86_ioctl(kvm_fd, KVM_CREATE_VM, (void *)(uintptr_t)0);
        if (vm_fd >= 0) {
            int vcpu_fd = x86_ioctl(vm_fd, KVM_CREATE_VCPU,
                                    (void *)(uintptr_t)0);
            if (vcpu_fd >= 0) {
                (void)setup_cpuid(kvm_fd, vcpu_fd);
                r = kvm_get_one_msr(vcpu_fd, msr, value);
                close(vcpu_fd);
            }
            close(vm_fd);
        }
    }
    close(kvm_fd);
    return r;
}

hv_return_t hv_x86_backend_vmx_get_msr_info(hv_vmx_msr_info_t field,
                                            uint64_t *value)
{
    uint64_t v = 0;
    int r;

    if (value == NULL)
        return HV_BAD_ARGUMENT;

    switch (field) {
    case HV_VMX_INFO_MSR_IA32_ARCH_CAPABILITIES:
    case HV_VMX_INFO_MSR_IA32_PERF_CAPABILITIES: {
        uint32_t msr = (field == HV_VMX_INFO_MSR_IA32_ARCH_CAPABILITIES)
                           ? HV_MSR_IA32_ARCH_CAPABILITIES
                           : HV_MSR_IA32_PERF_CAPABILITIES;

        r = read_host_msr(msr, &v);
        if (r < 0)
            return HV_NO_DEVICE;
        /* When KVM does not expose the host MSR, report zero. */
        *value = (r == 1) ? v : 0;
        return HV_SUCCESS;
    }
    default:
        return HV_UNSUPPORTED;
    }
}

hv_return_t hv_x86_backend_vmx_set_apic_address(hv_x86_vcpu_t *st,
                                                hv_gpaddr_t gpa)
{
    st->apic_base = (gpa & ~0xfffull) | (st->apic_base & 0xfffull) | 0x800ull;
    st->state_dirty = true;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* extended exit information                                            */
/* ------------------------------------------------------------------ */

hv_return_t hv_x86_backend_vcpu_exit_info(hv_x86_vcpu_t *st,
                                          hv_vm_exitinfo_t *code)
{
    if (!st->created)
        return HV_BAD_ARGUMENT;
    *code = HV_VM_EXITINFO_VMX;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* interrupt controllers                                                */
/* ------------------------------------------------------------------ */

static bool lapic_get_state(hv_x86_vcpu_t *st, struct kvm_lapic_state *lapic)
{
    if (!hv_x86_vm_state()->irqchip)
        return false;
    return x86_vcpu_ioctl(st->run_fd, KVM_GET_LAPIC, lapic) == 0;
}

static bool lapic_put_state(hv_x86_vcpu_t *st, struct kvm_lapic_state *lapic)
{
    if (!hv_x86_vm_state()->irqchip)
        return false;
    return x86_vcpu_ioctl(st->run_fd, KVM_SET_LAPIC, lapic) == 0;
}

static uint32_t lapic_reg(const struct kvm_lapic_state *lapic,
                          uint32_t offset)
{
    uint32_t v;

    memcpy(&v, lapic->regs + offset, sizeof(v));
    return v;
}

static void lapic_set_reg(struct kvm_lapic_state *lapic, uint32_t offset,
                          uint32_t value)
{
    memcpy(lapic->regs + offset, &value, sizeof(value));
}

hv_return_t hv_x86_backend_vcpu_apic_read(hv_x86_vcpu_t *st, uint32_t offset,
                                          uint32_t *data)
{
    struct kvm_lapic_state lapic;

    if (!hv_x86_vm_state()->irqchip)
        return HV_UNSUPPORTED;
    if (!lapic_get_state(st, &lapic))
        return hv_x86_errno_to_hv(errno);
    *data = lapic_reg(&lapic, offset);
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_vcpu_apic_write(hv_x86_vcpu_t *st, uint32_t offset,
                                           uint32_t data, bool *no_side_effect)
{
    struct kvm_lapic_state lapic;

    if (!hv_x86_vm_state()->irqchip)
        return HV_UNSUPPORTED;
    if (!lapic_get_state(st, &lapic))
        return hv_x86_errno_to_hv(errno);
    lapic_set_reg(&lapic, offset, data);
    if (!lapic_put_state(st, &lapic))
        return hv_x86_errno_to_hv(errno);

    /*
     * The write updates the virtual LAPIC register page.  Side-effect
     * registers (EOI, ICR, timer) are not dispatched by KVM_SET_LAPIC; the
     * caller is told that it may need to handle them itself.
     */
    *no_side_effect = !(offset == 0x0b0u ||
                        offset == 0x300u || offset == 0x310u ||
                        (offset >= 0x380u && offset <= 0x3f0u));
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_vcpu_apic_get_state(hv_x86_vcpu_t *st,
                                               hv_apic_state_ext_t *state)
{
    struct kvm_lapic_state lapic;
    struct hv_apic_state *a = &state->state;

    if (!hv_x86_vm_state()->irqchip)
        return HV_UNSUPPORTED;
    if (!lapic_get_state(st, &lapic))
        return hv_x86_errno_to_hv(errno);

    memset(a, 0, sizeof(*a));
    a->apic_id = lapic_reg(&lapic, 0x020) >> 24;
    a->ver = lapic_reg(&lapic, 0x030);
    a->tpr = lapic_reg(&lapic, 0x080);
    a->apr = lapic_reg(&lapic, 0x090);
    a->ldr = lapic_reg(&lapic, 0x0d0);
    a->dfr = lapic_reg(&lapic, 0x0e0);
    a->svr = lapic_reg(&lapic, 0x0f0);
    for (int i = 0; i < 8; i++) {
        a->isr[i] = lapic_reg(&lapic, (uint32_t)(0x100 + i * 0x10));
        a->tmr[i] = lapic_reg(&lapic, (uint32_t)(0x180 + i * 0x10));
        a->irr[i] = lapic_reg(&lapic, (uint32_t)(0x200 + i * 0x10));
    }
    a->esr = lapic_reg(&lapic, 0x280);
    for (int i = 0; i < 7; i++)
        a->lvt[i] = lapic_reg(&lapic, (uint32_t)(0x320 + i * 0x10));
    a->icr[0] = lapic_reg(&lapic, 0x300);
    a->icr[1] = lapic_reg(&lapic, 0x310);
    a->icr_timer = lapic_reg(&lapic, 0x380);
    a->ccr_timer = lapic_reg(&lapic, 0x390);
    a->dcr_timer = lapic_reg(&lapic, 0x3e0);
    a->apic_gpa = st->apic_base & ~0xfffull;
    a->boot_state = HV_BS_RUNNING;

    {
        uint64_t deadline = 0;
        if (kvm_get_one_msr(st->run_fd, HV_MSR_IA32_TSC_DEADLINE,
                            &deadline) == 1)
            a->tsc_deadline = deadline;
    }
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_vcpu_apic_put_state(
    hv_x86_vcpu_t *st, const hv_apic_state_ext_t *state)
{
    const struct hv_apic_state *a = &state->state;
    struct kvm_lapic_state lapic;

    if (!hv_x86_vm_state()->irqchip)
        return HV_UNSUPPORTED;
    if (!lapic_get_state(st, &lapic))
        return hv_x86_errno_to_hv(errno);

    lapic_set_reg(&lapic, 0x020, (a->apic_id & 0xffu) << 24);
    lapic_set_reg(&lapic, 0x030, a->ver);
    lapic_set_reg(&lapic, 0x080, a->tpr);
    lapic_set_reg(&lapic, 0x090, a->apr);
    lapic_set_reg(&lapic, 0x0d0, a->ldr);
    lapic_set_reg(&lapic, 0x0e0, a->dfr);
    lapic_set_reg(&lapic, 0x0f0, a->svr);
    for (int i = 0; i < 8; i++) {
        lapic_set_reg(&lapic, (uint32_t)(0x100 + i * 0x10), a->isr[i]);
        lapic_set_reg(&lapic, (uint32_t)(0x180 + i * 0x10), a->tmr[i]);
        lapic_set_reg(&lapic, (uint32_t)(0x200 + i * 0x10), a->irr[i]);
    }
    lapic_set_reg(&lapic, 0x280, a->esr);
    for (int i = 0; i < 7; i++)
        lapic_set_reg(&lapic, (uint32_t)(0x320 + i * 0x10), a->lvt[i]);
    lapic_set_reg(&lapic, 0x300, a->icr[0]);
    lapic_set_reg(&lapic, 0x310, a->icr[1]);
    lapic_set_reg(&lapic, 0x380, a->icr_timer);
    lapic_set_reg(&lapic, 0x390, a->ccr_timer);
    lapic_set_reg(&lapic, 0x3e0, a->dcr_timer);
    if (!lapic_put_state(st, &lapic))
        return hv_x86_errno_to_hv(errno);

    if (a->tsc_deadline != 0)
        (void)kvm_set_one_msr(st->run_fd, HV_MSR_IA32_TSC_DEADLINE,
                              a->tsc_deadline);
    if (a->apic_gpa != 0) {
        st->apic_base = (a->apic_gpa & ~0xfffull) |
                        (st->apic_base & 0xfffull) | 0x800ull;
        st->state_dirty = true;
    }
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_lapic_msi(uint64_t addr, uint64_t data)
{
    struct kvm_msi msi;
    int r;

    if (!hv_x86_vm_state()->irqchip)
        return HV_UNSUPPORTED;
    memset(&msi, 0, sizeof(msi));
    msi.address_lo = (uint32_t)addr;
    msi.address_hi = (uint32_t)(addr >> 32);
    msi.data = (uint32_t)data;
    msi.flags = 0;
    r = x86_ioctl(hv_x86_vm_state()->vm_fd, KVM_SIGNAL_MSI, &msi);
    if (r < 0)
        return hv_x86_errno_to_hv(errno);
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_lapic_set_intr(hv_x86_vcpu_t *st, uint8_t vector,
                                          hv_apic_intr_trigger_t trigger)
{
    uint64_t addr;
    uint64_t data;
    uint32_t dest;

    if (!hv_x86_vm_state()->irqchip)
        return HV_UNSUPPORTED;
    if (trigger == HV_APIC_EDGE_TRIGGER_AEOI)
        return HV_UNSUPPORTED;
    dest = st->kvm_id & 0xffu;
    if (dest != st->kvm_id)
        return HV_UNSUPPORTED;
    addr = 0xfee00000ull | ((uint64_t)dest << 12);
    data = vector;
    if (trigger == HV_APIC_LEVEL_TRIGGER)
        data |= (1ull << 15);       /* level-triggered MSI */
    return hv_x86_backend_lapic_msi(addr, data);
}

hv_return_t hv_x86_backend_vcpu_inject_extint(hv_x86_vcpu_t *st)
{
    (void)st;
    if (!hv_x86_vm_state()->irqchip)
        return HV_UNSUPPORTED;
    /*
     * With an in-kernel LAPIC, pending external interrupts are delivered by
     * KVM on the next VM entry; there is no userspace queue to add to.
     */
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_ioapic_assert_irq(int intin, bool level)
{
    struct kvm_irq_level irq;
    int r;

    if (!hv_x86_vm_state()->irqchip)
        return HV_UNSUPPORTED;
    memset(&irq, 0, sizeof(irq));
    irq.irq = (uint32_t)intin;
    irq.level = level ? 1u : 0u;
    r = x86_ioctl(hv_x86_vm_state()->vm_fd, KVM_IRQ_LINE, &irq);
    if (r < 0)
        return hv_x86_errno_to_hv(errno);
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_atpic_assert_irq(int irq, bool level)
{
    struct kvm_irq_level lvl;
    int r;

    if (!hv_x86_vm_state()->irqchip)
        return HV_UNSUPPORTED;
    memset(&lvl, 0, sizeof(lvl));
    lvl.irq = (uint32_t)irq;
    lvl.level = level ? 1u : 0u;
    r = x86_ioctl(hv_x86_vm_state()->vm_fd, KVM_IRQ_LINE, &lvl);
    if (r < 0)
        return hv_x86_errno_to_hv(errno);
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_send_ioapic_intr(uint64_t data)
{
    uint32_t vector = (uint32_t)(data & 0xffu);
    uint32_t delivery = (uint32_t)((data >> 8) & 7u);
    uint32_t dest_mode = (uint32_t)((data >> 11) & 1u);
    uint32_t polarity = (uint32_t)((data >> 13) & 1u);
    uint32_t trigger = (uint32_t)((data >> 15) & 1u);
    uint32_t mask = (uint32_t)((data >> 16) & 1u);
    uint32_t dest = (uint32_t)((data >> 56) & 0xffu);
    uint64_t addr, msi_data;

    if (!hv_x86_vm_state()->irqchip)
        return HV_UNSUPPORTED;
    if (mask || delivery != 0 || dest_mode != 0)
        return HV_UNSUPPORTED;

    addr = 0xfee00000ull | ((uint64_t)dest << 12);
    msi_data = vector;
    if (trigger) {
        msi_data |= (1ull << 15);
        if (!polarity)
            msi_data |= (1ull << 14);   /* active-low -> deassert */
    }
    return hv_x86_backend_lapic_msi(addr, msi_data);
}

static int ioapic_get(hv_x86_vm_t *vm, struct kvm_irqchip *chip)
{
    memset(chip, 0, sizeof(*chip));
    chip->chip_id = KVM_IRQCHIP_IOAPIC;
    return x86_ioctl(vm->vm_fd, KVM_GET_IRQCHIP, chip);
}

static int ioapic_put(hv_x86_vm_t *vm, struct kvm_irqchip *chip)
{
    chip->chip_id = KVM_IRQCHIP_IOAPIC;
    return x86_ioctl(vm->vm_fd, KVM_SET_IRQCHIP, chip);
}

hv_return_t hv_x86_backend_ioapic_read(hv_gpaddr_t gpa, uint32_t *data)
{
    hv_x86_vm_t *vm = hv_x86_vm_state();
    struct kvm_irqchip chip;
    uint32_t offset = (uint32_t)(gpa & 0xfffu);
    uint32_t sel, reg;

    if (!vm->irqchip)
        return HV_UNSUPPORTED;
    if (ioapic_get(vm, &chip) < 0)
        return hv_x86_errno_to_hv(errno);
    sel = chip.chip.ioapic.ioregsel;
    if (offset == 0x00u) {
        *data = sel;
        return HV_SUCCESS;
    }
    if (offset != 0x10u)
        return HV_BAD_ARGUMENT;
    reg = sel >> 1;
    if (reg >= KVM_IOAPIC_NUM_PINS) {
        *data = 0;
        return HV_SUCCESS;
    }
    *data = (sel & 1u) ? (uint32_t)(chip.chip.ioapic.redirtbl[reg].bits >> 32)
                       : (uint32_t)chip.chip.ioapic.redirtbl[reg].bits;
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_ioapic_write(hv_gpaddr_t gpa, uint32_t data)
{
    hv_x86_vm_t *vm = hv_x86_vm_state();
    struct kvm_irqchip chip;
    uint32_t offset = (uint32_t)(gpa & 0xfffu);
    uint32_t sel, reg;

    if (!vm->irqchip)
        return HV_UNSUPPORTED;
    if (ioapic_get(vm, &chip) < 0)
        return hv_x86_errno_to_hv(errno);
    if (offset == 0x00u) {
        chip.chip.ioapic.ioregsel = data;
        if (ioapic_put(vm, &chip) < 0)
            return hv_x86_errno_to_hv(errno);
        return HV_SUCCESS;
    }
    if (offset != 0x10u)
        return HV_BAD_ARGUMENT;
    sel = chip.chip.ioapic.ioregsel;
    reg = sel >> 1;
    if (reg >= KVM_IOAPIC_NUM_PINS)
        return HV_BAD_ARGUMENT;
    if (sel & 1u) {
        chip.chip.ioapic.redirtbl[reg].bits =
            (chip.chip.ioapic.redirtbl[reg].bits & 0xffffffffull) |
            ((uint64_t)data << 32);
    } else {
        chip.chip.ioapic.redirtbl[reg].bits =
            (chip.chip.ioapic.redirtbl[reg].bits & 0xffffffff00000000ull) |
            data;
    }
    if (ioapic_put(vm, &chip) < 0)
        return hv_x86_errno_to_hv(errno);
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_ioapic_get_state(hv_ioapic_state_ext_t *state)
{
    hv_x86_vm_t *vm = hv_x86_vm_state();
    struct kvm_irqchip chip;
    struct hv_ioapic_state *s = &state->state;

    if (!vm->irqchip)
        return HV_UNSUPPORTED;
    if (ioapic_get(vm, &chip) < 0)
        return hv_x86_errno_to_hv(errno);

    memset(s, 0, sizeof(*s));
    for (int i = 0; i < KVM_IOAPIC_NUM_PINS; i++)
        s->rtbl[i] = chip.chip.ioapic.redirtbl[i].bits;
    s->irr = chip.chip.ioapic.irr;
    s->ioa_id = chip.chip.ioapic.id;
    s->ioregsel = chip.chip.ioapic.ioregsel;
    return HV_SUCCESS;
}

hv_return_t hv_x86_backend_ioapic_put_state(
    const hv_ioapic_state_ext_t *state)
{
    hv_x86_vm_t *vm = hv_x86_vm_state();
    struct kvm_irqchip chip;
    const struct hv_ioapic_state *s = &state->state;

    if (!vm->irqchip)
        return HV_UNSUPPORTED;
    for (int i = KVM_IOAPIC_NUM_PINS; i < 32; i++) {
        if (s->rtbl[i] != 0)
            return HV_UNSUPPORTED;
    }
    if (ioapic_get(vm, &chip) < 0)
        return hv_x86_errno_to_hv(errno);
    for (int i = 0; i < KVM_IOAPIC_NUM_PINS; i++)
        chip.chip.ioapic.redirtbl[i].bits = s->rtbl[i];
    chip.chip.ioapic.irr = s->irr;
    chip.chip.ioapic.id = s->ioa_id;
    chip.chip.ioapic.ioregsel = s->ioregsel;
    if (ioapic_put(vm, &chip) < 0)
        return hv_x86_errno_to_hv(errno);
    return HV_SUCCESS;
}

#else  /* not (Linux and x86_64) */

typedef int hv_backend_linux_x86_unused_t;

#endif /* __linux__ && __x86_64__ */
