#if defined(__x86_64__)

/*
 * hv_x86_core.c — backend-independent implementation of the x86_64
 *                 Hypervisor.framework API surface.
 *
 * Validates arguments, enforces lifecycle and thread-affinity rules, and
 * delegates the platform work to the selected backend.  The public contract
 * followed here is the one declared by Apple's x86_64 Hypervisor.framework
 * headers (hv.h, hv_vmx.h, hv_vm_allocate.h).
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#include "hv_x86_internal.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <sys/mman.h>

/* ------------------------------------------------------------------ */
/* process-wide state                                                   */
/* ------------------------------------------------------------------ */

static hv_x86_vm_t g_vm;
static pthread_once_t g_vm_once = PTHREAD_ONCE_INIT;

static void vm_state_init(void)
{
    memset(&g_vm, 0, sizeof(g_vm));
    pthread_mutex_init(&g_vm.lock, NULL);
    g_vm.kvm_fd = -1;
    g_vm.vm_fd = -1;
}

hv_x86_vm_t *hv_x86_vm_state(void)
{
    pthread_once(&g_vm_once, vm_state_init);
    return &g_vm;
}

/* ------------------------------------------------------------------ */
/* vCPU registry                                                        */
/* ------------------------------------------------------------------ */

static pthread_mutex_t g_vcpu_lock = PTHREAD_MUTEX_INITIALIZER;
static hv_x86_vcpu_t *g_vcpus[HV_X86_MAX_VCPUS];
static uint32_t g_vcpu_count;

hv_return_t hv_x86_vcpu_register(hv_x86_vcpu_t *st)
{
    hv_return_t rc = HV_NO_RESOURCES;

    pthread_mutex_lock(&g_vcpu_lock);
    for (uint32_t i = 0; i < HV_X86_MAX_VCPUS; i++) {
        if (g_vcpus[i] == NULL) {
            st->id = i;
            g_vcpus[i] = st;
            g_vcpu_count++;
            rc = HV_SUCCESS;
            break;
        }
    }
    pthread_mutex_unlock(&g_vcpu_lock);
    return rc;
}

hv_return_t hv_x86_vcpu_unregister(hv_x86_vcpu_t *st)
{
    hv_return_t rc = HV_BAD_ARGUMENT;

    pthread_mutex_lock(&g_vcpu_lock);
    if (st != NULL && st->id < HV_X86_MAX_VCPUS && g_vcpus[st->id] == st) {
        g_vcpus[st->id] = NULL;
        if (g_vcpu_count > 0)
            g_vcpu_count--;
        rc = HV_SUCCESS;
    }
    pthread_mutex_unlock(&g_vcpu_lock);
    return rc;
}

hv_x86_vcpu_t *hv_x86_vcpu_lookup(hv_vcpuid_t vcpu)
{
    hv_x86_vcpu_t *st = NULL;

    pthread_mutex_lock(&g_vcpu_lock);
    if (vcpu < HV_X86_MAX_VCPUS)
        st = g_vcpus[vcpu];
    pthread_mutex_unlock(&g_vcpu_lock);
    return st;
}

hv_x86_vcpu_t *hv_x86_vcpu_first_live(void)
{
    hv_x86_vcpu_t *st = NULL;

    pthread_mutex_lock(&g_vcpu_lock);
    for (uint32_t i = 0; i < HV_X86_MAX_VCPUS; i++) {
        if (g_vcpus[i] != NULL) {
            st = g_vcpus[i];
            break;
        }
    }
    pthread_mutex_unlock(&g_vcpu_lock);
    return st;
}

void hv_x86_vcpu_for_each(void (*fn)(hv_x86_vcpu_t *, void *), void *arg)
{
    hv_x86_vcpu_t *snapshot[HV_X86_MAX_VCPUS];

    pthread_mutex_lock(&g_vcpu_lock);
    for (uint32_t i = 0; i < HV_X86_MAX_VCPUS; i++)
        snapshot[i] = g_vcpus[i];
    pthread_mutex_unlock(&g_vcpu_lock);

    for (uint32_t i = 0; i < HV_X86_MAX_VCPUS; i++) {
        if (snapshot[i] != NULL)
            fn(snapshot[i], arg);
    }
}

uint32_t hv_x86_vcpu_live_count(void)
{
    uint32_t n;

    pthread_mutex_lock(&g_vcpu_lock);
    n = g_vcpu_count;
    pthread_mutex_unlock(&g_vcpu_lock);
    return n;
}

/* ------------------------------------------------------------------ */
/* helpers                                                              */
/* ------------------------------------------------------------------ */

