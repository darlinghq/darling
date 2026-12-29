/*
 * test_hypervisor_x86.c — conformance and end-to-end tests for the x86_64
 * Hypervisor.framework API surface.
 *
 * Builds as a standalone consumer of the framework: it only includes
 * <Hypervisor/Hypervisor.h> and links against the library, exactly as a VMM
 * would.  On a host with /dev/kvm it runs a real long-mode x86_64 guest;
 * without one it validates the no-device contract.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#include <Hypervisor/Hypervisor.h>

#include "guest_hello_x86.h"

#include <pthread.h>
#include <stdint.h>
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

#define CHECK_HV_EQ(expr, expected)                                        \
    do {                                                                   \
        hv_return_t _r = (expr);                                           \
        if (_r == (expected)) {                                            \
            g_pass++;                                                      \
        } else {                                                           \
            g_fail++;                                                      \
            fprintf(stderr, "FAIL %s:%d: %s -> 0x%x, expected 0x%x\n",     \
                    __FILE__, __LINE__, #expr, (unsigned)_r,               \
                    (unsigned)(expected));                                 \
        }                                                                  \
    } while (0)

#define CHECK_EQ(actual, expected)                                         \
    do {                                                                   \
        unsigned long long _a = (unsigned long long)(actual);              \
        unsigned long long _e = (unsigned long long)(expected);            \
        if (_a == _e) {                                                    \
            g_pass++;                                                      \
        } else {                                                           \
            g_fail++;                                                      \
            fprintf(stderr, "FAIL %s:%d: %s = 0x%llx, expected 0x%llx\n",  \
                    __FILE__, __LINE__, #actual, _a, _e);                  \
        }                                                                  \
    } while (0)

#define SKIP(msg)                                                          \
    do {                                                                   \
        g_skip++;                                                          \
        printf("SKIP: %s\n", (msg));                                       \
    } while (0)

/* ------------------------------------------------------------------ */
/* 1. contract checks that do not need a VM                            */
/* ------------------------------------------------------------------ */

static void test_before_create(void)
{
    hv_vcpuid_t vcpu = 0;
    uint64_t value = 0;
    uint32_t u32 = 0;
    hv_vm_space_t asid = 0;
    uint64_t caps = 0;

    printf("-- parameter validation and pre-create contract\n");

    CHECK_HV_EQ(hv_capability(HV_CAP_VCPUMAX, NULL), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_capability((hv_capability_t)99, &caps), HV_BAD_ARGUMENT);

    CHECK_HV_EQ(hv_vm_create((hv_vm_options_t)(1ull << 63)), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_create(HV_VM_SPECIFY_MITIGATIONS |
                             HV_VM_MITIGATION_A_ENABLE),
                HV_UNSUPPORTED);
    CHECK_HV_EQ(hv_vm_destroy(), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_map((hv_uvaddr_t)0x1000, 0x1000, 4096,
                          HV_MEMORY_READ | HV_MEMORY_WRITE),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_unmap(0x1000, 4096), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_protect(0x1000, 4096, HV_MEMORY_READ),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_sync_tsc(0), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_space_create(&asid), HV_UNSUPPORTED);
    CHECK_HV_EQ(hv_vm_space_create(NULL), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_set_apic_bus_freq(1000000000ull), HV_BAD_ARGUMENT);

    CHECK_HV_EQ(hv_vcpu_create(&vcpu, HV_VCPU_DEFAULT), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_create(NULL, HV_VCPU_DEFAULT), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_destroy(0), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_read_register(0, HV_X86_RAX, &value),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_write_register(0, HV_X86_RAX, 1), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_run(0), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_run_until(0, HV_DEADLINE_FOREVER), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_interrupt(NULL, 1), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_get_exec_time(0, &value), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_get_idle_time(0, &value), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_lapic_set_intr(0, 0x20, HV_APIC_EDGE_TRIGGER),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vmx_vcpu_read_vmcs(0, VMCS_GUEST_RIP, &value),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vmx_vcpu_write_vmcs(0, VMCS_GUEST_RIP, 0),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vmx_vcpu_get_cap_write_vmcs(0, VMCS_GUEST_RIP,
                                               &value, &value),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vmx_read_capability(HV_VMX_CAP_PINBASED, NULL),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vmx_get_msr_info(HV_VMX_INFO_MSR_IA32_ARCH_CAPABILITIES,
                                    NULL),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_allocate(NULL, 4096, HV_ALLOCATE_DEFAULT),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_deallocate(NULL, 4096), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_add_pio_notifier(0x80, 1, 0, 0, HV_ION_NONE),
                HV_BAD_ARGUMENT);
    (void)u32;
}

