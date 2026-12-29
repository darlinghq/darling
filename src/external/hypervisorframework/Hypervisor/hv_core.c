#if defined(__aarch64__) || defined(__arm64__)

/*
 * hv_core.c — backend-independent implementation of the Hypervisor.framework
 *             arm64 API surface.
 *
 * Everything here enforces the Apple API contract (parameter validation,
 * lifecycle ordering, thread affinity) and delegates the actual work to the
 * selected backend.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#include "hv_internal.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/mman.h>

/* ------------------------------------------------------------------ */
/* process-wide state                                                   */
/* ------------------------------------------------------------------ */

static hv_vm_state_t g_vm;
static pthread_once_t g_vm_once = PTHREAD_ONCE_INIT;

static void vm_state_init(void)
{
    memset(&g_vm, 0, sizeof(g_vm));
    pthread_mutex_init(&g_vm.lock, NULL);
    g_vm.kvm_fd = -1;
    g_vm.vm_fd = -1;
    g_vm.ipa_size = 0;              /* let the backend pick */
    g_vm.granule = HV_IPA_GRANULE_4KB;
    g_vm.el2_enabled = false;
    g_vm.created = false;
    g_vm.next_slot = 0;
}

hv_vm_state_t *hv_vm_state(void)
{
    pthread_once(&g_vm_once, vm_state_init);
    return &g_vm;
}

/* ------------------------------------------------------------------ */
/* vCPU registry                                                        */
/* ------------------------------------------------------------------ */

static pthread_mutex_t g_vcpu_lock = PTHREAD_MUTEX_INITIALIZER;
static hv_vcpu_state_t *g_vcpus[HV_MAX_VCPUS];
static uint32_t g_vcpu_count;

static pthread_key_t g_vcpu_key;
static pthread_once_t g_vcpu_key_once = PTHREAD_ONCE_INIT;

static void vcpu_key_init(void)
{
    pthread_key_create(&g_vcpu_key, NULL);
}

void hv_vcpu_set_current(hv_vcpu_state_t *st)
{
    pthread_once(&g_vcpu_key_once, vcpu_key_init);
    pthread_setspecific(g_vcpu_key, st);
}

hv_vcpu_state_t *hv_vcpu_current(void)
{
    pthread_once(&g_vcpu_key_once, vcpu_key_init);
    return (hv_vcpu_state_t *)pthread_getspecific(g_vcpu_key);
}