hv_return_t hv_x86_errno_to_hv(int err)
{
    switch (err) {
    case 0:          return HV_SUCCESS;
    case EINVAL:     return HV_BAD_ARGUMENT;
    case ENOENT:     return HV_NO_DEVICE;
    case ENODEV:     return HV_NO_DEVICE;
    case ENXIO:      return HV_NO_DEVICE;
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

uint32_t hv_x86_ar_pack(const hv_x86_segment_t *seg)
{
    uint32_t ar = 0;

    ar |= (uint32_t)(seg->type & 0xfu);
    ar |= (uint32_t)(seg->s & 1u) << 4;
    ar |= (uint32_t)(seg->dpl & 3u) << 5;
    ar |= (uint32_t)(seg->present & 1u) << 7;
    ar |= (uint32_t)(seg->avl & 1u) << 12;
    ar |= (uint32_t)(seg->l & 1u) << 13;
    ar |= (uint32_t)(seg->db & 1u) << 14;
    ar |= (uint32_t)(seg->g & 1u) << 15;
    ar |= (uint32_t)(seg->unusable & 1u) << 16;
    return ar;
}

void hv_x86_ar_unpack(uint32_t ar, hv_x86_segment_t *seg)
{
    seg->type = (uint8_t)(ar & 0xfu);
    seg->s = (uint8_t)((ar >> 4) & 1u);
    seg->dpl = (uint8_t)((ar >> 5) & 3u);
    seg->present = (uint8_t)((ar >> 7) & 1u);
    seg->avl = (uint8_t)((ar >> 12) & 1u);
    seg->l = (uint8_t)((ar >> 13) & 1u);
    seg->db = (uint8_t)((ar >> 14) & 1u);
    seg->g = (uint8_t)((ar >> 15) & 1u);
    seg->unusable = (uint8_t)((ar >> 16) & 1u);
}

static hv_x86_vcpu_t *vcpu_owned(hv_vcpuid_t vcpu)
{
    hv_x86_vcpu_t *st = hv_x86_vcpu_lookup(vcpu);

    if (st == NULL)
        return NULL;
    if (!pthread_equal(st->owner, pthread_self()))
        return NULL;
    return st;
}

static bool vm_is_created(void)
{
    return hv_x86_vm_state()->created;
}

static bool flags_are_valid(hv_memory_flags_t flags, bool require_nonzero)
{
    const hv_memory_flags_t known =
        HV_MEMORY_READ | HV_MEMORY_WRITE | HV_MEMORY_EXEC | HV_MEMORY_UEXEC |
        HV_MEMORY_MAXPROT | HV_MEMORY_MAXPROT_READ |
        HV_MEMORY_MAXPROT_WRITE | HV_MEMORY_MAXPROT_EXEC |
        HV_MEMORY_MAXPROT_UEXEC;

    if (flags & ~known)
        return false;
    if (require_nonzero &&
        (flags & (HV_MEMORY_READ | HV_MEMORY_WRITE | HV_MEMORY_EXEC |
                  HV_MEMORY_UEXEC)) == 0)
        return false;
    return true;
}

/* ------------------------------------------------------------------ */
/* capabilities and VM lifecycle                                        */
/* ------------------------------------------------------------------ */

hv_return_t hv_capability(hv_capability_t capability, uint64_t *value)
{
    if (value == NULL)
        return HV_BAD_ARGUMENT;

    switch (capability) {
    case HV_CAP_VCPUMAX:
        return hv_x86_backend_capability((uint32_t)capability, value);
    case HV_CAP_ADDRSPACEMAX:
        *value = 1;             /* only the default address space */
        return HV_SUCCESS;
    default:
        return HV_BAD_ARGUMENT;
    }
}

hv_return_t hv_vm_create(hv_vm_options_t flags)
{
    hv_x86_vm_t *vm = hv_x86_vm_state();
    const hv_vm_options_t known =
        HV_VM_SPECIFY_MITIGATIONS | HV_VM_MITIGATION_A_ENABLE |
        HV_VM_MITIGATION_B_ENABLE | HV_VM_MITIGATION_C_ENABLE |
        HV_VM_MITIGATION_D_ENABLE | HV_VM_MITIGATION_E_ENABLE |
        HV_VM_ACCEL_APIC;
    hv_return_t rc;

    if (flags & ~known)
        return HV_BAD_ARGUMENT;
    /*
     * Selecting Apple's mitigation set changes the guest's vulnerability
     * posture; KVM applies the host's own mitigations and cannot be asked to
     * emulate that set, so the request is refused instead of silently
     * ignored.  HV_VM_DEFAULT and HV_VM_ACCEL_APIC are accepted.
     */
    if (flags & (HV_VM_SPECIFY_MITIGATIONS | HV_VM_MITIGATION_A_ENABLE |
                 HV_VM_MITIGATION_B_ENABLE | HV_VM_MITIGATION_C_ENABLE |
                 HV_VM_MITIGATION_D_ENABLE | HV_VM_MITIGATION_E_ENABLE))
        return HV_UNSUPPORTED;

    pthread_mutex_lock(&vm->lock);
    if (vm->created) {
        pthread_mutex_unlock(&vm->lock);
        return HV_BUSY;
    }

    vm->next_kvm_vcpu_id = 0;
    vm->next_slot = 0;
    vm->tsc_sync_valid = false;
    memset(vm->slots, 0, sizeof(vm->slots));

    rc = hv_x86_backend_create_vm(vm, flags);
    if (rc == HV_SUCCESS)
        vm->created = true;
    pthread_mutex_unlock(&vm->lock);
    return rc;
}

hv_return_t hv_vm_destroy(void)
{
    hv_x86_vm_t *vm = hv_x86_vm_state();

    if (hv_x86_vcpu_live_count() != 0)
        return HV_BUSY;

    pthread_mutex_lock(&vm->lock);
    if (!vm->created) {
        pthread_mutex_unlock(&vm->lock);
        return HV_BAD_ARGUMENT;
    }
    hv_x86_backend_destroy_vm(vm);
    vm->created = false;
    vm->irqchip = false;
    vm->next_slot = 0;
    vm->tsc_sync_valid = false;
    memset(vm->slots, 0, sizeof(vm->slots));
    pthread_mutex_unlock(&vm->lock);
    return HV_SUCCESS;
}

hv_return_t hv_vm_map(hv_uvaddr_t uva, hv_gpaddr_t gpa, size_t size,
                      hv_memory_flags_t flags)
{
    if (!vm_is_created())
        return HV_BAD_ARGUMENT;
    if (uva == NULL || size == 0)
        return HV_BAD_ARGUMENT;
    if (!hv_x86_is_page_aligned((uint64_t)(uintptr_t)uva) ||
        !hv_x86_is_page_aligned(gpa) || !hv_x86_is_page_aligned(size))
        return HV_BAD_ARGUMENT;
    if (!flags_are_valid(flags, true))
        return HV_BAD_ARGUMENT;

    return hv_x86_backend_mem_map((void *)(uintptr_t)uva, gpa, size, flags);
}

hv_return_t hv_vm_unmap(hv_gpaddr_t gpa, size_t size)
{
    if (!vm_is_created())
        return HV_BAD_ARGUMENT;
    if (size == 0 || !hv_x86_is_page_aligned(gpa) ||
        !hv_x86_is_page_aligned(size))
        return HV_BAD_ARGUMENT;

    return hv_x86_backend_mem_unmap(gpa, size);
}

hv_return_t hv_vm_protect(hv_gpaddr_t gpa, size_t size,
                          hv_memory_flags_t flags)
{
    if (!vm_is_created())
        return HV_BAD_ARGUMENT;
    if (size == 0 || !hv_x86_is_page_aligned(gpa) ||
        !hv_x86_is_page_aligned(size))
        return HV_BAD_ARGUMENT;
    if (!flags_are_valid(flags, true))
        return HV_BAD_ARGUMENT;

    return hv_x86_backend_mem_protect(gpa, size, flags);
}

hv_return_t hv_vm_map_space(hv_vm_space_t asid, hv_uvaddr_t uva,
                            hv_gpaddr_t gpa, size_t size,
                            hv_memory_flags_t flags)
{
    if (asid != HV_VM_SPACE_DEFAULT)
        return HV_UNSUPPORTED;
    return hv_vm_map(uva, gpa, size, flags);
}

hv_return_t hv_vm_unmap_space(hv_vm_space_t asid, hv_gpaddr_t gpa, size_t size)
{
    if (asid != HV_VM_SPACE_DEFAULT)
        return HV_UNSUPPORTED;
    return hv_vm_unmap(gpa, size);
}

hv_return_t hv_vm_protect_space(hv_vm_space_t asid, hv_gpaddr_t gpa,
                                size_t size, hv_memory_flags_t flags)
{
    if (asid != HV_VM_SPACE_DEFAULT)
        return HV_UNSUPPORTED;
    return hv_vm_protect(gpa, size, flags);
}

hv_return_t hv_vm_space_create(hv_vm_space_t *asid)
{
    if (asid == NULL)
        return HV_BAD_ARGUMENT;
    /* KVM exposes a single guest physical address space per VM. */
    return HV_UNSUPPORTED;
}

hv_return_t hv_vm_space_destroy(hv_vm_space_t asid)
{
    if (asid == HV_VM_SPACE_DEFAULT)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

typedef struct tsc_sync_ctx {
    uint64_t target;
    hv_return_t first_error;
} tsc_sync_ctx_t;

static void tsc_sync_one(hv_x86_vcpu_t *st, void *arg)
{
    tsc_sync_ctx_t *ctx = arg;

    if (ctx->first_error != HV_SUCCESS)
        return;
    if (!st->created)
        return;
    ctx->first_error = hv_x86_backend_vcpu_set_tsc(st, ctx->target);
}

hv_return_t hv_vm_sync_tsc(uint64_t tsc)
{
    hv_x86_vm_t *vm = hv_x86_vm_state();
    tsc_sync_ctx_t ctx;

    if (!vm->created)
        return HV_BAD_ARGUMENT;

    ctx.target = tsc;
    ctx.first_error = HV_SUCCESS;
    hv_x86_vcpu_for_each(tsc_sync_one, &ctx);

    vm->tsc_sync_target = tsc;
    vm->tsc_sync_host = hv_tsc_clock();
    vm->tsc_sync_valid = true;
    return ctx.first_error;
}

hv_return_t hv_vm_add_pio_notifier(uint16_t addr, size_t size, uint32_t value,
                                   mach_port_t mach_port,
                                   hv_ion_flags_t flags)
{
    (void)addr;
    (void)value;
    (void)mach_port;

    if (!vm_is_created())
        return HV_BAD_ARGUMENT;
    if (size != 1 && size != 2 && size != 4)
        return HV_BAD_ARGUMENT;
    if (flags & ~(HV_ION_ANY_VALUE | HV_ION_ANY_SIZE | HV_ION_EXIT_FULL))
        return HV_BAD_ARGUMENT;

    /*
     * A notifier is delivered as a Mach message from the hypervisor.  KVM
     * exits port I/O to userspace directly and has no kernel-side notifier
     * queue, so this backend cannot provide the Mach IPC path.
     */
    return HV_UNSUPPORTED;
}

hv_return_t hv_vm_remove_pio_notifier(uint16_t addr, size_t size,
                                      uint32_t value, mach_port_t mach_port,
                                      hv_ion_flags_t flags)
{
    (void)addr;
    (void)value;
    (void)mach_port;
    (void)flags;

    if (!vm_is_created())
        return HV_BAD_ARGUMENT;
    if (size != 1 && size != 2 && size != 4)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

/* ------------------------------------------------------------------ */
/* guest memory allocation                                              */
/* ------------------------------------------------------------------ */

hv_return_t hv_vm_allocate(void **uvap, size_t size, hv_allocate_flags_t flags)
{
    void *p;

    if (uvap == NULL || size == 0)
        return HV_BAD_ARGUMENT;
    if (flags != HV_ALLOCATE_DEFAULT)
        return HV_BAD_ARGUMENT;
    if (!hv_x86_is_page_aligned(size))
        return HV_BAD_ARGUMENT;

    p = mmap(NULL, size, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED)
        return hv_x86_errno_to_hv(errno);

    *uvap = p;
    return HV_SUCCESS;
}

hv_return_t hv_vm_deallocate(void *uva, size_t size)
{
    if (uva == NULL || size == 0 || !hv_x86_is_page_aligned(size))
        return HV_BAD_ARGUMENT;
    if (munmap(uva, size) < 0)
        return hv_x86_errno_to_hv(errno);
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* vCPU lifecycle                                                       */
/* ------------------------------------------------------------------ */

hv_return_t hv_vcpu_create(hv_vcpuid_t *vcpu, hv_vcpu_options_t flags)
{
    hv_x86_vm_t *vm = hv_x86_vm_state();
    hv_x86_vcpu_t *st;
    hv_return_t rc;
    uint32_t kvm_id;
    const hv_vcpu_options_t known =
        HV_VCPU_ACCEL_RDPMC | HV_VCPU_TSC_RELATIVE;

    if (vcpu == NULL)
        return HV_BAD_ARGUMENT;
    if (flags & ~known)
        return HV_BAD_ARGUMENT;
    if (!vm->created)
        return HV_BAD_ARGUMENT;

    st = calloc(1, sizeof(*st));
    if (st == NULL)
        return HV_NO_RESOURCES;

    st->run_fd = -1;
    st->owner = pthread_self();

    pthread_mutex_lock(&vm->lock);
    kvm_id = vm->next_kvm_vcpu_id++;
    pthread_mutex_unlock(&vm->lock);
    if (kvm_id >= vm->max_vcpus) {
        free(st);
        return HV_NO_RESOURCES;
    }
    st->kvm_id = kvm_id;

    rc = hv_x86_vcpu_register(st);
    if (rc != HV_SUCCESS) {
        free(st);
        return rc;
    }

    rc = hv_x86_backend_vcpu_create(st, kvm_id);
    if (rc != HV_SUCCESS) {
        hv_x86_vcpu_unregister(st);
        free(st);
        return rc;
    }

    if (flags & HV_VCPU_TSC_RELATIVE) {
        st->tsc_shadow_offset = 0;
        st->tsc_shadow_offset_valid = true;
        (void)hv_x86_backend_vcpu_set_tsc_relative(st, 0);
    }

    *vcpu = st->id;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_destroy(hv_vcpuid_t vcpu)
{
    hv_x86_vcpu_t *st = hv_x86_vcpu_lookup(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (!pthread_equal(st->owner, pthread_self()))
        return HV_BAD_ARGUMENT;
    if (atomic_load(&st->in_run))
        return HV_BUSY;

    hv_x86_backend_vcpu_destroy(st);
    hv_x86_vcpu_unregister(st);
    free(st);
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_set_space(hv_vcpuid_t vcpu, hv_vm_space_t asid)
{
    if (vcpu_owned(vcpu) == NULL)
        return HV_BAD_ARGUMENT;
    if (asid == HV_VM_SPACE_DEFAULT)
        return HV_SUCCESS;
    return HV_UNSUPPORTED;
}

/* ------------------------------------------------------------------ */
/* vCPU registers                                                       */
/* ------------------------------------------------------------------ */

static hv_x86_segment_t *reg_segment(hv_x86_vcpu_t *st, hv_x86_reg_t reg)
{
    switch (reg) {
    case HV_X86_CS: return &st->seg[HV_X86_SEG_CS];
    case HV_X86_SS: return &st->seg[HV_X86_SEG_SS];
    case HV_X86_DS: return &st->seg[HV_X86_SEG_DS];
    case HV_X86_ES: return &st->seg[HV_X86_SEG_ES];
    case HV_X86_FS: return &st->seg[HV_X86_SEG_FS];
    case HV_X86_GS: return &st->seg[HV_X86_SEG_GS];
    case HV_X86_LDTR: return &st->seg[HV_X86_SEG_LDTR];
    case HV_X86_TR: return &st->seg[HV_X86_SEG_TR];
    default: return NULL;
    }
}

static bool read_register_cached(hv_x86_vcpu_t *st, hv_x86_reg_t reg,
                                 uint64_t *value)
{
    hv_x86_segment_t *seg;

    if (reg <= HV_X86_R15) {
        *value = st->gpr[reg];
        return true;
    }

    seg = reg_segment(st, reg);
    if (seg != NULL) {
        *value = seg->selector;
        return true;
    }

    switch (reg) {
    case HV_X86_IDT_BASE:  *value = st->idt_base; return true;
    case HV_X86_IDT_LIMIT: *value = st->idt_limit; return true;
    case HV_X86_GDT_BASE:  *value = st->gdt_base; return true;
    case HV_X86_GDT_LIMIT: *value = st->gdt_limit; return true;
    case HV_X86_LDT_BASE:  *value = st->seg[HV_X86_SEG_LDTR].base; return true;
    case HV_X86_LDT_LIMIT: *value = st->seg[HV_X86_SEG_LDTR].limit; return true;
    case HV_X86_LDT_AR:
        *value = hv_x86_ar_pack(&st->seg[HV_X86_SEG_LDTR]);
        return true;
    case HV_X86_TSS_BASE:  *value = st->seg[HV_X86_SEG_TR].base; return true;
    case HV_X86_TSS_LIMIT: *value = st->seg[HV_X86_SEG_TR].limit; return true;
    case HV_X86_TSS_AR:
        *value = hv_x86_ar_pack(&st->seg[HV_X86_SEG_TR]);
        return true;
    case HV_X86_CR0: *value = st->cr[0]; return true;
    case HV_X86_CR1: *value = st->cr[1]; return true;
    case HV_X86_CR2: *value = st->cr[2]; return true;
    case HV_X86_CR3: *value = st->cr[3]; return true;
    case HV_X86_CR4: *value = st->cr[4]; return true;
    case HV_X86_DR0: *value = st->dr[0]; return true;
    case HV_X86_DR1: *value = st->dr[1]; return true;
    case HV_X86_DR2: *value = st->dr[2]; return true;
    case HV_X86_DR3: *value = st->dr[3]; return true;
    case HV_X86_DR4: *value = st->dr6; return true;
    case HV_X86_DR5: *value = st->dr7; return true;
    case HV_X86_DR6: *value = st->dr6; return true;
    case HV_X86_DR7: *value = st->dr7; return true;
    case HV_X86_TPR: *value = st->cr8_tpr; return true;
    case HV_X86_XCR0: *value = st->xcr0; return true;
    default: return false;
    }
}

static bool write_register_cached(hv_x86_vcpu_t *st, hv_x86_reg_t reg,
                                  uint64_t value)
{
    hv_x86_segment_t *seg;

    if (reg <= HV_X86_R15) {
        st->gpr[reg] = value;
        return true;
    }

    seg = reg_segment(st, reg);
    if (seg != NULL) {
        seg->selector = (uint16_t)value;
        return true;
    }

    switch (reg) {
    case HV_X86_IDT_BASE:  st->idt_base = value; return true;
    case HV_X86_IDT_LIMIT: st->idt_limit = (uint32_t)value; return true;
    case HV_X86_GDT_BASE:  st->gdt_base = value; return true;
    case HV_X86_GDT_LIMIT: st->gdt_limit = (uint32_t)value; return true;
    case HV_X86_LDT_BASE:  st->seg[HV_X86_SEG_LDTR].base = value; return true;
    case HV_X86_LDT_LIMIT:
        st->seg[HV_X86_SEG_LDTR].limit = (uint32_t)value;
        return true;
    case HV_X86_LDT_AR: {
        uint32_t ar = (uint32_t)value;
        uint16_t selector = st->seg[HV_X86_SEG_LDTR].selector;
        uint64_t base = st->seg[HV_X86_SEG_LDTR].base;
        uint32_t limit = st->seg[HV_X86_SEG_LDTR].limit;
        hv_x86_ar_unpack(ar, &st->seg[HV_X86_SEG_LDTR]);
        st->seg[HV_X86_SEG_LDTR].selector = selector;
        st->seg[HV_X86_SEG_LDTR].base = base;
        st->seg[HV_X86_SEG_LDTR].limit = limit;
        return true;
    }
    case HV_X86_TSS_BASE:  st->seg[HV_X86_SEG_TR].base = value; return true;
    case HV_X86_TSS_LIMIT:
        st->seg[HV_X86_SEG_TR].limit = (uint32_t)value;
        return true;
    case HV_X86_TSS_AR: {
        uint32_t ar = (uint32_t)value;
        uint16_t selector = st->seg[HV_X86_SEG_TR].selector;
        uint64_t base = st->seg[HV_X86_SEG_TR].base;
        uint32_t limit = st->seg[HV_X86_SEG_TR].limit;
        hv_x86_ar_unpack(ar, &st->seg[HV_X86_SEG_TR]);
        st->seg[HV_X86_SEG_TR].selector = selector;
        st->seg[HV_X86_SEG_TR].base = base;
        st->seg[HV_X86_SEG_TR].limit = limit;
        return true;
    }
    case HV_X86_CR0: st->cr[0] = value; return true;
    case HV_X86_CR1: st->cr[1] = value; return true;
    case HV_X86_CR2: st->cr[2] = value; return true;
    case HV_X86_CR3: st->cr[3] = value; return true;
    case HV_X86_CR4: st->cr[4] = value; return true;
    case HV_X86_DR0: st->dr[0] = value; return true;
    case HV_X86_DR1: st->dr[1] = value; return true;
    case HV_X86_DR2: st->dr[2] = value; return true;
    case HV_X86_DR3: st->dr[3] = value; return true;
    case HV_X86_DR4: st->dr6 = value; return true;
    case HV_X86_DR5: st->dr7 = value; return true;
    case HV_X86_DR6: st->dr6 = value; return true;
    case HV_X86_DR7: st->dr7 = value; return true;
    case HV_X86_TPR: st->cr8_tpr = value; return true;
    case HV_X86_XCR0: st->xcr0 = value; return true;
    default: return false;
    }
}

hv_return_t hv_vcpu_read_register(hv_vcpuid_t vcpu, hv_x86_reg_t reg,
                                  uint64_t *value)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);
    uint64_t v = 0;

    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    if (reg < 0 || reg >= HV_X86_REGISTERS_MAX)
        return HV_BAD_ARGUMENT;
    if (!read_register_cached(st, reg, &v))
        return HV_BAD_ARGUMENT;

    *value = v;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_write_register(hv_vcpuid_t vcpu, hv_x86_reg_t reg,
                                   uint64_t value)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (reg < 0 || reg >= HV_X86_REGISTERS_MAX)
        return HV_BAD_ARGUMENT;
    if (!write_register_cached(st, reg, value))
        return HV_BAD_ARGUMENT;

    st->state_dirty = true;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* FP/SIMD state and MSRs                                               */
/* ------------------------------------------------------------------ */

hv_return_t hv_vcpu_read_fpstate(hv_vcpuid_t vcpu, void *buffer, size_t size)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || buffer == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vcpu_read_fpstate(st, buffer, size);
}

hv_return_t hv_vcpu_write_fpstate(hv_vcpuid_t vcpu, void *buffer, size_t size)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || buffer == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vcpu_write_fpstate(st, buffer, size);
}

hv_return_t hv_vcpu_enable_native_msr(hv_vcpuid_t vcpu, uint32_t msr,
                                      bool enable)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);
    bool readable = false, writable = false;
    hv_return_t rc;

    if (st == NULL)
        return HV_BAD_ARGUMENT;

    rc = hv_x86_backend_vcpu_msr_supported(st, msr, &readable, &writable);
    if (rc != HV_SUCCESS)
        return rc;

    if (!enable)
        return HV_SUCCESS;

    /*
     * KVM handles guest accesses to supported MSRs in the kernel, which is
     * the native-execution behaviour this call requests.  MSRs the backend
     * cannot read or write are reported as unsupported rather than accepted
     * silently.
     */
    if (!readable && !writable)
        return HV_UNSUPPORTED;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_enable_managed_msr(hv_vcpuid_t vcpu, uint32_t msr,
                                       bool enable)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    (void)msr;
    (void)enable;
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_set_msr_access(hv_vcpuid_t vcpu, uint32_t msr,
                                   hv_msr_flags_t flags)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    (void)msr;
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (flags & ~(hv_msr_flags_t)(HV_MSR_READ | HV_MSR_WRITE))
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_read_msr(hv_vcpuid_t vcpu, uint32_t msr, uint64_t *value)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vcpu_read_msr(st, msr, value);
}

hv_return_t hv_vcpu_write_msr(hv_vcpuid_t vcpu, uint32_t msr, uint64_t value)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vcpu_write_msr(st, msr, value);
}

/* ------------------------------------------------------------------ */
/* execution control                                                    */
/* ------------------------------------------------------------------ */

hv_return_t hv_vcpu_flush(hv_vcpuid_t vcpu)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    /* Deprecated in the public header: always HV_UNSUPPORTED. */
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_invalidate_tlb(hv_vcpuid_t vcpu)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vcpu_invalidate_tlb(st);
}

static hv_return_t run_owned_vcpu(hv_x86_vcpu_t *st)
{
    hv_return_t rc;

    atomic_store(&st->in_run, true);
    rc = hv_x86_backend_vcpu_run(st);
    atomic_store(&st->in_run, false);
    return rc;
}

hv_return_t hv_vcpu_run(hv_vcpuid_t vcpu)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return run_owned_vcpu(st);
}

