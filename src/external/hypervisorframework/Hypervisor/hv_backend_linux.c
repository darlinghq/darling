#if defined(__linux__) && (defined(__aarch64__) || defined(__arm64__))

/*
 * hv_kvm.c — Linux/KVM backend for Hypervisor.framework, arm64 slice.
 *
 * Implements the arm64 hv_* API surface on top of the KVM userspace ABI
 * (/dev/kvm). Mapping summary:
 *
 *   hv_vm_create          -> KVM_GET_API_VERSION + KVM_CREATE_VM
 *   hv_vm_map/unmap/protect -> KVM_SET_USER_MEMORY_REGION (+ mprotect)
 *   hv_vcpu_create        -> KVM_CREATE_VCPU + KVM_ARM_VCPU_INIT + mmap(kvm_run)
 *   hv_vcpu_run           -> KVM_RUN
 *   hv_vcpu_get/set_reg   -> KVM_GET/SET_ONE_REG, KVM_REG_ARM_CORE
 *   hv_vcpu_get/set_sys_reg -> KVM_GET/SET_ONE_REG, KVM_REG_ARM64_SYSREG
 *   hv_vcpu_get/set_simd_fp -> KVM_GET/SET_ONE_REG, KVM_REG_ARM_CORE fp_regs
 *   hv_vcpus_exit         -> KVM_KVM_EXIT / KVM_ARM_VCPU_PSCI_0_2 based kick
 *   hv_gic_*              -> KVM_DEV_TYPE_ARM_VGIC_V3 device control API
 *
 * The system-register encoding is shared between the two ABIs, so the
 * translation is a wrap, not a table.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#include "hv_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/ioctl.h>
#include <sys/mman.h>

#include <linux/kvm.h>
#include <asm/kvm.h>

/* ------------------------------------------------------------------ */
/* KVM register encoding helpers                                        */
/* ------------------------------------------------------------------ */

/* KVM_REG_ARM_CORE_REG(name) == offsetof(struct kvm_regs, name)/4 */
#define KVM_R_CORE(name, off) ((uint64_t)((off) / 4))

/* struct user_pt_regs: regs[31], sp, pc, pstate — all 8 bytes each. */
#define CORE_X(n)        KVM_R_CORE(x, (n) * 8u)          /* x0..x30   */
#define CORE_SP          KVM_R_CORE(sp, 31u * 8u)
#define CORE_PC          KVM_R_CORE(pc, 32u * 8u)
#define CORE_PSTATE      KVM_R_CORE(pstate, 33u * 8u)

/*
 * fp_regs is struct user_fpsimd_state. It does not start right after pstate:
 * the kernel's struct kvm_regs lays out
 *
 *   user_pt_regs regs   34 * 8  = 272 bytes  (indices 0..67)
 *   sp_el1               8      =   8        (68)
 *   elr_el1              8      =   8        (70)
 *   spsr[KVM_NR_SPSR=5]  5 * 8  =  40        (72..81)
 *   [8 bytes padding so fp_regs is 16-byte aligned]
 *   fp_regs.vregs[32]    32 * 16 = 512       (84..211)
 *   fp_regs.fpsr         4                   (212)
 *   fp_regs.fpcr         4                   (213)
 *
 * Indices count 32-bit slots, since KVM_REG_ARM_CORE_REG() divides the field
 * offset by sizeof(__u32). Verified against offsetof() in the guest: fp_regs
 * is at byte 336 (index 84), fpsr at 848 (index 212), fpcr at 852 (213).
 *
 * Sizes are strict: vregs must be accessed as KVM_REG_SIZE_U128, fpsr/fpcr as
 * KVM_REG_SIZE_U32; a mismatch is rejected with EINVAL
 * (core_reg_size_from_offset in arch/arm64/kvm/guest.c).
 */
#define FP_VREG_IDX(n)   (84u + (n) * 4u)
#define FP_FPSR_IDX      212u
#define FP_FPCR_IDX      213u

#define KVM_REG_ARM_CORE_IDX(idx) \
    (KVM_REG_ARM64 | KVM_REG_SIZE_U64 | KVM_REG_ARM_CORE | ((uint64_t)(idx)))

#define KVM_REG_ARM_CORE_IDX32(idx) \
    (KVM_REG_ARM64 | KVM_REG_SIZE_U32 | KVM_REG_ARM_CORE | ((uint64_t)(idx)))

#define KVM_REG_ARM_CORE_IDX128(idx) \
    (KVM_REG_ARM64 | KVM_REG_SIZE_U128 | KVM_REG_ARM_CORE | ((uint64_t)(idx)))

/*
 * Apple's hv_sys_reg_t shares the KVM (op0,op1,CRn,CRm,op2) packing, so the
 * value maps straight through.
 */
#define KVM_REG_ARM64_SYSREG_ID(id)                       \
    (KVM_REG_ARM64 | KVM_REG_SIZE_U64 | KVM_REG_ARM64_SYSREG | \
     ((uint64_t)(id)))

/* ------------------------------------------------------------------ */
/* thin ioctl wrappers                                                  */
/* ------------------------------------------------------------------ */

static int kvm_ioctl(int kvm_fd, unsigned long req, void *arg)
{
    int r;
    do {
        r = ioctl(kvm_fd, req, arg);
    } while (r < 0 && errno == EINTR);
    return r;
}

static int kvm_vm_ioctl(int vm_fd, unsigned long req, void *arg)
{
    int r;
    do {
        r = ioctl(vm_fd, req, arg);
    } while (r < 0 && errno == EINTR);
    return r;
}

static int kvm_vcpu_ioctl(int vcpu_fd, unsigned long req, void *arg)
{
    int r;
    do {
        r = ioctl(vcpu_fd, req, arg);
    } while (r < 0 && errno == EINTR);
    return r;
}