hv_return_t hv_vcpu_register(hv_vcpu_state_t *st)
{
    hv_return_t rc = HV_NO_RESOURCES;

    pthread_mutex_lock(&g_vcpu_lock);
    for (uint32_t i = 0; i < HV_MAX_VCPUS; i++) {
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

hv_return_t hv_vcpu_unregister(hv_vcpu_state_t *st)
{
    hv_return_t rc = HV_BAD_ARGUMENT;

    pthread_mutex_lock(&g_vcpu_lock);
    if (st != NULL && st->id < HV_MAX_VCPUS && g_vcpus[st->id] == st) {
        g_vcpus[st->id] = NULL;
        if (g_vcpu_count > 0)
            g_vcpu_count--;
        rc = HV_SUCCESS;
    }
    pthread_mutex_unlock(&g_vcpu_lock);
    return rc;
}

hv_vcpu_state_t *hv_vcpu_lookup(hv_vcpu_t vcpu)
{
    hv_vcpu_state_t *st = NULL;

    pthread_mutex_lock(&g_vcpu_lock);
    if (vcpu < HV_MAX_VCPUS)
        st = g_vcpus[vcpu];
    pthread_mutex_unlock(&g_vcpu_lock);
    return st;
}

static uint32_t vcpu_live_count(void)
{
    uint32_t n;
    pthread_mutex_lock(&g_vcpu_lock);
    n = g_vcpu_count;
    pthread_mutex_unlock(&g_vcpu_lock);
    return n;
}

/* ------------------------------------------------------------------ */
/* configuration objects                                                */
/* ------------------------------------------------------------------ */

struct hv_vm_config_s {
    uint32_t refcount;
    uint32_t ipa_size;
    hv_ipa_granule_t granule;
    bool     el2_enabled;
};

static hv_vm_config_t vm_config_alloc(void)
{
    hv_vm_config_t c = calloc(1, sizeof(*c));
    if (c == NULL)
        return NULL;
    c->refcount = 1;
    c->ipa_size = hv_vm_state()->ipa_size ? hv_vm_state()->ipa_size : 36u;
    c->granule = HV_IPA_GRANULE_4KB;
    c->el2_enabled = false;
    return c;
}

hv_vm_config_t hv_vm_config_create(void)
{
    return vm_config_alloc();
}

void hv_vm_config_retain(hv_vm_config_t config)
{
    if (config)
        __atomic_add_fetch(&config->refcount, 1, __ATOMIC_RELAXED);
}

void hv_vm_config_release(hv_vm_config_t config)
{
    if (!config)
        return;
    if (__atomic_sub_fetch(&config->refcount, 1, __ATOMIC_ACQ_REL) == 0)
        free(config);
}

/* ------------------------------------------------------------------ */
/* vCPU configuration                                                   */
/* ------------------------------------------------------------------ */

struct hv_vcpu_config_s {
    uint32_t refcount;
};

hv_vcpu_config_t hv_vcpu_config_create(void)
{
    hv_vcpu_config_t c = calloc(1, sizeof(*c));
    if (c)
        c->refcount = 1;
    return c;
}

void hv_vcpu_config_retain(hv_vcpu_config_t config)
{
    if (config)
        __atomic_add_fetch(&config->refcount, 1, __ATOMIC_RELAXED);
}

void hv_vcpu_config_release(hv_vcpu_config_t config)
{
    if (!config)
        return;
    if (__atomic_sub_fetch(&config->refcount, 1, __ATOMIC_ACQ_REL) == 0)
        free(config);
}

/*
 * Map an hv_feature_reg_t selector onto the architectural system register it
 * denotes. The feature registers are the read-only ID space.
 */
static hv_sys_reg_t feature_reg_to_sys_reg(hv_feature_reg_t f)
{
    switch (f) {
    case HV_FEATURE_REG_ID_AA64DFR0_EL1:  return HV_SYS_REG_ID_AA64DFR0_EL1;
    case HV_FEATURE_REG_ID_AA64DFR1_EL1:  return 0xc029;
    case HV_FEATURE_REG_ID_AA64ISAR0_EL1: return 0xc030;
    case HV_FEATURE_REG_ID_AA64ISAR1_EL1: return 0xc031;
    case HV_FEATURE_REG_ID_AA64MMFR0_EL1: return 0xc038;
    case HV_FEATURE_REG_ID_AA64MMFR1_EL1: return 0xc039;
    case HV_FEATURE_REG_ID_AA64MMFR2_EL1: return 0xc03a;
    case HV_FEATURE_REG_ID_AA64PFR0_EL1:  return 0xc020;
    case HV_FEATURE_REG_ID_AA64PFR1_EL1:  return 0xc021;
    case HV_FEATURE_REG_CTR_EL0:          return 0xd801;  /* 3,3,0,0,1 */
    case HV_FEATURE_REG_CLIDR_EL1:        return 0xc801;
    case HV_FEATURE_REG_DCZID_EL0:        return 0xd807;  /* 3,3,0,0,7 */
    case HV_FEATURE_REG_ID_AA64SMFR0_EL1: return 0xc01f;  /* 3,0,0,1,7 */
    case HV_FEATURE_REG_ID_AA64ZFR0_EL1:  return 0xc014;
    default:                              return 0;
    }
}

hv_return_t hv_vcpu_config_get_feature_reg(hv_vcpu_config_t config,
                                           hv_feature_reg_t feature_reg,
                                           uint64_t *value)
{
    hv_sys_reg_t sys;

    (void)config;

    if (value == NULL)
        return HV_BAD_ARGUMENT;
    if (feature_reg >= HV_FEATURE_REG_MAX)
        return HV_BAD_ARGUMENT;

    sys = feature_reg_to_sys_reg(feature_reg);
    if (sys == 0)
        return HV_BAD_ARGUMENT;

    return hv_backend_get_feature_reg(sys, value);
}

hv_return_t hv_vcpu_config_get_ccsidr_el1_sys_reg_values(
    hv_vcpu_config_t config, hv_cache_type_t cache_type, uint64_t values[8])
{
    (void)config;

    if (values == NULL)
        return HV_BAD_ARGUMENT;
    if (cache_type > HV_CACHE_TYPE_DATA)
        return HV_BAD_ARGUMENT;

    /*
     * KVM does not expose per-level CCSIDR through ONE_REG; the level-1
     * numbers reach userspace only through the host's CLIDR/CCSIDR pair.
     * Rather than inventing cache geometry, report that this is not
     * representable on this backend.
     */
    return HV_UNSUPPORTED;
}

/* ------------------------------------------------------------------ */
/* VM API                                                               */
/* ------------------------------------------------------------------ */

hv_return_t hv_vm_get_max_vcpu_count(uint32_t *max_vcpu_count)
{
    if (max_vcpu_count == NULL)
        return HV_BAD_ARGUMENT;
    *max_vcpu_count = hv_vm_state()->max_vcpus ? hv_vm_state()->max_vcpus : 8u;
    return HV_SUCCESS;
}

hv_return_t hv_vm_create(hv_vm_config_t config)
{
    hv_vm_state_t *vm = hv_vm_state();
    hv_return_t rc;

    pthread_mutex_lock(&vm->lock);
    if (vm->created) {
        pthread_mutex_unlock(&vm->lock);
        return HV_BUSY;
    }

    if (config) {
        vm->ipa_size = config->ipa_size;
        vm->granule = config->granule;
        vm->el2_enabled = config->el2_enabled;
    }

    /* A fresh VM starts with an empty KVM vCPU id space. */
    vm->next_kvm_vcpu_id = 0;

    rc = hv_backend_create_vm(vm);
    if (rc == HV_SUCCESS)
        vm->created = true;

    pthread_mutex_unlock(&vm->lock);
    return rc;
}

hv_return_t hv_vm_destroy(void)
{
    hv_vm_state_t *vm = hv_vm_state();

    if (vcpu_live_count() != 0)
        return HV_BUSY;

    pthread_mutex_lock(&vm->lock);
    if (!vm->created) {
        pthread_mutex_unlock(&vm->lock);
        return HV_BAD_ARGUMENT;
    }
    hv_backend_destroy_vm(vm);
    vm->created = false;
    vm->next_slot = 0;
    memset(vm->slots, 0, sizeof(vm->slots));
    pthread_mutex_unlock(&vm->lock);
    return HV_SUCCESS;
}

hv_return_t hv_vm_map(void *addr, hv_ipa_t ipa, size_t size,
                      hv_memory_flags_t flags)
{
    hv_vm_state_t *vm = hv_vm_state();

    if (!vm->created)
        return HV_BAD_ARGUMENT;
    if (addr == NULL || size == 0)
        return HV_BAD_ARGUMENT;
    if (!hv_is_page_aligned((uint64_t)(uintptr_t)addr) ||
        !hv_is_page_aligned(ipa) || !hv_is_page_aligned(size))
        return HV_BAD_ARGUMENT;
    if ((flags & (HV_MEMORY_READ | HV_MEMORY_WRITE | HV_MEMORY_EXEC)) == 0)
        return HV_BAD_ARGUMENT;

    return hv_backend_mem_map(addr, ipa, size, flags);
}

hv_return_t hv_vm_unmap(hv_ipa_t ipa, size_t size)
{
    hv_vm_state_t *vm = hv_vm_state();

    if (!vm->created)
        return HV_BAD_ARGUMENT;
    if (!hv_is_page_aligned(ipa) || !hv_is_page_aligned(size) || size == 0)
        return HV_BAD_ARGUMENT;

    return hv_backend_mem_unmap(ipa, size);
}

hv_return_t hv_vm_protect(hv_ipa_t ipa, size_t size, hv_memory_flags_t flags)
{
    hv_vm_state_t *vm = hv_vm_state();

    if (!vm->created)
        return HV_BAD_ARGUMENT;
    if (!hv_is_page_aligned(ipa) || !hv_is_page_aligned(size) || size == 0)
        return HV_BAD_ARGUMENT;

    return hv_backend_mem_protect(ipa, size, flags);
}

hv_return_t hv_vm_invalidate_tlb(hv_ipa_t ipa, size_t size)
{
    if (!hv_vm_state()->created)
        return HV_BAD_ARGUMENT;
    if (!hv_is_page_aligned(ipa) || !hv_is_page_aligned(size))
        return HV_BAD_ARGUMENT;
    return hv_backend_invalidate_tlb(ipa, size);
}

hv_return_t hv_vm_allocate(void **uvap, size_t size, uint64_t flags)
{
    void *p;

    (void)flags;

    if (uvap == NULL || size == 0)
        return HV_BAD_ARGUMENT;
    if (!hv_is_page_aligned(size))
        return HV_BAD_ARGUMENT;

    p = mmap(NULL, size, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED)
        return hv_errno_to_hv(errno);

    *uvap = p;
    return HV_SUCCESS;
}

hv_return_t hv_vm_deallocate(void *uva, size_t size)
{
    if (uva == NULL || size == 0 || !hv_is_page_aligned(size))
        return HV_BAD_ARGUMENT;
    if (munmap(uva, size) < 0)
        return hv_errno_to_hv(errno);
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* VM config getters/setters                                            */
/* ------------------------------------------------------------------ */

hv_return_t hv_vm_config_get_max_ipa_size(uint32_t *ipa_bit_length)
{
    if (ipa_bit_length == NULL)
        return HV_BAD_ARGUMENT;
    /* arm64 guests can address 48 bits of IPA with a 4K granule. */
    *ipa_bit_length = 48;
    return HV_SUCCESS;
}

hv_return_t hv_vm_config_get_default_ipa_size(uint32_t *ipa_bit_length)
{
    if (ipa_bit_length == NULL)
        return HV_BAD_ARGUMENT;
    *ipa_bit_length = 36;
    return HV_SUCCESS;
}

hv_return_t hv_vm_config_set_ipa_size(hv_vm_config_t config,
                                      uint32_t ipa_bit_length)
{
    if (config == NULL)
        return HV_BAD_ARGUMENT;
    if (ipa_bit_length < 32 || ipa_bit_length > 48)
        return HV_BAD_ARGUMENT;
    config->ipa_size = ipa_bit_length;
    return HV_SUCCESS;
}

hv_return_t hv_vm_config_get_ipa_size(hv_vm_config_t config,
                                      uint32_t *ipa_bit_length)
{
    if (config == NULL || ipa_bit_length == NULL)
        return HV_BAD_ARGUMENT;
    *ipa_bit_length = config->ipa_size;
    return HV_SUCCESS;
}

hv_return_t hv_vm_config_get_el2_supported(bool *el2_supported)
{
    if (el2_supported == NULL)
        return HV_BAD_ARGUMENT;
    /* Unknown until probed; report the conservative answer. */
    *el2_supported = false;
    return HV_SUCCESS;
}

hv_return_t hv_vm_config_get_el2_enabled(hv_vm_config_t config,
                                         bool *el2_enabled)
{
    if (config == NULL || el2_enabled == NULL)
        return HV_BAD_ARGUMENT;
    *el2_enabled = config->el2_enabled;
    return HV_SUCCESS;
}

hv_return_t hv_vm_config_set_el2_enabled(hv_vm_config_t config,
                                         bool el2_enabled)
{
    if (config == NULL)
        return HV_BAD_ARGUMENT;
    config->el2_enabled = el2_enabled;
    return HV_SUCCESS;
}

hv_return_t hv_vm_config_get_default_ipa_granule(hv_ipa_granule_t *granule)
{
    if (granule == NULL)
        return HV_BAD_ARGUMENT;
    *granule = HV_IPA_GRANULE_4KB;
    return HV_SUCCESS;
}

hv_return_t hv_vm_config_get_ipa_granule(hv_vm_config_t config,
                                         hv_ipa_granule_t *granule)
{
    if (config == NULL || granule == NULL)
        return HV_BAD_ARGUMENT;
    *granule = config->granule;
    return HV_SUCCESS;
}

hv_return_t hv_vm_config_set_ipa_granule(hv_vm_config_t config,
                                         hv_ipa_granule_t granule)
{
    if (config == NULL)
        return HV_BAD_ARGUMENT;
    if (granule > HV_IPA_GRANULE_64KB)
        return HV_BAD_ARGUMENT;
    config->granule = granule;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* vCPU API                                                             */
/* ------------------------------------------------------------------ */

hv_return_t hv_vcpu_create(hv_vcpu_t *vcpu, hv_vcpu_exit_t **exit,
                           hv_vcpu_config_t config)
{
    hv_vm_state_t *vm = hv_vm_state();
    hv_vcpu_state_t *st;
    hv_return_t rc;

    if (vcpu == NULL || exit == NULL)
        return HV_BAD_ARGUMENT;
    if (!vm->created)
        return HV_BAD_ARGUMENT;
    if (hv_vcpu_current() != NULL)
        return HV_BUSY;             /* one vCPU per thread */

    st = calloc(1, sizeof(*st));
    if (st == NULL)
        return HV_NO_RESOURCES;

    st->run_fd = -1;
    st->owner = pthread_self();
    st->config = config;
    hv_vcpu_config_retain(config);

    rc = hv_vcpu_register(st);
    if (rc != HV_SUCCESS) {
        hv_vcpu_config_release(config);
        free(st);
        return rc;
    }

    rc = hv_backend_vcpu_create(st, st->id);
    if (rc != HV_SUCCESS) {
        hv_vcpu_unregister(st);
        hv_vcpu_config_release(config);
        free(st);
        return rc;
    }

    hv_vcpu_set_current(st);

    *vcpu = st->id;
    *exit = &st->exit_info;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_destroy(hv_vcpu_t vcpu)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (!pthread_equal(st->owner, pthread_self()))
        return HV_BAD_ARGUMENT;

    hv_backend_vcpu_destroy(st);
    hv_vcpu_unregister(st);

    if (hv_vcpu_current() == st)
        hv_vcpu_set_current(NULL);

    hv_vcpu_config_release(st->config);
    free(st);
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_get_reg(hv_vcpu_t vcpu, hv_reg_t reg, uint64_t *value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);

    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    if (reg >= HV_REG_MAX)
        return HV_BAD_ARGUMENT;
    return hv_backend_get_reg(st, reg, value);
}

hv_return_t hv_vcpu_set_reg(hv_vcpu_t vcpu, hv_reg_t reg, uint64_t value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (reg >= HV_REG_MAX)
        return HV_BAD_ARGUMENT;
    return hv_backend_set_reg(st, reg, value);
}

hv_return_t hv_vcpu_get_sys_reg(hv_vcpu_t vcpu, hv_sys_reg_t reg,
                                uint64_t *value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);

    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    if (!hv_sysreg_is_valid(reg))
        return HV_BAD_ARGUMENT;
    return hv_backend_get_sys_reg(st, reg, value);
}

hv_return_t hv_vcpu_set_sys_reg(hv_vcpu_t vcpu, hv_sys_reg_t reg,
                                uint64_t value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (!hv_sysreg_is_valid(reg))
        return HV_BAD_ARGUMENT;
    return hv_backend_set_sys_reg(st, reg, value);
}

hv_return_t hv_vcpu_get_simd_fp_reg(hv_vcpu_t vcpu, hv_simd_fp_reg_t reg,
                                    hv_simd_fp_uchar16_t *value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);

    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    if (reg >= HV_SIMD_FP_REG_MAX)
        return HV_BAD_ARGUMENT;
    return hv_backend_get_simd_fp(st, reg, value);
}

hv_return_t hv_vcpu_set_simd_fp_reg(hv_vcpu_t vcpu, hv_simd_fp_reg_t reg,
                                    hv_simd_fp_uchar16_t value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (reg >= HV_SIMD_FP_REG_MAX)
        return HV_BAD_ARGUMENT;
    return hv_backend_set_simd_fp(st, reg, value);
}

hv_return_t hv_vcpu_run(hv_vcpu_t vcpu)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_vcpu_run(st);
}

hv_return_t hv_vcpus_exit(hv_vcpu_t *vcpus, uint32_t vcpu_count)
{
    if (vcpus == NULL && vcpu_count != 0)
        return HV_BAD_ARGUMENT;

    for (uint32_t i = 0; i < vcpu_count; i++) {
        hv_vcpu_state_t *st = hv_vcpu_lookup(vcpus[i]);
        if (st == NULL)
            return HV_BAD_ARGUMENT;
        hv_backend_vcpu_kick(st);
    }
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_get_exec_time(hv_vcpu_t vcpu, uint64_t *time)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL || time == NULL)
        return HV_BAD_ARGUMENT;
    *time = st->exec_time_ns;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_get_pending_interrupt(hv_vcpu_t vcpu,
                                          hv_interrupt_type_t type,
                                          bool *pending)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL || pending == NULL)
        return HV_BAD_ARGUMENT;
    if (type > HV_INTERRUPT_TYPE_FIQ)
        return HV_BAD_ARGUMENT;
    *pending = false;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_set_pending_interrupt(hv_vcpu_t vcpu,
                                          hv_interrupt_type_t type,
                                          bool pending)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);

    if (st == NULL)
        return HV_BAD_ARGUMENT;
    if (type > HV_INTERRUPT_TYPE_FIQ)
        return HV_BAD_ARGUMENT;

    return hv_backend_vcpu_set_pending_interrupt(st, type, pending);
}