hv_return_t hv_vcpu_run_until(hv_vcpuid_t vcpu, uint64_t deadline)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (deadline != HV_DEADLINE_FOREVER) {
        /*
         * A finite deadline is implemented with the VMX preemption timer.
         * KVM does not expose that timer to userspace, so report the
         * documented HV_UNSUPPORTED instead of blocking indefinitely.
         */
        return HV_UNSUPPORTED;
    }
    return run_owned_vcpu(st);
}

hv_return_t hv_vcpu_interrupt(hv_vcpuid_t *vcpus, unsigned int vcpu_count)
{
    if (vcpus == NULL && vcpu_count != 0)
        return HV_BAD_ARGUMENT;

    for (unsigned int i = 0; i < vcpu_count; i++) {
        hv_x86_vcpu_t *st = hv_x86_vcpu_lookup(vcpus[i]);
        if (st == NULL)
            return HV_BAD_ARGUMENT;
        (void)hv_x86_backend_vcpu_kick(st);
    }
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_get_exec_time(hv_vcpuid_t vcpu, uint64_t *time)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || time == NULL)
        return HV_BAD_ARGUMENT;
    *time = st->exec_time_ns;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_get_idle_time(hv_vcpuid_t vcpu, uint64_t *time)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || time == NULL)
        return HV_BAD_ARGUMENT;
    *time = st->idle_time_ns;
    return HV_SUCCESS;
}