/* ------------------------------------------------------------------ */
/* 2. configuration and VM lifecycle                                    */
/* ------------------------------------------------------------------ */

static void test_vm_lifecycle(void)
{
    uint64_t value = 0;

    printf("-- VM lifecycle and capabilities\n");

    /* The VM was created by main(); a second create in one process is busy. */
    CHECK_HV_EQ(hv_vm_create(HV_VM_DEFAULT), HV_BUSY);
    CHECK_HV(hv_capability(HV_CAP_VCPUMAX, &value));
    CHECK(value > 0);
    CHECK_HV(hv_capability(HV_CAP_ADDRSPACEMAX, &value));
    CHECK(value >= 1);

    CHECK_HV(hv_capability(HV_CAP_VCPUMAX, &value));
    CHECK(value > 0);
    printf("   max vCPUs (capability): %llu\n",
           (unsigned long long)value);
}

/* ------------------------------------------------------------------ */
/* 3. guest memory                                                      */
/* ------------------------------------------------------------------ */

static void test_guest_memory(void)
{
    void *mem = NULL;
    void *mem2 = NULL;
    const size_t kSize = 1 << 20;
    const hv_gpaddr_t kGpa = 0x60000000ull;

    printf("-- guest memory\n");

    CHECK_HV_EQ(hv_vm_allocate(&mem, kSize + 1, HV_ALLOCATE_DEFAULT),
                HV_BAD_ARGUMENT);
    CHECK_HV(hv_vm_allocate(&mem, kSize, HV_ALLOCATE_DEFAULT));
    if (mem == NULL)
        return;
    memset(mem, 0x5A, kSize);

    CHECK_HV_EQ(hv_vm_map((hv_uvaddr_t)mem, kGpa, kSize + 1,
                          HV_MEMORY_READ | HV_MEMORY_WRITE),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_map((hv_uvaddr_t)((char *)mem + 1), kGpa, kSize,
                          HV_MEMORY_READ),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_map((hv_uvaddr_t)mem, kGpa, kSize, 0),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_map((hv_uvaddr_t)mem, kGpa + 1, kSize,
                          HV_MEMORY_READ),
                HV_BAD_ARGUMENT);
    CHECK_HV(hv_vm_map((hv_uvaddr_t)mem, kGpa, kSize,
                       HV_MEMORY_READ | HV_MEMORY_WRITE));
    CHECK_HV_EQ(hv_vm_protect(kGpa + 1, 4096, HV_MEMORY_READ),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vm_protect(kGpa, kSize, 0), HV_BAD_ARGUMENT);

    /* Overlapping mappings are rejected. */
    CHECK_HV(hv_vm_allocate(&mem2, 4096, HV_ALLOCATE_DEFAULT));
    if (mem2 != NULL) {
        CHECK_HV_EQ(hv_vm_map((hv_uvaddr_t)mem2, kGpa + 4096, 4096,
                              HV_MEMORY_READ | HV_MEMORY_WRITE),
                    HV_BAD_ARGUMENT);
        CHECK_HV(hv_vm_deallocate(mem2, 4096));
    }

    CHECK_HV(hv_vm_protect(kGpa, kSize, HV_MEMORY_READ | HV_MEMORY_WRITE));
    CHECK_HV(hv_vm_unmap(kGpa, kSize));
    CHECK(hv_vm_unmap(kGpa, kSize) != HV_SUCCESS);

    /*
     * Unmapping a subrange splits the slot and leaves the remainder mapped:
     * unmap one page, then the two remaining ranges must unmap cleanly.
     */
    {
        const hv_gpaddr_t g = 0x61000000ull;
        const size_t sz = 3 * 4096;
        char *p = mem;

        CHECK_HV(hv_vm_map((hv_uvaddr_t)p, g, sz,
                           HV_MEMORY_READ | HV_MEMORY_WRITE));
        CHECK_HV(hv_vm_unmap(g + 4096, 4096));
        CHECK_HV_EQ(hv_vm_unmap(g + 4096, 4096), HV_BAD_ARGUMENT);
        CHECK_HV(hv_vm_unmap(g, 4096));
        CHECK_HV(hv_vm_unmap(g + 2 * 4096, 4096));
    }

    CHECK_HV(hv_vm_deallocate(mem, kSize));
}

/* ------------------------------------------------------------------ */
/* 4. vCPU lifecycle, registers, MSRs, fpstate                          */
/* ------------------------------------------------------------------ */

typedef struct wrong_thread_ctx {
    hv_vcpuid_t vcpu;
    hv_return_t read_rc;
    hv_return_t run_rc;
    hv_return_t destroy_rc;
} wrong_thread_ctx_t;