hv_return_t hv_vcpu_get_trap_debug_exceptions(hv_vcpu_t vcpu, bool *value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    *value = st->trap_debug_exceptions;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_set_trap_debug_exceptions(hv_vcpu_t vcpu, bool value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    st->trap_debug_exceptions = value;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_get_trap_debug_reg_accesses(hv_vcpu_t vcpu, bool *value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    *value = st->trap_debug_reg_accesses;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_set_trap_debug_reg_accesses(hv_vcpu_t vcpu, bool value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    st->trap_debug_reg_accesses = value;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_get_vtimer_mask(hv_vcpu_t vcpu, bool *masked)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL || masked == NULL)
        return HV_BAD_ARGUMENT;
    *masked = st->vtimer_masked;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_set_vtimer_mask(hv_vcpu_t vcpu, bool masked)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    st->vtimer_masked = masked;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_get_vtimer_offset(hv_vcpu_t vcpu, uint64_t *offset)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL || offset == NULL)
        return HV_BAD_ARGUMENT;
    *offset = st->vtimer_offset;
    return HV_SUCCESS;
}

hv_return_t hv_vcpu_set_vtimer_offset(hv_vcpu_t vcpu, uint64_t offset)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    st->vtimer_offset = offset;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* SME (not exposed by the KVM ARM backend)                             */
/* ------------------------------------------------------------------ */

hv_return_t hv_sme_config_get_max_svl_bytes(size_t *value)
{
    if (value)
        *value = 0;
    return HV_UNSUPPORTED;
}

/*
 * The unified hv_vcpu_sme_* entry points still have to exist so that clients
 * link. They report HV_UNSUPPORTED because KVM/arm64 does not surface SME
 * state through the ONE_REG ABI this backend uses.
 */
hv_return_t hv_vcpu_get_sme_state(hv_vcpu_t vcpu, hv_vcpu_sme_state_t *sme_state)
{
    (void)vcpu; (void)sme_state;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_set_sme_state(hv_vcpu_t vcpu, const hv_vcpu_sme_state_t *sme_state)
{
    (void)vcpu; (void)sme_state;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_get_sme_z_reg(hv_vcpu_t vcpu, hv_sme_z_reg_t reg, uint8_t *value, size_t length)
{
    (void)vcpu; (void)reg; (void)value; (void)length;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_set_sme_z_reg(hv_vcpu_t vcpu, hv_sme_z_reg_t reg, const uint8_t *value, size_t length)
{
    (void)vcpu; (void)reg; (void)value; (void)length;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_get_sme_p_reg(hv_vcpu_t vcpu, hv_sme_p_reg_t reg, uint8_t *value, size_t length)
{
    (void)vcpu; (void)reg; (void)value; (void)length;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_set_sme_p_reg(hv_vcpu_t vcpu, hv_sme_p_reg_t reg, const uint8_t *value, size_t length)
{
    (void)vcpu; (void)reg; (void)value; (void)length;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_get_sme_za_reg(hv_vcpu_t vcpu, uint8_t *value, size_t length)
{
    (void)vcpu; (void)value; (void)length;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_set_sme_za_reg(hv_vcpu_t vcpu, const uint8_t *value, size_t length)
{
    (void)vcpu; (void)value; (void)length;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_get_sme_zt0_reg(hv_vcpu_t vcpu, hv_sme_zt0_uchar64_t *value)
{
    (void)vcpu; (void)value;
    return HV_UNSUPPORTED;
}

hv_return_t hv_vcpu_set_sme_zt0_reg(hv_vcpu_t vcpu, const hv_sme_zt0_uchar64_t *value)
{
    (void)vcpu; (void)value;
    return HV_UNSUPPORTED;
}

#endif /* __aarch64__ || __arm64__ */
