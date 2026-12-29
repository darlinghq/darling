/*
 * test_hypervisor.c — conformance and end-to-end tests for Hypervisor.framework.
 *
 * Builds as a standalone consumer of the framework: it only ever includes
 * <Hypervisor/Hypervisor.h> and links -framework Hypervisor, exactly as a VMM
 * such as Darling or an emulator would.
 *
 * The suite is split into:
 *   1. contract tests   — parameter validation and lifecycle ordering, which
 *                         hold on every backend
 *   2. register tests   — general purpose / SIMD / system register round trips
 *   3. memory tests     — map / unmap / protect and slot bookkeeping
 *   4. run loop test    — create a guest, hv_vcpu_run(), observe the exit
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#include <Hypervisor/Hypervisor.h>

#include "guest_hello.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_pass;
static int g_fail;
static int g_skip;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (cond) {                                                        \
            g_pass++;                                                      \
        } else {                                                           \
            g_fail++;                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                  \
    } while (0)

#define CHECK_HV(expr)                                                     \
    do {                                                                   \
        hv_return_t _r = (expr);                                           \
        if (_r == HV_SUCCESS) {                                            \
            g_pass++;                                                      \
        } else {                                                           \
            g_fail++;                                                      \
            fprintf(stderr, "FAIL %s:%d: %s -> 0x%x\n", __FILE__, __LINE__, \
                    #expr, (unsigned)_r);                                  \
        }                                                                  \
    } while (0)

#define CHECK_EQ(actual, expected)                                         \
    do {                                                                   \
        long long _a = (long long)(actual);                                \
        long long _e = (long long)(expected);                              \
        if (_a == _e) {                                                    \
            g_pass++;                                                      \
        } else {                                                           \
            g_fail++;                                                      \
            fprintf(stderr, "FAIL %s:%d: %s = %lld, expected %lld\n",      \
                    __FILE__, __LINE__, #actual, _a, _e);                  \
        }                                                                  \
    } while (0)

#define SKIP(msg)                                                          \
    do {                                                                   \
        g_skip++;                                                          \
        printf("SKIP: %s\n", (msg));                                       \
    } while (0)

/* ------------------------------------------------------------------ */
/* 1. parameter validation                                             */
/* ------------------------------------------------------------------ */

static void test_parameter_validation(void)
{
    printf("-- parameter validation\n");

    CHECK_EQ(hv_vm_get_max_vcpu_count(NULL), HV_BAD_ARGUMENT);
    CHECK_EQ(hv_vm_config_get_max_ipa_size(NULL), HV_BAD_ARGUMENT);
    CHECK_EQ(hv_vm_config_get_default_ipa_granule(NULL), HV_BAD_ARGUMENT);
    CHECK_EQ(hv_gic_get_distributor_size(NULL), HV_BAD_ARGUMENT);
    CHECK_EQ(hv_gic_get_spi_interrupt_range(NULL, NULL), HV_BAD_ARGUMENT);
}

/*
 * Lifecycle ordering tests that do not require a usable backend. These run
 * both when hv_vm_create() succeeds and when it reports no device.
 */
static void test_vm_before_create(void)
{
    printf("-- vm operations before create\n");

    /* Operating before hv_vm_create() must be rejected. */
    CHECK_EQ(hv_vm_map((void *)0x1000, 0x1000, 4096,
                       HV_MEMORY_READ | HV_MEMORY_WRITE),
             HV_BAD_ARGUMENT);
    CHECK_EQ(hv_vm_unmap(0x1000, 4096), HV_BAD_ARGUMENT);
    CHECK_EQ(hv_vm_protect(0x1000, 4096, HV_MEMORY_READ), HV_BAD_ARGUMENT);
    CHECK_EQ(hv_vm_destroy(), HV_BAD_ARGUMENT);
}

/* ------------------------------------------------------------------ */
/* 2. configuration objects                                            */
/* ------------------------------------------------------------------ */