static void *wrong_thread_fn(void *arg)
{
    wrong_thread_ctx_t *ctx = arg;
    uint64_t v = 0;

    ctx->read_rc = hv_vcpu_read_register(ctx->vcpu, HV_X86_RAX, &v);
    ctx->run_rc = hv_vcpu_run(ctx->vcpu);
    ctx->destroy_rc = hv_vcpu_destroy(ctx->vcpu);
    return NULL;
}

static void test_vcpu_registers(void)
{
    hv_vcpuid_t vcpu = 0, vcpu2 = 0;
    uint64_t v = 0;
    uint8_t fp[16384] __attribute__((aligned(64)));

    printf("-- vCPU lifecycle and architectural registers\n");

    CHECK_HV(hv_vcpu_create(&vcpu, HV_VCPU_DEFAULT));
    CHECK_HV_EQ(hv_vcpu_create(&vcpu2, (hv_vcpu_options_t)(1ull << 63)),
                HV_BAD_ARGUMENT);
    CHECK_HV(hv_vcpu_create(&vcpu2, HV_VCPU_DEFAULT));
    CHECK(vcpu != vcpu2);
    CHECK_HV(hv_vcpu_destroy(vcpu2));

    /* General-purpose registers, RIP and RFLAGS round trip. */
    for (int r = HV_X86_RIP; r <= HV_X86_R15; r++) {
        uint64_t want = 0x1111000000000000ull + (uint64_t)r * 0x10101ull;
        CHECK_HV(hv_vcpu_write_register(vcpu, (hv_x86_reg_t)r, want));
        CHECK_HV(hv_vcpu_read_register(vcpu, (hv_x86_reg_t)r, &v));
        CHECK_EQ(v, want);
    }

    /* Segment selectors. */
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_CS, 0x8));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_CS, &v));
    CHECK_EQ(v, 0x8);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_SS, 0x10));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_SS, &v));
    CHECK_EQ(v, 0x10);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_DS, 0x10));
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_ES, 0x10));
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_FS, 0x23));
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_GS, 0x2b));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_FS, &v));
    CHECK_EQ(v, 0x23);
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_GS, &v));
    CHECK_EQ(v, 0x2b);

    /* Descriptor-table bases and limits. */
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_GDT_BASE, 0x40002000ull));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_GDT_BASE, &v));
    CHECK_EQ(v, 0x40002000ull);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_GDT_LIMIT, 0x3f));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_GDT_LIMIT, &v));
    CHECK_EQ(v, 0x3f);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_IDT_BASE, 0x40003000ull));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_IDT_BASE, &v));
    CHECK_EQ(v, 0x40003000ull);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_IDT_LIMIT, 0x7ff));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_IDT_LIMIT, &v));
    CHECK_EQ(v, 0x7ff);

    /* LDT / TR selectors and TSS descriptors. */
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_LDTR, 0x18));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_LDTR, &v));
    CHECK_EQ(v, 0x18);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_TR, 0x20));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_TR, &v));
    CHECK_EQ(v, 0x20);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_TSS_BASE, 0x40004000ull));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_TSS_BASE, &v));
    CHECK_EQ(v, 0x40004000ull);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_TSS_LIMIT, 0x67));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_TSS_LIMIT, &v));
    CHECK_EQ(v, 0x67);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_TSS_AR, 0x8b));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_TSS_AR, &v));
    CHECK_EQ(v, 0x8b);

    /* Control registers (CR1 is software-only on this backend). */
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_CR0, 0x80000001ull));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_CR0, &v));
    CHECK_EQ(v, 0x80000001ull);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_CR1, 0x1234));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_CR1, &v));
    CHECK_EQ(v, 0x1234);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_CR2, 0xdeadbeefull));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_CR2, &v));
    CHECK_EQ(v, 0xdeadbeefull);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_CR3, 0x40002000ull));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_CR3, &v));
    CHECK_EQ(v, 0x40002000ull);
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_CR4, 0x20));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_CR4, &v));
    CHECK_EQ(v, 0x20);

    /* Debug registers; DR4/DR5 alias DR6/DR7 as on x86. */
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_DR0, 0x1111));
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_DR1, 0x2222));
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_DR2, 0x3333));
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_DR3, 0x4444));
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_DR6, 0xffff0ff0ull));
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_DR7, 0x400));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_DR0, &v));
    CHECK_EQ(v, 0x1111);
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_DR3, &v));
    CHECK_EQ(v, 0x4444);
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_DR4, &v));
    CHECK_EQ(v, 0xffff0ff0ull);
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_DR5, &v));
    CHECK_EQ(v, 0x400);
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_DR7, &v));
    CHECK_EQ(v, 0x400);

    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_TPR, 0x10));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_TPR, &v));
    CHECK_EQ(v, 0x10);

    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_XCR0, 1));
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_XCR0, &v));
    CHECK_EQ(v, 1);

    /* Out-of-range selectors and null outputs are rejected. */
    CHECK_HV_EQ(hv_vcpu_read_register(vcpu, HV_X86_REGISTERS_MAX, &v),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_write_register(vcpu, HV_X86_REGISTERS_MAX, 0),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_read_register(vcpu, HV_X86_RAX, NULL),
                HV_BAD_ARGUMENT);

    /* Register access must be done by the owning thread. */
    {
        pthread_t th;
        wrong_thread_ctx_t ctx;

        memset(&ctx, 0, sizeof(ctx));
        ctx.vcpu = vcpu;
        CHECK(pthread_create(&th, NULL, wrong_thread_fn, &ctx) == 0);
        pthread_join(th, NULL);
        CHECK_HV_EQ(ctx.read_rc, HV_BAD_ARGUMENT);
        CHECK_HV_EQ(ctx.run_rc, HV_BAD_ARGUMENT);
        CHECK_HV_EQ(ctx.destroy_rc, HV_BAD_ARGUMENT);
    }

    /* FP/SIMD state: a buffer large enough for the host XSAVE area. */
    memset(fp, 0, sizeof(fp));
    CHECK_HV(hv_vcpu_read_fpstate(vcpu, fp, sizeof(fp)));
    CHECK_HV(hv_vcpu_write_fpstate(vcpu, fp, sizeof(fp)));
    CHECK_HV_EQ(hv_vcpu_read_fpstate(vcpu, fp, 16), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_write_fpstate(vcpu, fp, 16), HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_read_fpstate(vcpu, NULL, sizeof(fp)),
                HV_BAD_ARGUMENT);

    /* MSR round trips. */
    CHECK_HV(hv_vcpu_write_msr(vcpu, 0xc0000081u, 0x0013000800000000ull));
    CHECK_HV(hv_vcpu_read_msr(vcpu, 0xc0000081u, &v));
    CHECK_EQ(v, 0x0013000800000000ull);
    CHECK_HV(hv_vcpu_write_msr(vcpu, 0xc0000082u, 0x40000100ull));
    CHECK_HV(hv_vcpu_read_msr(vcpu, 0xc0000082u, &v));
    CHECK_EQ(v, 0x40000100ull);
    CHECK_HV(hv_vcpu_write_msr(vcpu, 0xc0000083u, 0x40000200ull));
    CHECK_HV(hv_vcpu_read_msr(vcpu, 0xc0000083u, &v));
    CHECK_EQ(v, 0x40000200ull);
    CHECK_HV(hv_vcpu_write_msr(vcpu, 0xc0000084u, 0x47700ull));
    CHECK_HV(hv_vcpu_read_msr(vcpu, 0xc0000084u, &v));
    CHECK_EQ(v, 0x47700ull);
    CHECK_HV(hv_vcpu_write_msr(vcpu, 0xc0000102u, 0x123456789ull));
    CHECK_HV(hv_vcpu_read_msr(vcpu, 0xc0000102u, &v));
    CHECK_EQ(v, 0x123456789ull);

    /* FS/GS base: MSR and VMCS views stay in sync. */
    CHECK_HV(hv_vcpu_write_msr(vcpu, 0xc0000100u, 0x1122334455667788ull));
    CHECK_HV(hv_vcpu_read_msr(vcpu, 0xc0000100u, &v));
    CHECK_EQ(v, 0x1122334455667788ull);
    CHECK_HV(hv_vmx_vcpu_read_vmcs(vcpu, VMCS_GUEST_FS_BASE, &v));
    CHECK_EQ(v, 0x1122334455667788ull);
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_GS_BASE,
                                    0x8877665544332211ull));
    CHECK_HV(hv_vcpu_read_msr(vcpu, 0xc0000101u, &v));
    CHECK_EQ(v, 0x8877665544332211ull);

    /* Native MSR enable: supported MSRs succeed, unknown ones do not. */
    CHECK_HV(hv_vcpu_enable_native_msr(vcpu, 0xc0000081u, true));
    CHECK_HV_EQ(hv_vcpu_enable_native_msr(vcpu, 0xdeadbeefu, true),
                HV_UNSUPPORTED);
    CHECK_HV(hv_vcpu_enable_native_msr(vcpu, 0xc0000081u, false));

    /* Managed MSR APIs and deprecated flush are not backed by KVM. */
    CHECK_HV_EQ(hv_vcpu_enable_managed_msr(vcpu, 0xc0000081u, true),
                HV_UNSUPPORTED);
    CHECK_HV_EQ(hv_vcpu_set_msr_access(vcpu, 0xc0000081u,
                                       HV_MSR_READ | HV_MSR_WRITE),
                HV_UNSUPPORTED);
    CHECK_HV_EQ(hv_vcpu_set_msr_access(vcpu, 0xc0000081u, 0xff),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vcpu_flush(vcpu), HV_UNSUPPORTED);
    CHECK_HV(hv_vcpu_invalidate_tlb(vcpu));

    /* MSR TSC sync and relative offset. */
    CHECK_HV(hv_vm_sync_tsc(0x100000000ull));
    CHECK_HV(hv_vcpu_read_msr(vcpu, 0x10u, &v));
    CHECK(v >= 0x100000000ull);
    CHECK_HV(hv_vcpu_set_tsc_relative(vcpu, 0x200000000ll));
    CHECK_HV(hv_vcpu_read_msr(vcpu, 0x10u, &v));
    CHECK(v >= 0x200000000ull);

    /* VMX capabilities: KVM exposes the host VMX capability MSRs. */
    CHECK_HV(hv_vmx_read_capability(HV_VMX_CAP_BASIC, &v));
    CHECK(v != 0);
    CHECK_HV(hv_vmx_read_capability(HV_VMX_CAP_PINBASED, &v));
    CHECK(v != 0);
    CHECK_HV(hv_vmx_read_capability(HV_VMX_CAP_PROCBASED, &v));
    CHECK(v != 0);
    CHECK_HV(hv_vmx_read_capability(HV_VMX_CAP_PROCBASED2, &v));
    CHECK_HV(hv_vmx_read_capability(HV_VMX_CAP_ENTRY, &v));
    CHECK_HV(hv_vmx_read_capability(HV_VMX_CAP_EXIT, &v));
    CHECK_HV(hv_vmx_read_capability(HV_VMX_CAP_MISC, &v));
    CHECK_HV(hv_vmx_read_capability(HV_VMX_CAP_CR0_FIXED0, &v));
    CHECK_HV(hv_vmx_read_capability(HV_VMX_CAP_CR4_FIXED0, &v));
    CHECK_HV(hv_vmx_read_capability(HV_VMX_CAP_EPT_VPID_CAP, &v));
    CHECK_HV(hv_vmx_read_capability(HV_VMX_CAP_PREEMPTION_TIMER, &v));
    CHECK_HV_EQ(hv_vmx_read_capability((hv_vmx_capability_t)99, &v),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vmx_read_capability(HV_VMX_CAP_BASIC, NULL),
                HV_BAD_ARGUMENT);

    CHECK_HV(hv_vmx_get_msr_info(HV_VMX_INFO_MSR_IA32_ARCH_CAPABILITIES, &v));
    CHECK_HV_EQ(hv_vmx_get_msr_info((hv_vmx_msr_info_t)99, &v),
                HV_UNSUPPORTED);

    /* VMCS field access: guest state, control shadow, read-only exits. */
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_CS, 0x8));
    CHECK_HV(hv_vmx_vcpu_read_vmcs(vcpu, VMCS_GUEST_CS, &v));
    CHECK_EQ(v, 0x8);
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_CS_BASE, 0x40000000ull));
    CHECK_HV(hv_vmx_vcpu_read_vmcs(vcpu, VMCS_GUEST_CS_BASE, &v));
    CHECK_EQ(v, 0x40000000ull);
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_CS_LIMIT, 0xffffffffull));
    CHECK_HV(hv_vmx_vcpu_read_vmcs(vcpu, VMCS_GUEST_CS_LIMIT, &v));
    CHECK_EQ(v, 0xffffffffull);
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_CS_AR, 0xa09b));
    CHECK_HV(hv_vmx_vcpu_read_vmcs(vcpu, VMCS_GUEST_CS_AR, &v));
    CHECK_EQ(v, 0xa09b);
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_TR_LIMIT, 0x67));
    CHECK_HV(hv_vmx_vcpu_read_vmcs(vcpu, VMCS_GUEST_TR_LIMIT, &v));
    CHECK_EQ(v, 0x67);
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_GDTR_LIMIT, 0x3f));
    CHECK_HV(hv_vmx_vcpu_read_vmcs(vcpu, VMCS_GUEST_GDTR_LIMIT, &v));
    CHECK_EQ(v, 0x3f);

    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_CTRL_PIN_BASED, 0x16));
    CHECK_HV(hv_vmx_vcpu_read_vmcs(vcpu, VMCS_CTRL_PIN_BASED, &v));
    CHECK_EQ(v, 0x16);
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_CTRL_CPU_BASED, 0x1234));
    CHECK_HV(hv_vmx_vcpu_read_vmcs(vcpu, VMCS_CTRL_CPU_BASED, &v));
    CHECK_EQ(v, 0x1234);

    CHECK_HV_EQ(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_RO_EXIT_REASON, 0),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vmx_vcpu_read_vmcs(vcpu, 0x1234u, &v),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vmx_vcpu_write_vmcs(vcpu, 0x1234u, 0),
                HV_BAD_ARGUMENT);

    {
        uint64_t a0 = 0, a1 = 0;
        CHECK_HV(hv_vmx_vcpu_get_cap_write_vmcs(vcpu, VMCS_GUEST_RIP,
                                                &a0, &a1));
        CHECK_EQ(a0, 0);
        CHECK_HV_EQ(hv_vmx_vcpu_get_cap_write_vmcs(vcpu, 0x1234u, &a0, &a1),
                    HV_BAD_ARGUMENT);
    }

    /* Shadow VMCS is a VMX feature KVM cannot expose. */
    CHECK_HV_EQ(hv_vmx_vcpu_read_shadow_vmcs(vcpu, 0x800, &v),
                HV_UNSUPPORTED);
    CHECK_HV_EQ(hv_vmx_vcpu_write_shadow_vmcs(vcpu, 0x800, 0),
                HV_UNSUPPORTED);
    CHECK_HV_EQ(hv_vmx_vcpu_set_shadow_access(vcpu, 0x800, 0xff),
                HV_BAD_ARGUMENT);
    CHECK_HV_EQ(hv_vmx_vcpu_set_shadow_access(vcpu, 0x800,
                                              HV_SHADOW_VMCS_READ),
                HV_UNSUPPORTED);

    /* APIC-related control entry points that need no vCPU state. */
    CHECK_HV(hv_vcpu_apic_ctrl(vcpu, HV_APIC_CTRL_DEFAULT));
    CHECK_HV_EQ(hv_vcpu_apic_ctrl(vcpu,
                                  HV_APIC_CTRL_EOI_ICR_TPR |
                                  HV_APIC_CTRL_GUEST_IDLE),
                HV_UNSUPPORTED);
    CHECK_HV(hv_vcpu_apic_lsc_invalidate(vcpu));
    CHECK_HV(hv_vcpu_apic_lsc_enter_r32(vcpu, true, 0x40000000ull, 5, 0x8,
                                        HV_X86_RAX, NULL, 0));
    CHECK_HV(hv_vcpu_apic_lsc_enter_imm32(vcpu, 0x40000000ull, 5, 0x8,
                                          0x1234, NULL, 0));
    CHECK_HV_EQ(hv_vcpu_apic_lsc_enter_r32(vcpu, true, 0, 0, 0,
                                           HV_X86_RAX, NULL, 3),
                HV_BAD_ARGUMENT);

    CHECK_HV(hv_vcpu_destroy(vcpu));
}

