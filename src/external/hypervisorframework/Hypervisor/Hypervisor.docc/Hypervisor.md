# ``Hypervisor``

A from-scratch, signature-compatible implementation of Apple's
Hypervisor.framework for the arm64 API surface, backed by Linux KVM.

## Overview

Apple's Hypervisor.framework lets a userspace process drive hardware
virtualization: create a VM, map guest physical memory, run vCPUs, and service
exits. On macOS the framework is a thin shim over the XNU kernel's `hv_*`
syscalls. This project reimplements that same API surface with a pluggable
backend so the identical client code works on Linux, where the hypervisor is
`/dev/kvm`.

The intended consumer is Darwin-on-Linux (Darling) and any VMM that already
speaks the arm64 `hv_*` API.

### API surface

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

- **macOS (`src/backend/hv_backend_macos.c`)** — a conformance harness. macOS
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
`HV_NO_DEVICE` for VM creation. On arm64 Linux with `/dev/kvm` it additionally
creates a VM, maps guest memory, runs a real AArch64 guest, and verifies the
guest's side effects in memory.

## Topics

### Essentials

- ``hv_vm_create``
- ``hv_vcpu_create``
- ``hv_vcpu_run``