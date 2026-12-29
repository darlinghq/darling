/*
 * hv_types.h — Hypervisor.framework x86_64 public API (portable reimplementation)
 *
 * Scalar types, option flags, I/O-notifier message layout and VM-exit
 * information codes for the x86_64 slice.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_TYPES__
#define HVF_HV_TYPES__

#if defined(__x86_64__)

#include <Hypervisor/hv_base.h>

/*
 * The Apple header obtains the Mach IPC types from the system headers.
 * Include the real ones when they are available (macOS, Darling); on Linux
 * provide minimal definitions with the same x86_64 layout so that
 * hv_ion_message_t stays ABI-compatible.
 */
#if defined(__APPLE__)
#  if defined(__has_include)
#    if __has_include(<mach/mach_port.h>)
#      include <mach/mach_port.h>
#      define HVF_HAVE_MACH_PORT_T 1
#    endif
#    if __has_include(<mach/message.h>)
#      include <mach/message.h>
#      define HVF_HAVE_MACH_MSG_T 1
#    endif
#  else
#    include <mach/mach_port.h>
#    include <mach/message.h>
#    define HVF_HAVE_MACH_PORT_T 1
#    define HVF_HAVE_MACH_MSG_T 1
#  endif
#endif

#if !defined(HVF_HAVE_MACH_PORT_T) && !defined(_MACH_PORT_H_) && \
    !defined(_MACH_MACH_TYPES_H_)
typedef unsigned int mach_port_t;
#endif

#if !defined(HVF_HAVE_MACH_MSG_T) && !defined(_MACH_MESSAGE_H_)
typedef struct {
    uint32_t msgh_bits;
    uint32_t msgh_size;
    mach_port_t msgh_remote_port;
    mach_port_t msgh_local_port;
    uint32_t msgh_voucher_port;
    int32_t msgh_id;
} mach_msg_header_t;

typedef struct {
    uint32_t msgh_trailer_type;
    uint32_t msgh_trailer_size;
} mach_msg_trailer_t;
#endif

HV_EXTERN_C_BEGIN

/* Hypervisor capability identifiers, queried with hv_capability(). */
enum {
    HV_CAP_VCPUMAX = 0,
    HV_CAP_ADDRSPACEMAX = 1,
};

typedef uint64_t hv_capability_t;

/* Guest address space identifier. */
enum {
    HV_VM_SPACE_DEFAULT = 0ull,
};

typedef unsigned hv_vm_space_t;

/* Options for hv_vm_create(). */
enum {
    HV_VM_DEFAULT = (0ull << 0),
    HV_VM_SPECIFY_MITIGATIONS = (1ull << 0),
    HV_VM_MITIGATION_A_ENABLE = (1ull << 1),
    HV_VM_MITIGATION_B_ENABLE = (1ull << 2),
    HV_VM_MITIGATION_C_ENABLE = (1ull << 3),
    HV_VM_MITIGATION_D_ENABLE = (1ull << 4),
    HV_VM_MITIGATION_E_ENABLE = (1ull << 6),
    HV_VM_ACCEL_APIC = UINT64_C(1) << 10,
};

typedef uint64_t hv_vm_options_t;

/* Options for hv_vcpu_create(). */
enum {
    HV_VCPU_DEFAULT = 0ull,
    HV_VCPU_ACCEL_RDPMC = (1ull << 0),
    HV_VCPU_TSC_RELATIVE = (1ull << 1),
};

typedef uint64_t hv_vcpu_options_t;

/* Guest memory permissions passed to hv_vm_map() and hv_vm_protect(). */
enum {
    HV_MEMORY_READ = (1ull << 0),
    HV_MEMORY_WRITE = (1ull << 1),
    HV_MEMORY_EXEC = (1ull << 2),
    HV_MEMORY_UEXEC = (1ull << 3),
    HV_MEMORY_MAXPROT = (1ull << 4),
    HV_MEMORY_MAXPROT_READ = (1ull << 5),
    HV_MEMORY_MAXPROT_WRITE = (1ull << 6),
    HV_MEMORY_MAXPROT_EXEC = (1ull << 7),
    HV_MEMORY_MAXPROT_UEXEC = (1ull << 8),
};

typedef uint64_t hv_memory_flags_t;

/* Guest access permissions for managed MSRs. */
enum {
    HV_MSR_NONE = 0,
    HV_MSR_READ = (1u << 0),
    HV_MSR_WRITE = (1u << 1),
};

typedef uint32_t hv_msr_flags_t;

/*
 * Options for hv_vm_add_pio_notifier(). The numeric values mirror the
 * kernel's kHV_ION_* flags (NONE=0, ANY_VALUE=2, ANY_SIZE=4, EXIT_FULL=8).
 */
enum {
    HV_ION_NONE = 0u,
    HV_ION_ANY_VALUE = (1u << 1),
    HV_ION_ANY_SIZE = (1u << 2),
    HV_ION_EXIT_FULL = (1u << 3),
};

typedef uint32_t hv_ion_flags_t;

/* Mach message delivered when a PIO notifier matches an I/O access. */
typedef struct {
    mach_msg_header_t header;
    uint64_t addr;
    uint64_t size;
    uint64_t value;
    mach_msg_trailer_t trailer;
} hv_ion_message_t;

/* vCPU identifier. */
typedef unsigned hv_vcpuid_t;

/* User virtual address. */
typedef const void *hv_uvaddr_t;

/* Guest physical address. */
typedef uint64_t hv_gpaddr_t;

/* Additional VM-exit information kinds. */
typedef uint32_t hv_vm_exitinfo_t;

enum {
    HV_VM_EXITINFO_VMX = 1,
    HV_VM_EXITINFO_INIT_AP = 2,
    HV_VM_EXITINFO_STARTUP_AP = 3,
    HV_VM_EXITINFO_IOAPIC_EOI = 4,
    HV_VM_EXITINFO_INJECT_EXCP = 5,
    HV_VM_EXITINFO_SMI = 6,
    HV_VM_EXITINFO_APIC_ACCESS_READ = 7,
};

/* Virtual local APIC behavior flags. */
typedef uint64_t hv_apic_ctrl_t;

enum {
    HV_APIC_CTRL_DEFAULT = 0,
    HV_APIC_CTRL_EOI_ICR_TPR = UINT64_C(1) << 0,
    HV_APIC_CTRL_GUEST_IDLE = UINT64_C(1) << 1,
    HV_APIC_CTRL_NO_TIMER = UINT64_C(1) << 2,
    HV_APIC_CTRL_IOAPIC_EOI = UINT64_C(1) << 3,
};

/* Local APIC vector-table groups. */
typedef uint32_t hv_apic_lvt_flavor_t;

enum {
    HV_APIC_LVT_FLAVOR_TIMER = 1,
};

/* Interrupt trigger modes accepted by hv_vm_lapic_set_intr(). */
typedef uint32_t hv_apic_intr_trigger_t;

enum {
    HV_APIC_EDGE_TRIGGER = 0,
    HV_APIC_EDGE_TRIGGER_AEOI = 1,
    HV_APIC_LEVEL_TRIGGER = 2,
};

HV_EXTERN_C_END

#ifdef HVF_HAVE_MACH_PORT_T
#undef HVF_HAVE_MACH_PORT_T
#endif
#ifdef HVF_HAVE_MACH_MSG_T
#undef HVF_HAVE_MACH_MSG_T
#endif

#endif /* __x86_64__ */

#endif /* HVF_HV_TYPES__ */