uint64_t hv_tsc_clock(void)
{
    /* Host timestamp counter: monotonic on x86_64 and at the TSC rate. */
    return __builtin_ia32_rdtsc();
}

hv_return_t hv_vcpu_set_tsc_relative(hv_vcpuid_t vcpu, int64_t offset)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    st->tsc_shadow_offset = (uint64_t)offset;
    st->tsc_shadow_offset_valid = true;
    return hv_x86_backend_vcpu_set_tsc_relative(st, offset);
}

hv_return_t hv_vcpu_vmx_status(hv_vcpuid_t vcpu, uint32_t *status)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || status == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vcpu_vmx_status(st, status);
}

/* ------------------------------------------------------------------ */
/* VMCS access                                                          */
/* ------------------------------------------------------------------ */

hv_return_t hv_vmx_vcpu_read_vmcs(hv_vcpuid_t vcpu, uint32_t field,
                                  uint64_t *value)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vmcs_read(st, field, value);
}

hv_return_t hv_vmx_vcpu_write_vmcs(hv_vcpuid_t vcpu, uint32_t field,
                                   uint64_t value)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vmcs_write(st, field, value);
}

hv_return_t hv_vmx_vcpu_get_cap_write_vmcs(hv_vcpuid_t vcpu, uint32_t field,
                                           uint64_t *allowed_0,
                                           uint64_t *allowed_1)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || allowed_0 == NULL || allowed_1 == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vmcs_cap_write(st, field, allowed_0, allowed_1);
}