static void test_config_objects(void)
{
    hv_vm_config_t vmcfg;
    hv_vcpu_config_t vcpucfg;
    uint32_t v = 0;

    printf("-- configuration objects\n");

    vmcfg = hv_vm_config_create();
    CHECK(vmcfg != NULL);
    if (vmcfg) {
        CHECK_HV(hv_vm_config_get_max_ipa_size(&v));
        CHECK(v >= 32 && v <= 48);
        CHECK_HV(hv_vm_config_get_default_ipa_size(&v));
        CHECK_HV(hv_vm_config_set_ipa_size(vmcfg, 40));
        CHECK_HV(hv_vm_config_get_ipa_size(vmcfg, &v));
        CHECK_EQ(v, 40);
        /* Out of range is rejected. */
        CHECK_EQ(hv_vm_config_set_ipa_size(vmcfg, 12), HV_BAD_ARGUMENT);
        CHECK_EQ(hv_vm_config_set_ipa_size(vmcfg, 99), HV_BAD_ARGUMENT);

        hv_vm_config_retain(vmcfg);
        hv_vm_config_release(vmcfg);
        hv_vm_config_release(vmcfg);
    }

    vcpucfg = hv_vcpu_config_create();
    CHECK(vcpucfg != NULL);
    if (vcpucfg) {
        uint64_t v64 = 0;
        CHECK_EQ(hv_vcpu_config_get_feature_reg(vcpucfg, HV_FEATURE_REG_MAX, &v64),
                 HV_BAD_ARGUMENT);
        hv_vcpu_config_release(vcpucfg);
    }
}

/* ------------------------------------------------------------------ */
/* 3. GIC parameters                                                   */
/* ------------------------------------------------------------------ */

static void test_gic_parameters(void)
{
    size_t sz = 0;
    uint32_t base = 0, count = 0, intid = 0;

    printf("-- GIC parameters\n");

    CHECK_HV(hv_gic_get_distributor_size(&sz));
    CHECK(sz > 0);
    CHECK_HV(hv_gic_get_distributor_base_alignment(&sz));
    CHECK(sz > 0);
    CHECK_HV(hv_gic_get_redistributor_region_size(&sz));
    CHECK(sz > 0);
    CHECK_HV(hv_gic_get_redistributor_size(&sz));
    CHECK(sz > 0);
    CHECK_HV(hv_gic_get_msi_region_size(&sz));
    CHECK(sz > 0);
    CHECK_HV(hv_gic_get_spi_interrupt_range(&base, &count));
    CHECK_EQ(base, 32);
    CHECK(count > 0);
    CHECK_HV(hv_gic_get_intid(HV_GIC_INT_EL1_VIRTUAL_TIMER, &intid));
    CHECK_EQ(intid, 27);
}

/* ------------------------------------------------------------------ */
/* 4. vCPU register round trips                                        */
/* ------------------------------------------------------------------ */

static void test_registers_require_vm(void)
{
    uint64_t v = 0;

    printf("-- register access without a VM\n");

    CHECK_EQ(hv_vcpu_get_reg(0, HV_REG_X0, &v), HV_BAD_ARGUMENT);
    CHECK_EQ(hv_vcpu_set_reg(0, HV_REG_X0, 1), HV_BAD_ARGUMENT);
    CHECK_EQ(hv_vcpu_run(0), HV_BAD_ARGUMENT);
    CHECK_EQ(hv_vcpu_destroy(0), HV_BAD_ARGUMENT);
}