/* ------------------------------------------------------------------ */
/* 5. real guest execution                                              */
/* ------------------------------------------------------------------ */

#define GUEST_PML4_OFF   0x2000
#define GUEST_PDPT_OFF   0x3000
#define GUEST_PD_OFF     0x4000
#define GUEST_MEM_SIZE   (1u << 16)
#define GUEST_2M         0x200000ull

static void setup_long_mode_memory(void *mem, hv_gpaddr_t gpa)
{
    uint64_t *pml4 = (uint64_t *)((char *)mem + GUEST_PML4_OFF);
    uint64_t *pdpt = (uint64_t *)((char *)mem + GUEST_PDPT_OFF);
    uint64_t *pd = (uint64_t *)((char *)mem + GUEST_PD_OFF);

    memset(pml4, 0, 4096);
    memset(pdpt, 0, 4096);
    memset(pd, 0, 4096);

    /* Identity-map 0x40000000..0x7FFFFFFF with 2 MiB pages. */
    pml4[0] = (gpa + GUEST_PDPT_OFF) | 0x3ull;
    pdpt[1] = (gpa + GUEST_PD_OFF) | 0x3ull;
    for (int i = 0; i < 512; i++)
        pd[i] = (0x40000000ull + (uint64_t)i * GUEST_2M) | 0x83ull;
}