hv_return_t hv_vmx_vcpu_read_shadow_vmcs(hv_vcpuid_t vcpu, uint32_t field,
                                         uint64_t *value)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    (void)field;
    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vmx_vcpu_write_shadow_vmcs(hv_vcpuid_t vcpu, uint32_t field,
                                          uint64_t value)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    (void)field;
    (void)value;
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vmx_vcpu_set_shadow_access(hv_vcpuid_t vcpu, uint32_t field,
                                          hv_shadow_flags_t flags)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    (void)field;
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (flags & ~(hv_shadow_flags_t)(HV_SHADOW_VMCS_READ |
                                     HV_SHADOW_VMCS_WRITE))
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vmx_read_capability(hv_vmx_capability_t field, uint64_t *value)
{
    if (value == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vmx_read_capability(field, value);
}

hv_return_t hv_vmx_get_msr_info(hv_vmx_msr_info_t field, uint64_t *value)
{
    if (value == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vmx_get_msr_info(field, value);
}

hv_return_t hv_vmx_vcpu_set_apic_address(hv_vcpuid_t vcpu, hv_gpaddr_t gpa)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (!hv_x86_is_page_aligned(gpa))
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vmx_set_apic_address(st, gpa);
}

hv_return_t hv_vmx_vcpu_set_apic_address_space(hv_vcpuid_t vcpu,
                                               hv_vm_space_t asid,
                                               hv_gpaddr_t gpa)
{
    if (asid != HV_VM_SPACE_DEFAULT)
        return HV_UNSUPPORTED;
    return hv_vmx_vcpu_set_apic_address(vcpu, gpa);
}

/* ------------------------------------------------------------------ */
/* interrupt controllers                                                */
/* ------------------------------------------------------------------ */

hv_return_t hv_vm_lapic_set_intr(hv_vcpuid_t vcpu, uint8_t vector,
                                 hv_apic_intr_trigger_t trig)
{
    hv_x86_vcpu_t *st = hv_x86_vcpu_lookup(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (trig > HV_APIC_LEVEL_TRIGGER)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_lapic_set_intr(st, vector, trig);
}

hv_return_t hv_vm_lapic_msi(uint64_t addr, uint64_t data)
{
    if (!vm_is_created())
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_lapic_msi(addr, data);
}

static bool intin_valid(int intin)
{
    return intin >= 0 && intin < 24;
}

hv_return_t hv_vm_ioapic_assert_irq(int intin)
{
    if (!vm_is_created() || !intin_valid(intin))
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_ioapic_assert_irq(intin, true);
}

hv_return_t hv_vm_ioapic_deassert_irq(int intin)
{
    if (!vm_is_created() || !intin_valid(intin))
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_ioapic_assert_irq(intin, false);
}

hv_return_t hv_vm_ioapic_pulse_irq(int intin)
{
    hv_return_t rc;

    if (!vm_is_created() || !intin_valid(intin))
        return HV_BAD_ARGUMENT;
    rc = hv_x86_backend_ioapic_assert_irq(intin, true);
    if (rc != HV_SUCCESS)
        return rc;
    return hv_x86_backend_ioapic_assert_irq(intin, false);
}

hv_return_t hv_vm_ioapic_read(hv_gpaddr_t gpa, uint32_t *datap)
{
    if (!vm_is_created() || datap == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_ioapic_read(gpa, datap);
}

hv_return_t hv_vm_ioapic_write(hv_gpaddr_t gpa, uint32_t data)
{
    if (!vm_is_created())
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_ioapic_write(gpa, data);
}

hv_return_t hv_vm_ioapic_get_state(hv_ioapic_state_ext_t *state)
{
    if (!vm_is_created() || state == NULL)
        return HV_BAD_ARGUMENT;
    if (state->version != HV_IOAPIC_STATE_EXT_VER)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_ioapic_get_state(state);
}

hv_return_t hv_vm_ioapic_put_state(const hv_ioapic_state_ext_t *state)
{
    if (!vm_is_created() || state == NULL)
        return HV_BAD_ARGUMENT;
    if (state->version != HV_IOAPIC_STATE_EXT_VER)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_ioapic_put_state(state);
}

hv_return_t hv_vm_send_ioapic_intr(uint64_t data)
{
    if (!vm_is_created())
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_send_ioapic_intr(data);
}

hv_return_t hv_vm_atpic_assert_irq(int irq)
{
    if (!vm_is_created() || irq < 0 || irq > 15)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_atpic_assert_irq(irq, true);
}

hv_return_t hv_vm_atpic_deassert_irq(int irq)
{
    if (!vm_is_created() || irq < 0 || irq > 15)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_atpic_assert_irq(irq, false);
}

hv_return_t hv_vm_atpic_port_read(int port, uint8_t *valuep)
{
    (void)port;
    if (!vm_is_created() || valuep == NULL)
        return HV_BAD_ARGUMENT;
    /* KVM's in-kernel PIC is not addressable through a userspace port API. */
    return HV_UNSUPPORTED;
}

hv_return_t hv_vm_atpic_port_write(int port, uint8_t value)
{
    (void)port;
    (void)value;
    if (!vm_is_created())
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vm_atpic_get_state(hv_atpic_state_ext_t *state, bool is_primary)
{
    (void)is_primary;
    if (!vm_is_created() || state == NULL)
        return HV_BAD_ARGUMENT;
    if (state->version != HV_ATPIC_STATE_EXT_VER)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vm_atpic_put_state(const hv_atpic_state_ext_t *state,
                                  bool is_primary)
{
    (void)is_primary;
    if (!vm_is_created() || state == NULL)
        return HV_BAD_ARGUMENT;
    if (state->version != HV_ATPIC_STATE_EXT_VER)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vm_set_apic_bus_freq(uint64_t freq)
{
    if (!vm_is_created())
        return HV_BAD_ARGUMENT;
    if (freq < 16000000ull || freq > 2000000000ull)
        return HV_BAD_ARGUMENT;
    if (hv_x86_vcpu_live_count() != 0)
        return HV_BUSY;
    /* KVM's in-kernel APIC timer runs at a fixed host-derived rate. */
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_inject_extint(hv_vcpuid_t vcpu)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vcpu_inject_extint(st);
}

hv_return_t hv_vcpu_apic_read(hv_vcpuid_t vcpu, uint32_t offset, uint32_t *data)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || data == NULL)
        return HV_BAD_ARGUMENT;
    if ((offset & 3u) != 0 || offset >= 0x400u)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vcpu_apic_read(st, offset, data);
}

hv_return_t hv_vcpu_apic_write(hv_vcpuid_t vcpu, uint32_t offset, uint32_t data,
                               bool *no_side_effect)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || no_side_effect == NULL)
        return HV_BAD_ARGUMENT;
    if ((offset & 3u) != 0 || offset >= 0x400u)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vcpu_apic_write(st, offset, data, no_side_effect);
}

hv_return_t hv_vcpu_apic_get_state(hv_vcpuid_t vcpu,
                                   hv_apic_state_ext_t *state)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || state == NULL)
        return HV_BAD_ARGUMENT;
    if (state->version != HV_APIC_STATE_EXT_VER)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vcpu_apic_get_state(st, state);
}