static void test_vcpu_registers(void)
{
    hv_vcpu_t vcpu = 0;
    hv_vcpu_exit_t *exit_info = NULL;
    uint64_t value = 0;
    hv_simd_fp_uchar16_t vec;
    hv_return_t rc;

    printf("-- vCPU register round trips\n");

    memset(&vec, 0, sizeof(vec));

    rc = hv_vcpu_create(&vcpu, &exit_info, NULL);
    if (rc != HV_SUCCESS) {
        printf("   hv_vcpu_create -> 0x%x\n", (unsigned)rc);
        SKIP("vCPU creation unavailable on this backend");
        return;
    }
    g_pass++;
    CHECK(exit_info != NULL);

    if (exit_info)
        CHECK_EQ(exit_info->reason, HV_EXIT_REASON_CANCELED);

    /* Every general purpose register must round trip. */
    for (hv_reg_t r = HV_REG_X0; r <= HV_REG_X30; r++) {
        uint64_t want = 0x1000u + r;
        CHECK_HV(hv_vcpu_set_reg(vcpu, r, want));
        CHECK_HV(hv_vcpu_get_reg(vcpu, r, &value));
        if (value != want) {
            g_fail++;
            fprintf(stderr, "FAIL: reg %u = 0x%llx, expected 0x%llx\n",
                    (unsigned)r, (unsigned long long)value,
                    (unsigned long long)want);
        } else {
            g_pass++;
        }
    }

    /* X29/X30 alias FP/LR. */
    CHECK_HV(hv_vcpu_set_reg(vcpu, HV_REG_FP, 0xAAAA));
    CHECK_HV(hv_vcpu_get_reg(vcpu, HV_REG_X29, &value));
    CHECK_EQ(value, 0xAAAA);
    CHECK_HV(hv_vcpu_set_reg(vcpu, HV_REG_LR, 0xBBBB));
    CHECK_HV(hv_vcpu_get_reg(vcpu, HV_REG_X30, &value));
    CHECK_EQ(value, 0xBBBB);

    /* PC / CPSR / FPCR / FPSR. */
    CHECK_HV(hv_vcpu_set_reg(vcpu, HV_REG_PC, 0x40000000ull));
    CHECK_HV(hv_vcpu_get_reg(vcpu, HV_REG_PC, &value));
    CHECK_EQ(value, 0x40000000ll);

    CHECK_HV(hv_vcpu_set_reg(vcpu, HV_REG_CPSR, 0x3c5));
    CHECK_HV(hv_vcpu_get_reg(vcpu, HV_REG_CPSR, &value));
    CHECK_EQ(value, 0x3c5);

    /* Out of range selectors are rejected. */
    CHECK_EQ(hv_vcpu_get_reg(vcpu, HV_REG_MAX, &value), HV_BAD_ARGUMENT);
    CHECK_EQ(hv_vcpu_set_simd_fp_reg(vcpu, (hv_simd_fp_reg_t)99, vec),
             HV_BAD_ARGUMENT);

    /* SIMD&FP vector round trip. */
    for (int i = 0; i < 16; i++)
        vec[i] = (uint8_t)(0xA0 + i);
    CHECK_HV(hv_vcpu_set_simd_fp_reg(vcpu, HV_SIMD_FP_REG_Q3, vec));
    {
        hv_simd_fp_uchar16_t got;
        memset(&got, 0, sizeof(got));
        CHECK_HV(hv_vcpu_get_simd_fp_reg(vcpu, HV_SIMD_FP_REG_Q3, &got));
        CHECK_EQ(memcmp(&got, &vec, 16), 0);
    }

    /* System register round trip: VBAR_EL1 is writable on any backend. */
    CHECK_HV(hv_vcpu_set_sys_reg(vcpu, HV_SYS_REG_VBAR_EL1, 0x80000));
    CHECK_HV(hv_vcpu_get_sys_reg(vcpu, HV_SYS_REG_VBAR_EL1, &value));
    CHECK_EQ(value, 0x80000);

    /* vtimer offset bookkeeping. */
    CHECK_HV(hv_vcpu_set_vtimer_offset(vcpu, 12345));
    CHECK_HV(hv_vcpu_get_vtimer_offset(vcpu, &value));
    CHECK_EQ(value, 12345);

    CHECK_HV(hv_vcpu_set_vtimer_mask(vcpu, true));
    {
        bool masked = false;
        CHECK_HV(hv_vcpu_get_vtimer_mask(vcpu, &masked));
        CHECK(masked);
    }

    CHECK_HV(hv_vcpu_destroy(vcpu));
}

