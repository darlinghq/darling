# ``Hypervisor``

A from-scratch, signature-compatible implementation of Apple's
Hypervisor.framework for the arm64 and x86_64 API surfaces, backed by Linux
KVM.

## Overview

Apple's Hypervisor.framework lets a userspace process drive hardware
virtualization: create a VM, map guest physical memory, run vCPUs, and service
exits. On macOS the framework is a thin shim over the XNU kernel's `hv_*`
syscalls. This project reimplements that same API surface with a pluggable
backend so the identical client code works on Linux, where the hypervisor is
`/dev/kvm`.

The intended consumer is Darwin-on-Linux (Darling) and any VMM that already
speaks Apple's `hv_*` API. Each slice exports exactly the functions Apple
declares for it: the arm64 headers and API on arm64, the x86_64 headers
(`hv.h`, `hv_vmx.h`, `hv_arch_x86.h`, `hv_arch_vmx.h`, `hv_intr.h`,
`hv_types.h`) and 81 functions on x86_64.

### API surface (arm64)

98 functions, matching Apple's declarations:

| Group | Contents |
|---|---|
| VM | `hv_vm_create`, `hv_vm_destroy`, `hv_vm_map`, `hv_vm_unmap`, `hv_vm_protect`, `hv_vm_allocate`, `hv_vm_deallocate`, `hv_vm_invalidate_tlb`, `hv_vm_get_max_vcpu_count` |
| vCPU | `hv_vcpu_create`, `hv_vcpu_destroy`, `hv_vcpu_run`, `hv_vcpus_exit`, GPR / SIMD-FP / system-register access, vtimer mask and offset, interrupt injection, execution time |
| GIC | `hv_gic_create`, `hv_gic_set_spi`, `hv_gic_send_msi`, distributor / redistributor / CPU-interface register access, geometry parameters, state snapshot |
| Config | `hv_vm_config_*`, `hv_vcpu_config_*`, `hv_gic_config_*` with reference-counted objects |

### Backends

- **Linux (`src/backend/hv_backend_linux.c`)** — the production backend. Maps
  each API group onto the KVM userspace ABI:

  | Framework | KVM |
  |---|---|
  | `hv_vm_create` | `KVM_CREATE_VM` |
  | `hv_vm_map` | `KVM_SET_USER_MEMORY_REGION` |
  | `hv_vcpu_create` | `KVM_CREATE_VCPU`, `KVM_ARM_VCPU_INIT` |
  | `hv_vcpu_run` | `KVM_RUN` |
  | `hv_vcpu_get/set_reg` | `KVM_GET/SET_ONE_REG` (`KVM_REG_ARM_CORE`) |
  | `hv_vcpu_get/set_sys_reg` | `KVM_GET/SET_ONE_REG` (`KVM_REG_ARM64_SYSREG`) |
  | `hv_vcpu_set_pending_interrupt` | `KVM_IRQ_LINE` |
  | `hv_gic_*` | `KVM_DEV_TYPE_ARM_VGIC_V3` device control |

- **Linux, x86_64 (`Hypervisor/hv_backend_linux_x86.c`)** — the KVM x86
  backend. Guest state is cached and applied through `KVM_SET_REGS` /
  `KVM_SET_SREGS` / `KVM_SET_XSAVE` / `KVM_SET_MSRS` before `KVM_RUN`;
  `KVM_RUN` exit reasons are translated into VMCS exit information; host VMX
  capability MSRs back `hv_vmx_read_capability`; an in-kernel irqchip backs
  the APIC entry points.

- **macOS (`Hypervisor/hv_backend_macos.c`)** — a conformance harness. macOS
  has no `/dev/kvm`, and this framework must not recurse into Apple's own
  hypervisor, so `hv_vm_create()` reports `HV_NO_DEVICE`. This backend exists
  so the framework builds, links and its API contract can be tested on macOS.

### System register encoding

Apple's `hv_sys_reg_t` values pack the architectural system-register encoding as
`(op0, op1, CRn, CRm, op2)` in bits `[15:0]`. That is byte-for-byte the layout
KVM uses for `KVM_REG_ARM64_SYSREG`, so translating a system register between
the two ABIs is a wrap, not a table lookup:

```c
#define KVM_REG_ARM64_SYSREG_ID(id) \
    (KVM_REG_ARM64 | KVM_REG_SIZE_U64 | KVM_REG_ARM64_SYSREG | (id))
```

### Testing

The test suite in `tests/` builds as an ordinary consumer — it includes only
`<Hypervisor/Hypervisor.h>` and links `-framework Hypervisor`.

```sh
make -f tests/Makefile test
```

On macOS this runs the contract and parameter-validation checks and reports
`HV_NO_DEVICE` for VM creation. On Linux with `/dev/kvm` it additionally
creates a VM, maps guest memory, runs a real guest (AArch64 or long-mode
x86_64, following the host architecture), and verifies the guest's side
effects in memory and the reported exit state.

## Topics

### Essentials

- ``hv_vm_create``
- ``hv_vcpu_create``
- ``hv_vcpu_run``