static void write_seg(hv_vcpuid_t vcpu, uint32_t sel_field, uint32_t base_field,
                      uint32_t limit_field, uint32_t ar_field,
                      uint16_t selector, uint64_t base, uint32_t limit,
                      uint32_t ar)
{
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, sel_field, selector));
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, base_field, base));
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, limit_field, limit));
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, ar_field, ar));
}

static void test_guest_execution(void)
{
    void *mem = NULL;
    hv_vcpuid_t vcpu = 0;
    uint64_t v = 0;
    uint64_t token = 0;
    uint64_t exec_time = 0;
    uint64_t idle_time = 0;
    hv_vm_exitinfo_t exit_code = 0;
    const hv_gpaddr_t kGpa = 0x40000000ull;
    const uint32_t kCsAr = 0xa09bull;   /* present, code, readable, L=1, G=1 */
    const uint32_t kDataAr = 0xc093ull; /* present, data, RW, DB=1, G=1 */

    printf("-- guest execution (x86_64 long mode)\n");

    CHECK_HV(hv_vm_allocate(&mem, GUEST_MEM_SIZE, HV_ALLOCATE_DEFAULT));
    if (mem == NULL)
        return;
    memset(mem, 0, GUEST_MEM_SIZE);

    memcpy(mem, kGuestHelloX86Code, GUEST_HELLO_X86_SIZE);
    setup_long_mode_memory(mem, kGpa);

    CHECK_HV(hv_vm_map((hv_uvaddr_t)mem, kGpa, GUEST_MEM_SIZE,
                       HV_MEMORY_READ | HV_MEMORY_WRITE | HV_MEMORY_EXEC));

    CHECK_HV(hv_vcpu_create(&vcpu, HV_VCPU_DEFAULT));

    /* Long-mode guest state: paging on, PAE, EFER.LME, 64-bit code segment. */
    write_seg(vcpu, VMCS_GUEST_CS, VMCS_GUEST_CS_BASE, VMCS_GUEST_CS_LIMIT,
              VMCS_GUEST_CS_AR, 0x8, 0, 0xffffffffu, kCsAr);
    write_seg(vcpu, VMCS_GUEST_DS, VMCS_GUEST_DS_BASE, VMCS_GUEST_DS_LIMIT,
              VMCS_GUEST_DS_AR, 0x10, 0, 0xffffffffu, kDataAr);
    write_seg(vcpu, VMCS_GUEST_ES, VMCS_GUEST_ES_BASE, VMCS_GUEST_ES_LIMIT,
              VMCS_GUEST_ES_AR, 0x10, 0, 0xffffffffu, kDataAr);
    write_seg(vcpu, VMCS_GUEST_FS, VMCS_GUEST_FS_BASE, VMCS_GUEST_FS_LIMIT,
              VMCS_GUEST_FS_AR, 0x10, 0, 0xffffffffu, kDataAr);
    write_seg(vcpu, VMCS_GUEST_GS, VMCS_GUEST_GS_BASE, VMCS_GUEST_GS_LIMIT,
              VMCS_GUEST_GS_AR, 0x10, 0, 0xffffffffu, kDataAr);
    write_seg(vcpu, VMCS_GUEST_SS, VMCS_GUEST_SS_BASE, VMCS_GUEST_SS_LIMIT,
              VMCS_GUEST_SS_AR, 0x10, 0, 0xffffffffu, kDataAr);

    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_GDTR_BASE, 0));
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_GDTR_LIMIT, 0xffff));
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_IDTR_BASE, 0));
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_IDTR_LIMIT, 0xffff));

    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_CR3,
                                    kGpa + GUEST_PML4_OFF));
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_CR4, 0x20));
    CHECK_HV(hv_vcpu_write_msr(vcpu, 0xc0000080u, 0x100ull)); /* LME */
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_CR0, 0x80000001ull));
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_RIP, kGpa));
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_RSP, kGpa + 0xf000));
    CHECK_HV(hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_RFLAGS, 2));
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_RAX, 0));
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_RBX, 0));
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_RCX, 0));
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_RDX, 0));
    /* Task priority is eight bits; it must survive a run (LAPIC/CR8). */
    CHECK_HV(hv_vcpu_write_register(vcpu, HV_X86_TPR, 0x10));

    CHECK_HV(hv_vcpu_run(vcpu));

    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_TPR, &v));
    CHECK_EQ(v, 0x10);

    CHECK_HV(hv_vmx_vcpu_read_vmcs(vcpu, VMCS_RO_EXIT_REASON, &v));
    printf("   exit reason: %llu\n", (unsigned long long)v);
    CHECK_EQ(v, VMX_REASON_EPT_VIOLATION);
    CHECK_HV(hv_vmx_vcpu_read_vmcs(vcpu, VMCS_GUEST_PHYSICAL_ADDRESS, &v));
    printf("   guest physical address: 0x%llx\n", (unsigned long long)v);
    CHECK_EQ(v, GUEST_UNMAPPED_ADDR);
    CHECK_HV(hv_vmx_vcpu_read_vmcs(vcpu, VMCS_RO_EXIT_QUALIFIC, &v));
    /* EPT violation qualification: bit 0 read, bit 1 write, bit 2 execute. */
    CHECK((v & 0x7ull) != 0);

    /* The guest's register state has been refreshed. */
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_RAX, &v));
    CHECK_EQ(v, GUEST_TOKEN_VALUE);
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_RBX, &v));
    CHECK_EQ(v, GUEST_TOKEN_ADDR);
    CHECK_HV(hv_vcpu_read_register(vcpu, HV_X86_RCX, &v));
    CHECK_EQ(v, GUEST_UNMAPPED_ADDR);

    /* The token really appeared in the mapped guest memory. */
    memcpy(&token, (char *)mem + (GUEST_TOKEN_ADDR - kGpa), sizeof(token));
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

    CHECK_HV(hv_vcpu_get_exec_time(vcpu, &exec_time));
    CHECK(exec_time > 0);
    CHECK_HV(hv_vcpu_get_idle_time(vcpu, &idle_time));
    {
        uint32_t vmx_status = 0;
        CHECK_HV(hv_vcpu_vmx_status(vcpu, &vmx_status));
        CHECK_EQ(vmx_status, 0);
    }
    CHECK_HV(hv_vcpu_exit_info(vcpu, &exit_code));
    CHECK_EQ(exit_code, HV_VM_EXITINFO_VMX);

    /* run_until with a finite deadline is not exposed by KVM. */
    CHECK_HV_EQ(hv_vcpu_run_until(vcpu, 1), HV_UNSUPPORTED);

    /* APIC state round trips when KVM's in-kernel irqchip is available. */
    {
        hv_ioapic_state_ext_t ioapic;
        hv_apic_state_ext_t apic;

        memset(&ioapic, 0, sizeof(ioapic));
        ioapic.version = HV_IOAPIC_STATE_EXT_VER;
        if (hv_vm_ioapic_get_state(&ioapic) == HV_SUCCESS) {
            g_pass++;
            hv_ioapic_state_ext_t saved = ioapic;
            CHECK_HV(hv_vm_ioapic_put_state(&saved));
            CHECK_HV(hv_vm_ioapic_assert_irq(2));
            CHECK_HV(hv_vm_ioapic_deassert_irq(2));
            CHECK_HV(hv_vm_ioapic_pulse_irq(2));
            CHECK_HV(hv_vm_atpic_assert_irq(0));
            CHECK_HV(hv_vm_atpic_deassert_irq(0));
            uint32_t ioreg = 0;
            CHECK_HV(hv_vm_ioapic_read(0xfec00000ull, &ioreg));
        } else {
            SKIP("no in-kernel IOAPIC");
        }

        memset(&apic, 0, sizeof(apic));
        apic.version = HV_APIC_STATE_EXT_VER;
        if (hv_vcpu_apic_get_state(vcpu, &apic) == HV_SUCCESS) {
            g_pass++;
            hv_apic_state_ext_t saved_apic = apic;
            uint32_t tpr = 0;

            CHECK_HV(hv_vcpu_apic_put_state(vcpu, &saved_apic));
            CHECK_HV(hv_vcpu_apic_read(vcpu, 0x80, &tpr));
            CHECK_HV(hv_vcpu_apic_write(vcpu, 0x80, 0, &(bool){ false }));
            CHECK_HV(hv_vm_lapic_set_intr(vcpu, 0x30, HV_APIC_EDGE_TRIGGER));
        } else {
            SKIP("no in-kernel LAPIC");
        }
    }

    CHECK_HV(hv_vcpu_destroy(vcpu));
    CHECK_HV(hv_vm_unmap(kGpa, GUEST_MEM_SIZE));
    CHECK_HV(hv_vm_deallocate(mem, GUEST_MEM_SIZE));
}

/* ------------------------------------------------------------------ */

int main(void)
{
    hv_return_t rc;

    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    printf("Hypervisor.framework x86_64 test suite\n");
    printf("======================================\n");

    test_before_create();

    rc = hv_vm_create(HV_VM_DEFAULT);
    if (rc != HV_SUCCESS) {
        printf("-- no hypervisor backend (hv_vm_create -> 0x%x)\n",
               (unsigned)rc);
        if (rc == HV_NO_DEVICE)
            printf("   this host has no /dev/kvm: contract-only run\n");
        g_skip++;
    } else {
        printf("-- backend available (hv_vm_create OK)\n");
        g_pass++;

        test_vm_lifecycle();
        test_guest_memory();
        test_vcpu_registers();
        test_guest_execution();

        CHECK_HV(hv_vm_destroy());
    }

    printf("\n======================================\n");
    printf("passed: %d   failed: %d   skipped: %d\n", g_pass, g_fail, g_skip);

    return g_fail == 0 ? 0 : 1;
}