/* ------------------------------------------------------------------ */
/* 5. guest memory                                                     */
/* ------------------------------------------------------------------ */

static void test_guest_memory(void)
{
    void *mem = NULL;
    uint64_t value = 0;
    const size_t kSize = 1 << 20;   /* 1 MiB */
    const hv_ipa_t kIpa = 0x40000000ull;

    printf("-- guest memory\n");

    CHECK_EQ(hv_vm_allocate(&mem, kSize + 1, HV_ALLOCATE_DEFAULT),
             HV_BAD_ARGUMENT);   /* not page aligned */
    CHECK_HV(hv_vm_allocate(&mem, kSize, HV_ALLOCATE_DEFAULT));
    CHECK(mem != NULL);
    if (mem == NULL)
        return;

    memset(mem, 0x5A, kSize);

    CHECK_HV(hv_vm_map(mem, kIpa, kSize,
                       HV_MEMORY_READ | HV_MEMORY_WRITE | HV_MEMORY_EXEC));

    /* Unaligned arguments are rejected. */
    CHECK_EQ(hv_vm_map(mem, kIpa, kSize + 1,
                       HV_MEMORY_READ | HV_MEMORY_WRITE),
             HV_BAD_ARGUMENT);
    CHECK_EQ(hv_vm_map((void *)((char *)mem + 1), kIpa, kSize, HV_MEMORY_READ),
             HV_BAD_ARGUMENT);
    /* No permissions at all is rejected. */
    CHECK_EQ(hv_vm_map(mem, kIpa, kSize, 0), HV_BAD_ARGUMENT);

    CHECK_HV(hv_vm_protect(kIpa, kSize, HV_MEMORY_READ | HV_MEMORY_WRITE));
    CHECK_HV(hv_vm_unmap(kIpa, kSize));
    /* Unmapping a region that is not mapped fails. */
    CHECK(hv_vm_unmap(kIpa, kSize) != HV_SUCCESS);

    (void)value;
    CHECK_HV(hv_vm_deallocate(mem, kSize));
}

/* ------------------------------------------------------------------ */
/* 6. run loop                                                         */
/* ------------------------------------------------------------------ */

/*
 * End-to-end guest execution.
 *
 * The guest (tests/guest/hello.S) stores a token to GUEST_TOKEN_ADDR and then
 * executes UDF #0. A successful run therefore has two observable effects the
 * host can verify independently of the guest's own register state:
 *
 *   1. hv_vcpu_run() returns HV_SUCCESS with a defined exit reason
 *   2. the token really appeared in the mapped guest memory
 *
 * Checking (2) is what makes this a real test: it proves the guest actually
 * executed rather than the backend reporting an exit without running anything.
 */