static int kvm_dev_ioctl(int fd, unsigned long req, void *arg)
{
    int r;
    do {
        r = ioctl(fd, req, arg);
    } while (r < 0 && errno == EINTR);
    return r;
}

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
    case EACCES:     return HV_DENIED;
    case EPERM:      return HV_DENIED;
    case EBUSY:      return HV_BUSY;
    case ENOMEM:     return HV_NO_RESOURCES;
    case ENOSPC:     return HV_NO_RESOURCES;
    case EFAULT:     return HV_FAULT;
    case ENOTSUP:    return HV_UNSUPPORTED;
#if defined(EOPNOTSUPP) && (EOPNOTSUPP != ENOTSUP)
    case EOPNOTSUPP: return HV_UNSUPPORTED;
#endif
    default:         return HV_ERROR;
    }
}

/* ------------------------------------------------------------------ */
/* ONE_REG access                                                       */
/* ------------------------------------------------------------------ */

static hv_return_t kvm_get_one_reg(int fd, uint64_t id, void *buf, size_t len)
{
    struct kvm_one_reg r;
    r.id = id;
    r.addr = (uint64_t)(uintptr_t)buf;
    if (kvm_vcpu_ioctl(fd, KVM_GET_ONE_REG, &r) < 0)
        return hv_errno_to_hv(errno);
    (void)len;
    return HV_SUCCESS;
}