hv_return_t hv_vcpu_apic_put_state(hv_vcpuid_t vcpu,
                                   const hv_apic_state_ext_t *state)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || state == NULL)
        return HV_BAD_ARGUMENT;
    if (state->version != HV_APIC_STATE_EXT_VER)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vcpu_apic_put_state(st, state);
}

/* ------------------------------------------------------------------ */
/* extended exit information                                            */
/* ------------------------------------------------------------------ */

hv_return_t hv_vcpu_exit_info(hv_vcpuid_t vcpu, hv_vm_exitinfo_t *code)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL || code == NULL)
        return HV_BAD_ARGUMENT;
    return hv_x86_backend_vcpu_exit_info(st, code);
}

hv_return_t hv_vcpu_exit_init_ap(hv_vcpuid_t vcpu, bool *is_actv,
                                 unsigned count)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    (void)is_actv;
    (void)count;
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_exit_startup_ap(hv_vcpuid_t vcpu, bool *is_actv,
                                    unsigned count, uint64_t *ap_rip)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    (void)is_actv;
    (void)count;
    (void)ap_rip;
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_exit_ioapic_eoi(hv_vcpuid_t vcpu, uint8_t *vec)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    (void)vec;
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_exit_apic_access_read(hv_vcpuid_t vcpu, uint32_t *value)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    (void)value;
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_exit_inject_excp(hv_vcpuid_t vcpu, uint8_t *vec,
                                     bool *valid, uint32_t *code, bool *restart)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    (void)vec;
    (void)valid;
    (void)code;
    (void)restart;
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

