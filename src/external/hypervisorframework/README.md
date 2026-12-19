# Hypervisor.framework

A from-scratch, signature-compatible implementation of Apple's
**Hypervisor.framework** for the arm64 API surface, backed by **Linux KVM**.
Intended for Darwin-on-Linux ([Darling](https://www.darlinghq.org/)) and any
VMM that already speaks Apple's `hv_*` API.

The goal is API compatibility, not a reimplementation of Apple's kernel: client
code compiled against Apple's headers links and runs against this framework
unchanged.

```
┌──────────────────────────────────────────────┐
│ client (VMM / Darling / emulator)            │
│   #include <Hypervisor/Hypervisor.h>         │
└────────────────────┬─────────────────────────┘
                     │  hv_* API (98 functions)
┌────────────────────▼─────────────────────────┐
│ Hypervisor.framework (this project)          │
│   hv_core.c   lifecycle, config, registers   │
│   hv_gic.c    GICv3 public surface           │
└────────────┬──────────────────┬──────────────┘
             │                  │
   ┌─────────▼───────┐  ┌───────▼────────────────┐
   │ backend: KVM    │  │ backend: macOS harness  │
   │ /dev/kvm        │  │ (no /dev/kvm on macOS)  │
   └─────────────────┘  └────────────────────────┘
```

## Status

| Item | State |
|---|---|
| Public API surface | 98/98 functions implemented and exported |
| macOS build (`xcodebuild`) | Debug + Release **BUILD SUCCEEDED** |
| macOS tests (`xcodebuild test`) | 12 XCTest cases pass (1 skips: no `/dev/kvm`) |
| C test suite on macOS | 39 assertions pass (VM creation correctly reports `HV_NO_DEVICE`) |
| C test suite on arm64 Linux + KVM | **191 assertions pass, 0 failed, 0 skipped** — real VM, real guest execution |
| GICv3 device control | implemented on KVM's in-kernel vGICv3 |
| SME registers | returns `HV_UNSUPPORTED` (KVM does not expose SME via ONE_REG) |

## API surface

98 functions matching Apple's declarations:

| Group | Contents |
|---|---|
| VM | `hv_vm_create`, `hv_vm_destroy`, `hv_vm_map`, `hv_vm_unmap`, `hv_vm_protect`, `hv_vm_allocate`, `hv_vm_deallocate`, `hv_vm_invalidate_tlb`, `hv_vm_get_max_vcpu_count` |
| vCPU | `hv_vcpu_create`, `hv_vcpu_destroy`, `hv_vcpu_run`, `hv_vcpus_exit`, GPR / SIMD-FP / system-register access, vtimer mask and offset, interrupt injection, execution time |
| GIC | `hv_gic_create`, `hv_gic_set_spi`, `hv_gic_send_msi`, distributor / redistributor / CPU-interface register access, geometry parameters, state snapshot |
| Config | `hv_vm_config_*`, `hv_vcpu_config_*`, `hv_gic_config_*` (reference-counted objects) |

## Backends

### Linux / KVM (`Hypervisor/hv_backend_linux.c`)

| Framework | KVM |
|---|---|
| `hv_vm_create` | `KVM_CREATE_VM` |
| `hv_vm_map` / `unmap` / `protect` | `KVM_SET_USER_MEMORY_REGION` (+ `mprotect`) |
| `hv_vcpu_create` | `KVM_CREATE_VCPU`, `KVM_ARM_VCPU_INIT`, `mmap(kvm_run)` |
| `hv_vcpu_run` | `KVM_RUN` |
| `hv_vcpu_get/set_reg` | `KVM_GET/SET_ONE_REG`, `KVM_REG_ARM_CORE` |
| `hv_vcpu_get/set_sys_reg` | `KVM_GET/SET_ONE_REG`, `KVM_REG_ARM64_SYSREG` |
| `hv_vcpu_set_pending_interrupt` | `KVM_IRQ_LINE` |
| `hv_gic_*` | `KVM_DEV_TYPE_ARM_VGIC_V3` device-control API |

### macOS (`Hypervisor/hv_backend_macos.c`)

macOS has no `/dev/kvm`, and this framework must not recurse into Apple's own
hypervisor, so `hv_vm_create()` reports `HV_NO_DEVICE`. The backend exists so
the framework builds, links, and its API contract can be tested on macOS.

## Key implementation notes

### System registers need no translation table

Apple's `hv_sys_reg_t` packs the architectural system register as
`(op0, op1, CRn, CRm, op2)` in bits `[15:0]`, which is byte-for-byte the layout
KVM uses for `KVM_REG_ARM64_SYSREG`. Translation is a wrap:

```c
#define KVM_REG_ARM64_SYSREG_ID(id) \
    (KVM_REG_ARM64 | KVM_REG_SIZE_U64 | KVM_REG_ARM64_SYSREG | (id))
```

### Core-register offsets are not guessable

`struct kvm_regs` is `user_pt_regs` (272 bytes), then `sp_el1`, `elr_el1`,
`spsr[5]`, 8 bytes of padding, then `fp_regs`. So the SIMD vector file starts
at byte **336** (32-bit index **84**), and KVM counts core-register indices in
32-bit slots. Vector registers must be accessed as `KVM_REG_SIZE_U128`; `fpsr`
and `fpcr` as `KVM_REG_SIZE_U32` at indices 212/213. A size mismatch is
rejected with `EINVAL` (`core_reg_size_from_offset`, `arch/arm64/kvm/guest.c`).

### KVM vCPU ids cannot be reused

`kvm_vcpu_release()` only drops the KVM reference; the vCPU stays in
`kvm->vcpu_array` until `kvm_destroy_vcpus()` runs at VM teardown. Re-creating
a vCPU with the same id inside one VM therefore fails with `EEXIST`
(`virt/kvm/kvm_main.c`). The backend issues a **fresh** KVM vCPU id on every
`hv_vcpu_create`, and keeps the public `hv_vcpu_t` handle separate. Consequence:
a VM can only create as many vCPUs over its lifetime as `max_vcpus`, even if
earlier ones were destroyed — this matches KVM's own model, and QEMU behaves the
same way (it parks vCPUs rather than destroying them).

### SVE is not enabled

With SVE enabled, KVM refuses `KVM_REG_ARM_CORE` access to the V registers and
requires the SVE register interface instead. Apple's API exposes only the
128-bit Q view, so vCPUs are initialised without the SVE feature.

## Building

See [docs/BUILDING.md](docs/BUILDING.md). Short version:

```sh
# macOS: framework through the Xcode project
xcodebuild -project Hypervisor.xcodeproj -scheme Hypervisor \
           -configuration Release build

# Linux: shared library
cmake -S . -B build && cmake --build build --parallel
```

## Testing

```sh
make -f tests/Makefile test     # macOS or Linux
```

On macOS this runs the contract checks (`HV_NO_DEVICE` for VM creation).
On arm64 Linux with `/dev/kvm` it creates a VM, maps guest RAM, runs a real
AArch64 guest on a vCPU, and verifies the guest's side effects:

* the guest stores a 64-bit token into mapped RAM — the host reads it back
* the guest loads from an unmapped address — the run exits with
  `HV_EXIT_REASON_EXCEPTION`, syndrome `0x90000010` (data abort, synchronous
  external abort) and the correct faulting physical address

Verification helpers:

| Script | Use |
|---|---|
| `scripts/verify-kvm.sh` | arm64 Linux host that already has `/dev/kvm` |
| `scripts/verify-kvm-qemu.sh` | a host **without** `/dev/kvm` (e.g. Apple M1/M2): boots an arm64 Linux guest under QEMU with emulated EL2, then runs the same suite |
| `Dockerfile` | `docker run --device /dev/kvm` on a KVM-capable Linux host |

## Known limitations

| Area | Behaviour |
|---|---|
| SME (`hv_vcpu_*_sme_*`, `hv_sme_config_*`) | `HV_UNSUPPORTED` — KVM/arm64 does not expose SME state through ONE_REG |
| MSI frame registers (`hv_gic_get/set_msi_reg`) | `HV_UNSUPPORTED` — no ITS device is created |
| GIC state restore (`hv_gic_set_state`) | `HV_UNSUPPORTED` — KVM can save pending tables, but distributed register state would have to be walked by the VMM |
| `hv_vm_invalidate_tlb` | `HV_UNSUPPORTED` — KVM has no range-scoped stage-1 flush on arm64 |
| `hv_vcpu_config_get_ccsidr_el1_sys_reg_values` | `HV_UNSUPPORTED` — per-level CCSIDR is not exposed |
| vCPU id reuse | not possible within one VM lifetime (see above) |

## Repository layout

```
Hypervisor/                  the Xcode target folder (synchronized group)
  Hypervisor.h               umbrella header
  hv_*.h                     public headers (15)
  hv_core.c                  backend-independent API implementation
  hv_gic.c                   GICv3 public surface
  hv_internal.h              internal interfaces (private header)
  hv_backend_linux.c         KVM backend
  hv_backend_macos.c         macOS contract harness
HypervisorTests/             XCTest suite driving the C API
tests/                       C conformance + end-to-end suite, guest program
scripts/                     build and verification helpers
vendor/linux-uapi/           pruned Linux UAPI headers for the KVM ABI
vendor/qemu/                 QEMU KVM sources used as the ABI reference
```

## License

MIT for this implementation. `vendor/linux-uapi/` is Linux UAPI
(`GPL-2.0 WITH Linux-syscall-note`); `vendor/qemu/` is QEMU (GPL-2.0) and is
**reference material only — no build input**. See the READMEs in those
directories.