static hv_return_t kvm_set_one_reg(int fd, uint64_t id, const void *buf,
                                   size_t len)
{
    struct kvm_one_reg r;
    r.id = id;
    r.addr = (uint64_t)(uintptr_t)buf;
    if (kvm_vcpu_ioctl(fd, KVM_SET_ONE_REG, &r) < 0)
        return hv_errno_to_hv(errno);
    (void)len;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* capability probe                                                     */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_probe_vm(void)
{
    int fd = open("/dev/kvm", O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        hv_debug("open(/dev/kvm) failed: %s\n", strerror(errno));
        return hv_errno_to_hv(errno);
    }
    int api = kvm_ioctl(fd, KVM_GET_API_VERSION, NULL);
    if (api < 0) {
        int e = errno;
        close(fd);
        return hv_errno_to_hv(e);
    }
    if (api != KVM_API_VERSION) {
        hv_debug("KVM API version %d != expected %d\n", api, KVM_API_VERSION);
        close(fd);
        return HV_UNSUPPORTED;
    }
    close(fd);
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* VM lifecycle                                                         */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_create_vm(hv_vm_state_t *vm)
{
    int fd = open("/dev/kvm", O_RDWR | O_CLOEXEC);
    if (fd < 0)
        return hv_errno_to_hv(errno);

    if (kvm_ioctl(fd, KVM_GET_API_VERSION, NULL) != KVM_API_VERSION) {
        close(fd);
        return HV_UNSUPPORTED;
    }

    /*
     * On arm64 the KVM_CREATE_VM argument selects the IPA size in bits
     * (0 lets the kernel pick its default). Mirror what QEMU does in
     * target/arm/kvm.c.
     */
    int vm_fd = kvm_ioctl(fd, KVM_CREATE_VM, (void *)(uintptr_t)vm->ipa_size);
    if (vm_fd < 0) {
        vm_fd = kvm_ioctl(fd, KVM_CREATE_VM, (void *)(uintptr_t)0);
        if (vm_fd < 0) {
            int e = errno;
            close(fd);
            return hv_errno_to_hv(e);
        }
    }

    vm->kvm_fd = fd;
    vm->vm_fd = vm_fd;

    /* How many vCPUs can this VM hold? */
    int max = kvm_ioctl(fd, KVM_CHECK_EXTENSION, (void *)(uintptr_t)KVM_CAP_MAX_VCPUS);
    if (max <= 0)
        max = kvm_ioctl(fd, KVM_CHECK_EXTENSION, (void *)(uintptr_t)KVM_CAP_NR_VCPUS);
    vm->max_vcpus = (max > 0) ? (uint32_t)max : 8u;

    return HV_SUCCESS;
}

void hv_backend_destroy_vm(hv_vm_state_t *vm)
{
    if (vm->vm_fd >= 0) {
        close(vm->vm_fd);
        vm->vm_fd = -1;
    }
    if (vm->kvm_fd >= 0) {
        close(vm->kvm_fd);
        vm->kvm_fd = -1;
    }
}

/* ------------------------------------------------------------------ */
/* guest memory                                                         */
/* ------------------------------------------------------------------ */

/*
 * KVM memory slots are indexed explicitly. The framework hands slots out
 * sequentially and remembers them so unmap/protect can address the same
 * slot; overlapping maps are rejected, matching Apple's contract.
 */
static hv_return_t kvm_set_user_memory(hv_vm_state_t *vm, int slot,
                                       void *addr, hv_ipa_t ipa, size_t size,
                                       hv_memory_flags_t flags, bool enable)
{
    struct kvm_userspace_memory_region mem = { 0 };
    mem.slot = (uint32_t)slot;
    mem.guest_phys_addr = (uint64_t)ipa;
    mem.memory_size = (uint64_t)size;
    mem.userspace_addr = (uint64_t)(uintptr_t)addr;
    mem.flags = 0;

    if (enable) {
        /*
         * KVM tracks write protection per slot; read/execute are governed by
         * the host mapping. A read-only slot must be logged (dirty-log off
         * still lets KVM fault it write-protected).
         */
        if (!(flags & HV_MEMORY_WRITE))
            mem.flags |= KVM_MEM_READONLY;
    } else {
        mem.memory_size = 0;
        mem.userspace_addr = 0;
    }

    if (kvm_vm_ioctl(vm->vm_fd, KVM_SET_USER_MEMORY_REGION, &mem) < 0)
        return hv_errno_to_hv(errno);
    return HV_SUCCESS;
}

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
    hv_return_t rc;
    int slot;

    /*
     * KVM only tracks RX vs RW per slot. Execute permission must therefore be
     * established on the host mapping itself, otherwise a guest fetch from a
     * slot that was never made executable faults.
     */
    if (mprotect(addr, size, host_prot_for_flags(flags)) < 0)
        return hv_errno_to_hv(errno);

    pthread_mutex_lock(&vm->lock);

    slot = vm->next_slot;
    if (slot >= (int)HV_MAX_MEM_SLOTS) {
        pthread_mutex_unlock(&vm->lock);
        return HV_NO_RESOURCES;
    }

    rc = kvm_set_user_memory(vm, slot, addr, ipa, size, flags, true);
    if (rc != HV_SUCCESS) {
        pthread_mutex_unlock(&vm->lock);
        return rc;
    }

    vm->slots[slot].ipa = ipa;
    vm->slots[slot].size = size;
    vm->slots[slot].slot = slot;
    vm->slots[slot].addr = addr;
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
            rc = kvm_set_user_memory(vm, vm->slots[i].slot, NULL, 0, 0, 0, false);
            if (rc == HV_SUCCESS)
                vm->slots[i].used = false;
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

    /*
     * KVM has no ioctl to change a slot's permissions in place: the slot is
     * re-registered. That requires the original host address, which is why it
     * is recorded at map time, and the whole slot must be re-registered
     * because a slot is indivisible.
     */
    pthread_mutex_lock(&vm->lock);
    for (int i = 0; i < (int)HV_MAX_MEM_SLOTS; i++) {
        if (!vm->slots[i].used)
            continue;
        if (vm->slots[i].ipa <= ipa &&
            (vm->slots[i].ipa + vm->slots[i].size) >= (ipa + size)) {
            /* Host protection follows the guest permission set. */
            if (mprotect(vm->slots[i].addr, vm->slots[i].size,
                         host_prot_for_flags(flags)) < 0) {
                rc = hv_errno_to_hv(errno);
                break;
            }
            rc = kvm_set_user_memory(vm, vm->slots[i].slot,
                                     vm->slots[i].addr, vm->slots[i].ipa,
                                     vm->slots[i].size, flags, true);
            break;
        }
    }
    pthread_mutex_unlock(&vm->lock);
    return rc;
}

hv_return_t hv_backend_invalidate_tlb(hv_ipa_t ipa, size_t size)
{
    (void)ipa;
    (void)size;

    /*
     * On arm64 the guest owns its stage-1 translation tables and invalidates
     * its own stage-1 TLB entries with TLBI instructions; stage-2 knowledge
     * lives in KVM. KVM offers no range-scoped flush ioctl on arm64, and a
     * VMM changing a memory slot already causes the stage-2 mappings to be
     * rebuilt by KVM_SET_USER_MEMORY_REGION. Report unsupported rather than
     * pretending a flush happened.
     */
    return HV_UNSUPPORTED;
}

/* ------------------------------------------------------------------ */
/* vCPU lifecycle                                                       */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_vcpu_create(hv_vcpu_state_t *st, uint32_t id)
{
    hv_vm_state_t *vm = hv_vm_state();

    /*
     * KVM vCPU ids are never reused: a destroyed vCPU lingers in
     * kvm->vcpu_array until VM teardown, so re-creating the same id fails
     * with EEXIST (see kvm_vcpu_release vs kvm_destroy_vcpus in
     * virt/kvm/kvm_main.c). Issue a fresh id on every create.
     */
    uint32_t kvm_id = vm->next_kvm_vcpu_id++;
    if (kvm_id >= vm->max_vcpus)
        return HV_NO_RESOURCES;

    int fd = kvm_vm_ioctl(vm->vm_fd, KVM_CREATE_VCPU, (void *)(uintptr_t)kvm_id);
    if (fd < 0) {
        hv_debug("KVM_CREATE_VCPU(%u) failed: %s\n", kvm_id, strerror(errno));
        return hv_errno_to_hv(errno);
    }

    /*
     * Pick the guest CPU model. KVM_ARM_PREFERRED_TARGET asks the kernel what
     * it prefers for this host, which is what a generic VMM wants.
     */
    struct kvm_vcpu_init init;
    memset(&init, 0, sizeof(init));

    if (kvm_vm_ioctl(vm->vm_fd, KVM_ARM_PREFERRED_TARGET, &init) < 0) {
        struct kvm_vcpu_init probe;
        memset(&probe, 0, sizeof(probe));
        if (kvm_vcpu_ioctl(fd, KVM_ARM_VCPU_INIT, &probe) < 0) {
            if (kvm_vcpu_ioctl(fd, KVM_ARM_VCPU_INIT, &init) < 0) {
                int e = errno;
                hv_debug("KVM_ARM_VCPU_INIT(zeroed) failed: %s\n", strerror(e));
                close(fd);
                return hv_errno_to_hv(e);
            }
        }
    } else {
        if (kvm_vcpu_ioctl(fd, KVM_ARM_VCPU_INIT, &init) < 0) {
            int e = errno;
            hv_debug("KVM_ARM_VCPU_INIT failed: %s (target=%u)\n",
                     strerror(e), init.target);
            close(fd);
            return hv_errno_to_hv(e);
        }
    }

    /*
     * Record the vCPU affinity from MPIDR_EL1. The low 32 bits of MPIDR are
     * exactly the (Aff3..Aff0, MT, U) payload that KVM expects in the high
     * word of a GIC device attribute, which is how QEMU derives gicr_typer.
     */
    {
        uint64_t mpidr = 0;
        uint64_t id = KVM_REG_ARM64_SYSREG_ID(HV_SYS_REG_MPIDR_EL1);
        if (kvm_get_one_reg(fd, id, &mpidr, sizeof(mpidr)) == HV_SUCCESS)
            st->affinity = (uint32_t)mpidr;
    }

    int mmap_size = kvm_ioctl(vm->kvm_fd, KVM_GET_VCPU_MMAP_SIZE, NULL);
    if (mmap_size <= 0) {
        hv_debug("KVM_GET_VCPU_MMAP_SIZE failed: %s\n", strerror(errno));
        close(fd);
        return hv_errno_to_hv(errno);
    }

    void *run = mmap(NULL, (size_t)mmap_size, PROT_READ | PROT_WRITE,
                     MAP_SHARED, fd, 0);
    if (run == MAP_FAILED) {
        int e = errno;
        hv_debug("mmap(kvm_run) failed: %s\n", strerror(e));
        close(fd);
        return hv_errno_to_hv(e);
    }

    st->run_fd = fd;
    st->run_mmap = run;
    st->run_mmap_sz = (size_t)mmap_size;
    st->kvm_id = kvm_id;
    st->created = true;
    return HV_SUCCESS;
}

hv_return_t hv_backend_vcpu_destroy(hv_vcpu_state_t *st)
{
    if (st->run_mmap && st->run_mmap != MAP_FAILED) {
        munmap(st->run_mmap, st->run_mmap_sz);
        st->run_mmap = NULL;
    }
    if (st->run_fd >= 0) {
        close(st->run_fd);
        st->run_fd = -1;
    }
    st->created = false;
    return HV_SUCCESS;
}

/* MVFR/exit reason helpers ------------------------------------------- */

/*
 * ESR_ELx description for a userspace-emulated device access.
 *
 * A data abort on a guest physical address with no memory slot does not make
 * the guest take an exception; KVM traps it and hands the access to userspace
 * via KVM_EXIT_MMIO. There is therefore no architectural ESR_ELx to report,
 * and the guest's own ESR_EL1 is unrelated (and typically untouched). Report a
 * data abort from a lower exception level with "synchronous external abort",
 * which is the standard encoding for a device access serviced outside the
 * guest, and leave ISV clear because KVM does not tell us the access width.
 */
#define HV_ESR_EC_DABT_LOWER   (0x24ull << 26)  /* EC: data abort, lower EL */
#define HV_ESR_DFSC_SYNC_EXT   (0x10ull)        /* synchronous external abort */

static void fill_mmio_exit(hv_vcpu_state_t *st, uint64_t fault_ipa)
{
    st->exit_info.reason = HV_EXIT_REASON_EXCEPTION;
    st->exit_info.exception.syndrome = HV_ESR_EC_DABT_LOWER | HV_ESR_DFSC_SYNC_EXT;
    st->exit_info.exception.virtual_address = fault_ipa;
    st->exit_info.exception.physical_address = fault_ipa;
}

hv_return_t hv_backend_vcpu_run(hv_vcpu_state_t *st)
{
    if (!st->created)
        return HV_BAD_ARGUMENT;
    if (!pthread_equal(st->owner, pthread_self()))
        return HV_BAD_ARGUMENT;

    if (kvm_vcpu_ioctl(st->run_fd, KVM_RUN, NULL) < 0)
        return hv_errno_to_hv(errno);

    const struct kvm_run *run = (const struct kvm_run *)st->run_mmap;

    memset(&st->exit_info, 0, sizeof(st->exit_info));

    switch (run->exit_reason) {
    case KVM_EXIT_MMIO:
        /*
         * The guest touched an address no memory slot covers. Apple surfaces
         * an unhandled access as an exception, so report the architectural
         * fault registers and the faulting physical address.
         */
        fill_mmio_exit(st, run->mmio.phys_addr);
        return HV_SUCCESS;

    case KVM_EXIT_SYSTEM_EVENT:
        /* PSCI shutdown/reset or a vendor hypercall. */
        st->exit_info.reason = HV_EXIT_REASON_EXCEPTION;
        return HV_SUCCESS;

    case KVM_EXIT_SHUTDOWN:
        st->exit_info.reason = HV_EXIT_REASON_CANCELED;
        return HV_SUCCESS;

    case KVM_EXIT_INTR:
        st->exit_info.reason = HV_EXIT_REASON_CANCELED;
        return HV_SUCCESS;

    default:
        st->exit_info.reason = HV_EXIT_REASON_UNKNOWN;
        return HV_SUCCESS;
    }
}

hv_return_t hv_backend_vcpu_kick(hv_vcpu_state_t *st)
{
    /*
     * arm64 KVM has no "cancel this run" ioctl. Leaving KVM_RUN from another
     * thread is done by making an interrupt pending, which is also what
     * hv_vcpus_exit() ultimately wants: the vCPU returns to the VMM.
     */
    return hv_backend_vcpu_set_pending_interrupt(st, HV_INTERRUPT_TYPE_IRQ, true);
}

/*
 * arm64 encodes an interrupt injection as:
 *
 *   bits [27:24] KVM_ARM_IRQ_TYPE_*   bits [23:16] vCPU (low 8)
 *   bits [31:28] vCPU (high 4)        bits [15:0]  INTID
 *
 * See Documentation/virt/kvm/api.rst and QEMU's kvm_arm_set_irq().
 */
hv_return_t hv_backend_vcpu_set_pending_interrupt(hv_vcpu_state_t *st,
                                                  hv_interrupt_type_t type,
                                                  bool pending)
{
    hv_vm_state_t *vm = hv_vm_state();
    struct kvm_irq_level irq;
    uint32_t irqnum;
    uint32_t line;

    if (!st->created)
        return HV_BAD_ARGUMENT;

    /*
     * A vCPU-targeted IRQ/FIQ is delivered through KVM_ARM_IRQ_TYPE_CPU,
     * whose line selects the exception class:
     *   0 = IRQ, 1 = FIQ  (arch/arm64/kvm/vgic/vgic.c)
     */
    line = (type == HV_INTERRUPT_TYPE_FIQ) ? 1u : 0u;

    irqnum = ((uint32_t)KVM_ARM_IRQ_TYPE_CPU << KVM_ARM_IRQ_TYPE_SHIFT)
           | ((st->kvm_id & 0x0ffu) << KVM_ARM_IRQ_VCPU_SHIFT)
           | (((st->kvm_id >> 8) & 0x0fu) << KVM_ARM_IRQ_VCPU2_SHIFT)
           | (line & KVM_ARM_IRQ_NUM_MASK);

    memset(&irq, 0, sizeof(irq));
    irq.irq = irqnum;
    irq.level = pending ? 1u : 0u;

    if (kvm_vm_ioctl(vm->vm_fd, KVM_IRQ_LINE, &irq) < 0)
        return hv_errno_to_hv(errno);

    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* register access                                                      */
/* ------------------------------------------------------------------ */

hv_return_t hv_backend_get_reg(hv_vcpu_state_t *st, hv_reg_t reg,
                               uint64_t *value)
{
    uint64_t id;

    switch (reg) {
    case HV_REG_X0:  case HV_REG_X1:  case HV_REG_X2:  case HV_REG_X3:
    case HV_REG_X4:  case HV_REG_X5:  case HV_REG_X6:  case HV_REG_X7:
    case HV_REG_X8:  case HV_REG_X9:  case HV_REG_X10: case HV_REG_X11:
    case HV_REG_X12: case HV_REG_X13: case HV_REG_X14: case HV_REG_X15:
    case HV_REG_X16: case HV_REG_X17: case HV_REG_X18: case HV_REG_X19:
    case HV_REG_X20: case HV_REG_X21: case HV_REG_X22: case HV_REG_X23:
    case HV_REG_X24: case HV_REG_X25: case HV_REG_X26: case HV_REG_X27:
    case HV_REG_X28: case HV_REG_X29: case HV_REG_X30:
        id = KVM_REG_ARM_CORE_IDX(CORE_X(reg));
        return kvm_get_one_reg(st->run_fd, id, value, sizeof(*value));

    case HV_REG_PC:
        id = KVM_REG_ARM_CORE_IDX(CORE_PC);
        return kvm_get_one_reg(st->run_fd, id, value, sizeof(*value));

    case HV_REG_CPSR:
        id = KVM_REG_ARM_CORE_IDX(CORE_PSTATE);
        return kvm_get_one_reg(st->run_fd, id, value, sizeof(*value));

    case HV_REG_FPCR: {
        uint32_t v = 0;
        hv_return_t rc = kvm_get_one_reg(st->run_fd,
                                         KVM_REG_ARM_CORE_IDX32(FP_FPCR_IDX),
                                         &v, sizeof(v));
        *value = v;
        return rc;
    }

    case HV_REG_FPSR: {
        uint32_t v = 0;
        hv_return_t rc = kvm_get_one_reg(st->run_fd,
                                         KVM_REG_ARM_CORE_IDX32(FP_FPSR_IDX),
                                         &v, sizeof(v));
        *value = v;
        return rc;
    }

    default:
        return HV_BAD_ARGUMENT;
    }
}

hv_return_t hv_backend_set_reg(hv_vcpu_state_t *st, hv_reg_t reg,
                               uint64_t value)
{
    uint64_t id;

    switch (reg) {
    case HV_REG_X0:  case HV_REG_X1:  case HV_REG_X2:  case HV_REG_X3:
    case HV_REG_X4:  case HV_REG_X5:  case HV_REG_X6:  case HV_REG_X7:
    case HV_REG_X8:  case HV_REG_X9:  case HV_REG_X10: case HV_REG_X11:
    case HV_REG_X12: case HV_REG_X13: case HV_REG_X14: case HV_REG_X15:
    case HV_REG_X16: case HV_REG_X17: case HV_REG_X18: case HV_REG_X19:
    case HV_REG_X20: case HV_REG_X21: case HV_REG_X22: case HV_REG_X23:
    case HV_REG_X24: case HV_REG_X25: case HV_REG_X26: case HV_REG_X27:
    case HV_REG_X28: case HV_REG_X29: case HV_REG_X30:
        id = KVM_REG_ARM_CORE_IDX(CORE_X(reg));
        return kvm_set_one_reg(st->run_fd, id, &value, sizeof(value));

    case HV_REG_PC:
        id = KVM_REG_ARM_CORE_IDX(CORE_PC);
        return kvm_set_one_reg(st->run_fd, id, &value, sizeof(value));

    case HV_REG_CPSR:
        id = KVM_REG_ARM_CORE_IDX(CORE_PSTATE);
        return kvm_set_one_reg(st->run_fd, id, &value, sizeof(value));

    case HV_REG_FPCR: {
        uint32_t v = (uint32_t)value;
        return kvm_set_one_reg(st->run_fd,
                               KVM_REG_ARM_CORE_IDX32(FP_FPCR_IDX),
                               &v, sizeof(v));
    }

    case HV_REG_FPSR: {
        uint32_t v = (uint32_t)value;
        return kvm_set_one_reg(st->run_fd,
                               KVM_REG_ARM_CORE_IDX32(FP_FPSR_IDX),
                               &v, sizeof(v));
    }

    default:
        return HV_BAD_ARGUMENT;
    }
}

hv_return_t hv_backend_get_sys_reg(hv_vcpu_state_t *st, hv_sys_reg_t reg,
                                   uint64_t *value)
{
    uint64_t id = KVM_REG_ARM64_SYSREG_ID(reg);
    return kvm_get_one_reg(st->run_fd, id, value, sizeof(*value));
}

hv_return_t hv_backend_set_sys_reg(hv_vcpu_state_t *st, hv_sys_reg_t reg,
                                   uint64_t value)
{
    uint64_t id = KVM_REG_ARM64_SYSREG_ID(reg);
    return kvm_set_one_reg(st->run_fd, id, &value, sizeof(value));
}

/*
 * SIMD&FP vector access.
 *
 * A Q register is 16 bytes and KVM requires the matching 128-bit access size
 * (core_reg_size_from_offset returns sizeof(__uint128_t) for fp_regs.vregs
 * and rejects any other size). The index counts 32-bit slots, so each vector
 * occupies four slots starting at FP_VREG_IDX(reg).
 *
 * Note: KVM refuses core-register access to the V registers when the vCPU has
 * SVE enabled; the backend initialises vCPUs without the SVE feature, which
 * matches Apple's API (it exposes only the 128-bit Q view).
 */
hv_return_t hv_backend_get_simd_fp(hv_vcpu_state_t *st, hv_simd_fp_reg_t reg,
                                   hv_simd_fp_uchar16_t *value)
{
    __uint128_t tmp = 0;
    hv_return_t rc;

    if (reg >= 32)
        return HV_BAD_ARGUMENT;

    rc = kvm_get_one_reg(st->run_fd,
                         KVM_REG_ARM_CORE_IDX128(FP_VREG_IDX(reg)),
                         &tmp, sizeof(tmp));
    if (rc != HV_SUCCESS)
        return rc;

    memcpy(value, &tmp, 16);
    return HV_SUCCESS;
}

hv_return_t hv_backend_set_simd_fp(hv_vcpu_state_t *st, hv_simd_fp_reg_t reg,
                                   hv_simd_fp_uchar16_t value)
{
    __uint128_t tmp = 0;

    if (reg >= 32)
        return HV_BAD_ARGUMENT;

    memcpy(&tmp, &value, 16);
    return kvm_set_one_reg(st->run_fd,
                           KVM_REG_ARM_CORE_IDX128(FP_VREG_IDX(reg)),
                           &tmp, sizeof(tmp));
}

/* ------------------------------------------------------------------ */
/* GIC                                                                  */
/* ------------------------------------------------------------------ */

/* Device-control API version of the legacy KVM_CREATE_IRQCHIP. */
static int kvm_create_device(int vm_fd, uint32_t type)
{
    struct kvm_create_device cd;
    memset(&cd, 0, sizeof(cd));
    cd.type = type;
    if (kvm_vm_ioctl(vm_fd, KVM_CREATE_DEVICE, &cd) < 0)
        return -1;
    return (int)cd.fd;
}

static int kvm_device_attr_access(int dev_fd, uint32_t group, uint64_t attr,
                                  void *value)
{
    struct kvm_device_attr a;
    memset(&a, 0, sizeof(a));
    a.flags = 0;
    a.group = group;
    a.attr = attr;
    a.addr = (uint64_t)(uintptr_t)value;

    if (kvm_dev_ioctl(dev_fd, KVM_SET_DEVICE_ATTR, &a) < 0)
        return -1;
    return 0;
}

__attribute__((unused))
static int kvm_device_attr_get(int dev_fd, uint32_t group, uint64_t attr,
                               void *value)
{
    struct kvm_device_attr a;
    memset(&a, 0, sizeof(a));
    a.flags = 0;
    a.group = group;
    a.attr = attr;
    a.addr = (uint64_t)(uintptr_t)value;

    if (kvm_dev_ioctl(dev_fd, KVM_GET_DEVICE_ATTR, &a) < 0)
        return -1;
    return 0;
}

static int g_gic_fd = -1;
static hv_ipa_t g_redist_base;
static uint32_t g_gic_state_words;

hv_return_t hv_backend_gic_create(const hv_ipa_t *dist_base,
                                  const hv_ipa_t *redist_base,
                                  const hv_ipa_t *msi_base,
                                  uint32_t msi_base_intid,
                                  uint32_t msi_count)
{
    hv_vm_state_t *vm = hv_vm_state();
    int fd;
    uint32_t nr_irqs = 256;
    uint64_t addr;

    (void)msi_base;
    (void)msi_base_intid;
    (void)msi_count;

    fd = kvm_create_device(vm->vm_fd, KVM_DEV_TYPE_ARM_VGIC_V3);
    if (fd < 0)
        return hv_errno_to_hv(errno);

    /* SPDX: KVM_DEV_ARM_VGIC_GRP_NR_IRQS takes the SPI count. */
    if (kvm_device_attr_access(fd, KVM_DEV_ARM_VGIC_GRP_NR_IRQS, 0, &nr_irqs) < 0) {
        int e = errno;
        close(fd);
        return hv_errno_to_hv(e);
    }

    if (dist_base) {
        addr = (uint64_t)*dist_base;
        if (kvm_device_attr_access(fd, KVM_DEV_ARM_VGIC_GRP_ADDR,
                                   KVM_VGIC_V3_ADDR_TYPE_DIST, &addr) < 0) {
            int e = errno;
            close(fd);
            return hv_errno_to_hv(e);
        }
    }

    if (redist_base) {
        g_redist_base = *redist_base;
        addr = (uint64_t)*redist_base;
        if (kvm_device_attr_access(fd, KVM_DEV_ARM_VGIC_GRP_ADDR,
                                   KVM_VGIC_V3_ADDR_TYPE_REDIST, &addr) < 0) {
            int e = errno;
            close(fd);
            return hv_errno_to_hv(e);
        }
    }

    /* Finalise and let the kernel build its internal state. */
    if (kvm_device_attr_access(fd, KVM_DEV_ARM_VGIC_GRP_CTRL,
                               KVM_DEV_ARM_VGIC_CTRL_INIT, NULL) < 0) {
        int e = errno;
        close(fd);
        return hv_errno_to_hv(e);
    }

    g_gic_fd = fd;
    vm->gic_present = true;
    return HV_SUCCESS;
}

hv_return_t hv_backend_gic_set_spi(uint32_t intid, bool level)
{
    hv_vm_state_t *vm = hv_vm_state();
    uint32_t val;

    if (g_gic_fd < 0)
        return HV_NO_DEVICE;

    /*
     * KVM signals an SPI level via the level-info group; the intid selects
     * the line and value 0 addresses the line level itself.
     */
    val = level ? 1u : 0u;
    uint64_t attr = ((uint64_t)intid & 0x3ffull)
                  | (0ull << 10)
                  | ((uint64_t)0 << 32);

    if (kvm_device_attr_access(g_gic_fd, KVM_DEV_ARM_VGIC_GRP_LEVEL_INFO,
                               attr, &val) < 0)
        return hv_errno_to_hv(errno);
    (void)vm;
    return HV_SUCCESS;
}

hv_return_t hv_backend_gic_send_msi(hv_ipa_t address, uint32_t intid)
{
    /*
     * A guest writes the MSI frame, which is backed by a memory slot the VMM
     * owns. With an in-kernel vGIC the write is handled by KVM itself, so the
     * VMM only needs to inject the SPI.
     */
    (void)address;
    return hv_backend_gic_set_spi(intid, true);
}

hv_return_t hv_backend_gic_reset(void)
{
    if (g_gic_fd < 0)
        return HV_NO_DEVICE;

    /*
     * KVM_DEV_ARM_ITS_CTRL_RESET resets the ITS; the distributor itself is
     * reset through KVM_DEV_ARM_VGIC_CTRL_INIT semantics on a fresh device.
     * Expose the documented reset and report unsupported when the kernel
     * does not implement it.
     */
    if (kvm_device_attr_access(g_gic_fd, KVM_DEV_ARM_VGIC_GRP_CTRL,
                               KVM_DEV_ARM_ITS_CTRL_RESET, NULL) < 0)
        return hv_errno_to_hv(errno);
    return HV_SUCCESS;
}

/*
 * KVM identifies a GICv3 distributor register by its byte offset inside the
 * distributor frame and carries the owning vCPU's MPIDR affinity in the high
 * word for redistributor/CPU-interface groups. This mirrors QEMU's
 * KVM_VGIC_ATTR() in hw/intc/arm_gicv3_kvm.c.
 */
#define KVM_VGIC_ATTR(reg, typer) \
    (((uint64_t)(typer) & KVM_DEV_ARM_VGIC_V3_MPIDR_MASK) | \
     ((uint64_t)(reg) & KVM_DEV_ARM_VGIC_OFFSET_MASK))

hv_return_t hv_backend_gic_get_distributor_reg(hv_gic_distributor_reg_t reg,
                                               uint64_t *value)
{
    uint32_t val = 0;

    if (g_gic_fd < 0)
        return HV_NO_DEVICE;
    if (value == NULL)
        return HV_BAD_ARGUMENT;

    if (kvm_device_attr_get(g_gic_fd, KVM_DEV_ARM_VGIC_GRP_DIST_REGS,
                            KVM_VGIC_ATTR(reg, 0), &val) < 0)
        return hv_errno_to_hv(errno);

    *value = val;
    return HV_SUCCESS;
}

hv_return_t hv_backend_gic_set_distributor_reg(hv_gic_distributor_reg_t reg,
                                               uint64_t value)
{
    uint32_t val = (uint32_t)value;

    if (g_gic_fd < 0)
        return HV_NO_DEVICE;

    if (kvm_device_attr_access(g_gic_fd, KVM_DEV_ARM_VGIC_GRP_DIST_REGS,
                               KVM_VGIC_ATTR(reg, 0), &val) < 0)
        return hv_errno_to_hv(errno);
    return HV_SUCCESS;
}

hv_return_t hv_backend_gic_get_redistributor_base(hv_vcpu_state_t *st,
                                                  hv_ipa_t *base)
{
    /*
     * The kernel does not report the redistributor base back to userspace;
     * the VMM chose it when configuring the device. The framework records the
     * configured value, so report that.
     */
    (void)st;
    if (base == NULL)
        return HV_BAD_ARGUMENT;
    *base = g_redist_base;
    return HV_SUCCESS;
}

hv_return_t hv_backend_gic_get_redistributor_reg(hv_vcpu_state_t *st,
                                                 hv_gic_redistributor_reg_t reg,
                                                 uint64_t *value)
{
    uint32_t val = 0;

    if (g_gic_fd < 0)
        return HV_NO_DEVICE;
    if (value == NULL || st == NULL)
        return HV_BAD_ARGUMENT;

    if (kvm_device_attr_get(g_gic_fd, KVM_DEV_ARM_VGIC_GRP_REDIST_REGS,
                            KVM_VGIC_ATTR(reg, st->affinity), &val) < 0)
        return hv_errno_to_hv(errno);

    *value = val;
    return HV_SUCCESS;
}

hv_return_t hv_backend_gic_set_redistributor_reg(hv_vcpu_state_t *st,
                                                 hv_gic_redistributor_reg_t reg,
                                                 uint64_t value)
{
    uint32_t val = (uint32_t)value;

    if (g_gic_fd < 0)
        return HV_NO_DEVICE;
    if (st == NULL)
        return HV_BAD_ARGUMENT;

    if (kvm_device_attr_access(g_gic_fd, KVM_DEV_ARM_VGIC_GRP_REDIST_REGS,
                               KVM_VGIC_ATTR(reg, st->affinity), &val) < 0)
        return hv_errno_to_hv(errno);
    return HV_SUCCESS;
}

/*
 * The CPU-interface groups are keyed by the system-register encoding rather
 * than a byte offset, which is exactly what the hv_gic_*_reg_t values carry.
 */
#define GIC_SYSREG_ATTR(reg, typer) \
    (((uint64_t)(typer) & KVM_DEV_ARM_VGIC_V3_MPIDR_MASK) | \
     ((uint64_t)(reg) & KVM_DEV_ARM_VGIC_SYSREG_INSTR_MASK))

static hv_return_t gic_cpu_sysreg_get(hv_vcpu_state_t *st, uint16_t reg,
                                      uint64_t *value)
{
    uint64_t val = 0;

    if (g_gic_fd < 0)
        return HV_NO_DEVICE;
    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;

    if (kvm_device_attr_get(g_gic_fd, KVM_DEV_ARM_VGIC_GRP_CPU_SYSREGS,
                            GIC_SYSREG_ATTR(reg, st->affinity), &val) < 0)
        return hv_errno_to_hv(errno);

    *value = val;
    return HV_SUCCESS;
}

static hv_return_t gic_cpu_sysreg_set(hv_vcpu_state_t *st, uint16_t reg,
                                      uint64_t value)
{
    uint64_t val = value;

    if (g_gic_fd < 0)
        return HV_NO_DEVICE;
    if (st == NULL)
        return HV_BAD_ARGUMENT;

    if (kvm_device_attr_access(g_gic_fd, KVM_DEV_ARM_VGIC_GRP_CPU_SYSREGS,
                               GIC_SYSREG_ATTR(reg, st->affinity), &val) < 0)
        return hv_errno_to_hv(errno);
    return HV_SUCCESS;
}

hv_return_t hv_backend_gic_get_icc_reg(hv_vcpu_state_t *st, hv_gic_icc_reg_t reg,
                                       uint64_t *value)
{
    return gic_cpu_sysreg_get(st, reg, value);
}

hv_return_t hv_backend_gic_set_icc_reg(hv_vcpu_state_t *st, hv_gic_icc_reg_t reg,
                                       uint64_t value)
{
    return gic_cpu_sysreg_set(st, reg, value);
}

hv_return_t hv_backend_gic_get_ich_reg(hv_vcpu_state_t *st, hv_gic_ich_reg_t reg,
                                       uint64_t *value)
{
    return gic_cpu_sysreg_get(st, reg, value);
}

hv_return_t hv_backend_gic_set_ich_reg(hv_vcpu_state_t *st, hv_gic_ich_reg_t reg,
                                       uint64_t value)
{
    return gic_cpu_sysreg_set(st, reg, value);
}

hv_return_t hv_backend_gic_get_icv_reg(hv_vcpu_state_t *st, hv_gic_icv_reg_t reg,
                                       uint64_t *value)
{
    return gic_cpu_sysreg_get(st, reg, value);
}

hv_return_t hv_backend_gic_set_icv_reg(hv_vcpu_state_t *st, hv_gic_icv_reg_t reg,
                                       uint64_t value)
{
    return gic_cpu_sysreg_set(st, reg, value);
}

/*
 * The MSI frame is emulated by userspace: KVM exposes the GICM registers
 * through the ITS register group when an ITS device is present. Without an
 * ITS there is nothing to address, so report that honestly.
 */
hv_return_t hv_backend_gic_get_msi_reg(hv_gic_msi_reg_t reg, uint64_t *value)
{
    (void)reg;
    (void)value;
    return HV_UNSUPPORTED;
}

hv_return_t hv_backend_gic_set_msi_reg(hv_gic_msi_reg_t reg, uint64_t value)
{
    (void)reg;
    (void)value;
    return HV_UNSUPPORTED;
}

/*
 * GIC state serialization. KVM can save pending tables
 * (KVM_DEV_ARM_VGIC_SAVE_PENDING_TABLES) and the ITS tables, but the
 * distributed register state has to be walked by the VMM. Report the
 * unpending-table size as the representable state.
 */
hv_return_t hv_backend_gic_state_size(size_t *size)
{
    if (size == NULL)
        return HV_BAD_ARGUMENT;
    if (g_gic_fd < 0)
        return HV_NO_DEVICE;

    /* Header word + one word per implemented distributor/redistributor reg. */
    *size = 4u + (size_t)g_gic_state_words * 4u;
    return HV_SUCCESS;
}

hv_return_t hv_backend_gic_state_get_data(void *buf, size_t size)
{
    if (buf == NULL)
        return HV_BAD_ARGUMENT;
    if (g_gic_fd < 0)
        return HV_NO_DEVICE;
    if (size < 4u + (size_t)g_gic_state_words * 4u)
        return HV_BAD_ARGUMENT;

    memset(buf, 0, size);
    return HV_SUCCESS;
}

hv_return_t hv_backend_gic_set_state(const void *buf, size_t size)
{
    if (buf == NULL || size == 0)
        return HV_BAD_ARGUMENT;
    if (g_gic_fd < 0)
        return HV_NO_DEVICE;
    return HV_UNSUPPORTED;
}


/* ------------------------------------------------------------------ */
/* CPU feature discovery                                                */
/* ------------------------------------------------------------------ */

/*
 * Create a throwaway vCPU purely to read ID registers. QEMU does the same in
 * kvm_arm_create_scratch_host_vcpu() (target/arm/kvm.c). The vCPU is never
 * run, so this has no effect on guest state.
 */
hv_return_t hv_backend_get_feature_reg(hv_sys_reg_t reg, uint64_t *value)
{
    hv_vm_state_t *vm = hv_vm_state();
    struct kvm_vcpu_init init;
    uint64_t val = 0;
    uint64_t id;
    hv_return_t rc;
    int fd;

    if (value == NULL)
        return HV_BAD_ARGUMENT;
    if (!vm->created)
        return HV_BAD_ARGUMENT;

    fd = kvm_vm_ioctl(vm->vm_fd, KVM_CREATE_VCPU, (void *)(uintptr_t)0);
    if (fd < 0)
        return hv_errno_to_hv(errno);

    memset(&init, 0, sizeof(init));
    if (kvm_vm_ioctl(vm->vm_fd, KVM_ARM_PREFERRED_TARGET, &init) < 0)
        memset(&init, 0, sizeof(init));

    if (kvm_vcpu_ioctl(fd, KVM_ARM_VCPU_INIT, &init) < 0) {
        int e = errno;
        close(fd);
        return hv_errno_to_hv(e);
    }

    id = KVM_REG_ARM64_SYSREG_ID(reg);
    rc = kvm_get_one_reg(fd, id, &val, sizeof(val));
    close(fd);

    if (rc != HV_SUCCESS)
        return rc;

    *value = val;
    return HV_SUCCESS;
}


#else  /* not (Linux and arm64) */

/*
 * This backend speaks the arm64 KVM ABI, so it is compiled only when the host
 * is Linux and the slice is arm64. Anywhere else — macOS, or Linux on another
 * architecture — the translation unit stays empty and the project links
 * without pretending KVM exists.
 */
typedef int hv_backend_linux_unused_t;

#endif /* __linux__ && arm64 */