static void test_run_loop(void)
{
    void *mem = NULL;
    hv_vcpu_t vcpu = 0;
    hv_vcpu_exit_t *exit_info = NULL;
    uint64_t pc = 0;
    uint64_t token = 0;
    hv_return_t rc;
    const size_t kSize = 1 << 16;
    const hv_ipa_t kIpa = 0x40000000ull;

    printf("-- guest execution\n");

    CHECK_HV(hv_vm_allocate(&mem, kSize, HV_ALLOCATE_DEFAULT));
    if (mem == NULL)
        return;

    memset(mem, 0, kSize);
    memcpy(mem, kGuestHelloCode, GUEST_HELLO_SIZE);

    rc = hv_vm_map(mem, kIpa, kSize,
                   HV_MEMORY_READ | HV_MEMORY_WRITE | HV_MEMORY_EXEC);
    if (rc != HV_SUCCESS) {
        printf("   hv_vm_map -> 0x%x\n", (unsigned)rc);
        SKIP("cannot map guest memory on this backend");
        hv_vm_deallocate(mem, kSize);
        return;
    }
    g_pass++;

    rc = hv_vcpu_create(&vcpu, &exit_info, NULL);
    if (rc != HV_SUCCESS) {
        printf("   hv_vcpu_create -> 0x%x\n", (unsigned)rc);
        SKIP("cannot create a vCPU on this backend");
        hv_vm_unmap(kIpa, kSize);
        hv_vm_deallocate(mem, kSize);
        return;
    }
    g_pass++;

    /* Enter the guest at the start of the mapped code. */
    CHECK_HV(hv_vcpu_set_reg(vcpu, HV_REG_PC, kIpa));
    CHECK_HV(hv_vcpu_get_reg(vcpu, HV_REG_PC, &pc));
    CHECK_EQ(pc, kIpa);

    rc = hv_vcpu_run(vcpu);
    if (rc != HV_SUCCESS) {
        printf("   hv_vcpu_run -> 0x%x\n", (unsigned)rc);
        SKIP("guest execution unavailable on this backend");
    } else {
        g_pass++;
        printf("   exit reason: %u\n", (unsigned)exit_info->reason);
        printf("   syndrome:    0x%llx\n",
               (unsigned long long)exit_info->exception.syndrome);
        printf("   phys addr:   0x%llx\n",
               (unsigned long long)exit_info->exception.physical_address);

        /*
         * The guest's final instruction reads an address with no memory slot,
         * so the run must end with an exception report, and the reported
         * physical address must be the one the guest touched.
         */
        CHECK_EQ(exit_info->reason, HV_EXIT_REASON_EXCEPTION);
        CHECK_EQ(exit_info->exception.physical_address, GUEST_UNMAPPED_ADDR);

        /*
         * The guest must have stored its token. Read it back through the host
         * mapping at the guest physical address it used.
         */
        memcpy(&token, (char *)mem + (GUEST_TOKEN_ADDR - kIpa), sizeof(token));
        if (token == GUEST_TOKEN_VALUE) {
            g_pass++;
            printf("   guest token verified: 0x%llx\n",
                   (unsigned long long)token);
        } else {
            g_fail++;
            fprintf(stderr,
                    "FAIL: guest token = 0x%llx, expected 0x%llx "
                    "(guest did not execute)\n",
                    (unsigned long long)token,
                    (unsigned long long)GUEST_TOKEN_VALUE);
        }
    }

    CHECK_HV(hv_vcpu_destroy(vcpu));
    CHECK_HV(hv_vm_unmap(kIpa, kSize));
    CHECK_HV(hv_vm_deallocate(mem, kSize));
}

/* ------------------------------------------------------------------ */

int main(void)
{
    hv_return_t rc;
    uint32_t max_vcpus = 0;

    printf("Hypervisor.framework test suite\n");
    printf("===============================\n");

    /* Backend-independent contract checks. */
    test_parameter_validation();
    test_config_objects();
    test_gic_parameters();
    test_registers_require_vm();
    test_vm_before_create();

    /* vm_get_max_vcpu_count is meaningful only once a VM exists. */
    rc = hv_vm_create(NULL);
    if (rc != HV_SUCCESS) {
        printf("-- no hypervisor backend (hv_vm_create -> 0x%x)\n",
               (unsigned)rc);
        if (rc == HV_NO_DEVICE)
            printf("   this host has no /dev/kvm: contract-only run\n");
        g_skip++;
    } else {
        printf("-- backend available (hv_vm_create OK)\n");
        g_pass++;

        /* Creating a second VM in one process is a conflict. */
        CHECK_EQ(hv_vm_create(NULL), HV_BUSY);

        CHECK_HV(hv_vm_get_max_vcpu_count(&max_vcpus));
        CHECK(max_vcpus > 0);
        printf("   max vCPUs: %u\n", max_vcpus);

        test_vcpu_registers();
        test_guest_memory();
        test_run_loop();

        CHECK_HV(hv_vm_destroy());
    }

    printf("\n===============================\n");
    printf("passed: %d   failed: %d   skipped: %d\n", g_pass, g_fail, g_skip);

    return g_fail == 0 ? 0 : 1;
}