/* ------------------------------------------------------------------ */
/* APIC load-store cache and controls                                   */
/* ------------------------------------------------------------------ */

hv_return_t hv_vcpu_apic_lsc_enter_r32(hv_vcpuid_t vcpu, bool is_load,
                                       uint64_t rip, unsigned ilen, uint16_t cs,
                                       hv_x86_reg_t reg, uint64_t *uva,
                                       unsigned count)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    (void)is_load;
    (void)rip;
    (void)ilen;
    (void)cs;
    (void)reg;
    (void)uva;
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (count > 2)
        return HV_BAD_ARGUMENT;
    if (count > 0 && uva == NULL)
        return HV_BAD_ARGUMENT;
    if (reg < 0 || reg >= HV_X86_REGISTERS_MAX)
        return HV_BAD_ARGUMENT;
    /*
     * The cache only accelerates APIC-access VM exits.  KVM services APIC
     * accesses in the kernel, so there are no such exits to accelerate and
     * recording the hint has no observable effect.
     */
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_apic_lsc_enter_imm32(hv_vcpuid_t vcpu, uint64_t rip,
                                         unsigned ilen, uint16_t cs,
                                         uint32_t imm32, uint64_t *uva,
                                         unsigned count)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    (void)rip;
    (void)ilen;
    (void)cs;
    (void)imm32;
    (void)uva;
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (count > 2)
        return HV_BAD_ARGUMENT;
    if (count > 0 && uva == NULL)
        return HV_BAD_ARGUMENT;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_apic_lsc_invalidate(hv_vcpuid_t vcpu)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_apic_ctrl(hv_vcpuid_t vcpu, hv_apic_ctrl_t ctrls)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);
    const hv_apic_ctrl_t known =
        HV_APIC_CTRL_EOI_ICR_TPR | HV_APIC_CTRL_GUEST_IDLE |
        HV_APIC_CTRL_NO_TIMER | HV_APIC_CTRL_IOAPIC_EOI;

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (ctrls & ~known)
        return HV_BAD_ARGUMENT;
    if (ctrls == HV_APIC_CTRL_DEFAULT)
        return HV_SUCCESS;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_apic_trigger_lvt(hv_vcpuid_t vcpu,
                                     hv_apic_lvt_flavor_t flavor)
{
    hv_x86_vcpu_t *st = vcpu_owned(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (flavor != HV_APIC_LVT_FLAVOR_TIMER)
        return HV_BAD_ARGUMENT;
    return HV_UNSUPPORTED;
}

#endif /* __x86_64__ */
