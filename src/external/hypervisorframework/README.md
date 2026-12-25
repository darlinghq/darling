# Hypervisor.framework

A from-scratch, signature-compatible implementation of Apple's
**Hypervisor.framework** for the arm64 **and x86_64** API surfaces, backed by
**Linux KVM**. Intended for Darwin-on-Linux
([Darling](https://www.darlinghq.org/)) and any VMM that already speaks
Apple's `hv_*` API.

The goal is API compatibility, not a reimplementation of Apple's kernel: client
code compiled against Apple's headers links and runs against this framework
unchanged. Each slice exports exactly the symbols Apple's x86_64 / arm64
headers declare — nothing more.

```
┌────────────────────────────────────────────────┐
│ client (VMM / Darling / emulator)              │
│   #include <Hypervisor/Hypervisor.h>           │
└───────────────────┬────────────────────────────┘
                    │  hv_* API (arm64 98 / x86_64 81 functions)
┌───────────────────▼────────────────────────────┐
│ Hypervisor.framework (this project)            │
│   hv_core.c       arm64 lifecycle/config/GIC   │
│   hv_gic.c        arm64 GICv3 public surface   │
│   hv_x86_core.c   x86_64 lifecycle/config/VMCS │
└─────────┬───────────────────────┬──────────────┘
          │                       │
 ┌────────▼────────┐   ┌──────────▼───────────────┐
 │ backend: KVM    │   │ backend: no-device       │
 │ arm64 on Linux  │   │ macOS, any slice         │
 │ x86_64 on Linux │   │ (HV_NO_DEVICE)           │
 └─────────────────┘   └──────────────────────────┘
```

## Status

| Item | State |
|---|---|
| arm64 public API surface | 98/98 functions implemented and exported |
| x86_64 public API surface | 81/81 functions implemented and exported |
| macOS build (`xcodebuild`) | Debug + Release **BUILD SUCCEEDED** |
| macOS tests (`xcodebuild test`) | 12 XCTest cases pass (1 skips: no `/dev/kvm`) |
| C test suite on macOS | contract-only run (VM creation reports `HV_NO_DEVICE`) |
| C test suite on arm64 Linux + KVM | **191 assertions pass, 0 failed, 0 skipped** — real VM, real guest execution |
| C test suite on x86_64 Linux + KVM | real long-mode guest execution, VMCS register/exit state, VMX capability MSRs |
| GICv3 device control | implemented on KVM's in-kernel vGICv3 (arm64) |
| SME registers | returns `HV_UNSUPPORTED` (KVM does not expose SME via ONE_REG) |
| x86_64 VMX-only features | shadow VMCS, VMX preemption timer and managed MSRs report `HV_UNSUPPORTED` (see limitations) |

## API surface

### arm64 (98 functions)

| Group | Contents |
|---|---|
| VM | `hv_vm_create`, `hv_vm_destroy`, `hv_vm_map`, `hv_vm_unmap`, `hv_vm_protect`, `hv_vm_allocate`, `hv_vm_deallocate`, `hv_vm_invalidate_tlb`, `hv_vm_get_max_vcpu_count` |
| vCPU | `hv_vcpu_create`, `hv_vcpu_destroy`, `hv_vcpu_run`, `hv_vcpus_exit`, GPR / SIMD-FP / system-register access, vtimer mask and offset, interrupt injection, execution time |
| GIC | `hv_gic_create`, `hv_gic_set_spi`, `hv_gic_send_msi`, distributor / redistributor / CPU-interface register access, geometry parameters, state snapshot |
| Config | `hv_vm_config_*`, `hv_vcpu_config_*`, `hv_gic_config_*` (reference-counted objects) |

### x86_64 (81 functions)

| Group | Contents |
|---|---|
| VM | `hv_vm_create`, `hv_vm_destroy`, `hv_vm_map`/`unmap`/`protect` (+ `_space` variants), `hv_vm_allocate`, `hv_vm_deallocate`, `hv_vm_sync_tsc`, `hv_vm_space_create`/`destroy`, PIO notifiers |
| vCPU | `hv_vcpu_create`/`destroy`/`run`/`run_until`, `hv_vcpu_interrupt`, architectural register access (`hv_x86_reg_t`), XSAVE fpstate, MSRs and native/managed MSRs, TSC helpers, exec/idle time, `hv_vcpu_vmx_status` |
| VMX | `hv_vmx_vcpu_read_vmcs`, `hv_vmx_vcpu_write_vmcs`, `hv_vmx_vcpu_get_cap_write_vmcs`, shadow VMCS, `hv_vmx_read_capability`, `hv_vmx_get_msr_info`, APIC address |
| APIC | local/IO/8259A state, interrupt injection, MSI, APIC load-store cache, extended exit information |
| Config | `hv_capability`, `hv_tsc_clock` |

The x86_64 symbol set is checked against the `x86_64` target of Apple's
`Hypervisor.tbd` (81 symbols); the arm64 build does not export any of them.

## Backends

### Linux / KVM, arm64 (`Hypervisor/hv_backend_linux.c`)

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

### Linux / KVM, x86_64 (`Hypervisor/hv_backend_linux_x86.c`)

| Framework | KVM |
|---|---|
| `hv_vm_create` | `KVM_CREATE_VM` + `KVM_CREATE_IRQCHIP` (best effort) |
| `hv_vm_map` / `unmap` / `protect` | `KVM_SET_USER_MEMORY_REGION` (+ `mprotect`); sub-ranges split slots |
| `hv_vcpu_create` | `KVM_CREATE_VCPU`, `KVM_GET_SUPPORTED_CPUID` + `KVM_SET_CPUID2`, `mmap(kvm_run)` |
| `hv_vcpu_run` | `KVM_RUN` |
| `hv_vcpu_read/write_register` | guest state cache; `KVM_GET/SET_REGS`, `KVM_GET/SET_SREGS`, `KVM_GET/SET_DEBUGREGS`, `KVM_GET/SET_XCRS` |
| `hv_vcpu_read/write_fpstate` | `KVM_GET_XSAVE2` / `KVM_SET_XSAVE` |
| `hv_vcpu_read/write_msr` | `KVM_GET/SET_MSRS` (structural MSRs in the guest-state cache) |
| `hv_vmx_vcpu_*_vmcs` | guest-state fields map to the cache; control/host fields are shadowed; read-only exit fields come from the translated KVM exit |
| `hv_vmx_read_capability` | host VMX capability MSRs (0x480..0x490) via `KVM_GET_MSRS` |
| `hv_vm_lapic_*`, `hv_vm_ioapic_*`, `hv_vcpu_apic_*` | in-kernel irqchip: `KVM_SIGNAL_MSI`, `KVM_IRQ_LINE`, `KVM_GET/SET_LAPIC`, `KVM_GET/SET_IRQCHIP` |

### macOS (`Hypervisor/hv_backend_macos.c`)

macOS has no `/dev/kvm`, and this framework must not recurse into Apple's own
hypervisor, so `hv_vm_create()` reports `HV_NO_DEVICE` on both slices. The
backend exists so the framework builds, links, and its API contract can be
tested on macOS. On Linux it is compiled to an empty translation unit.

## Key implementation notes

### arm64: system registers need no translation table

Apple's `hv_sys_reg_t` packs the architectural system register as
`(op0, op1, CRn, CRm, op2)` in bits `[15:0]`, which is byte-for-byte the layout
KVM uses for `KVM_REG_ARM64_SYSREG`. Translation is a wrap:

```c
#define KVM_REG_ARM64_SYSREG_ID(id) \
    (KVM_REG_ARM64 | KVM_REG_SIZE_U64 | KVM_REG_ARM64_SYSREG | (id))
```

### arm64: core-register offsets are not guessable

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
(`virt/kvm/kvm_main.c`). Both backends issue a **fresh** KVM vCPU id on every
`hv_vcpu_create`, and keep the public `hv_vcpu_t` / `hv_vcpuid_t` handle
separate.

### arm64: SVE is not enabled

With SVE enabled, KVM refuses `KVM_REG_ARM_CORE` access to the V registers and
requires the SVE register interface instead. Apple's arm64 API exposes only the
128-bit Q view, so vCPUs are initialised without the SVE feature.

### x86_64: guest state is a cache applied at run time

The Intel VMX contract lets a VMM write guest-state VMCS fields and MSRs in any
order, including `EFER.LME` and `CR0.PG` separately, before a `VMRUN`. KVM
instead validates a complete architectural state in one `KVM_SET_SREGS` /
`KVM_SET_REGS` call, and derives `EFER.LMA` from `LME` and `CR0.PG`. The
x86_64 framework therefore caches the guest state, normalises derived bits at
the run boundary (and before any explicit `hv_vcpu_run_until`), and applies it
immediately before `KVM_RUN`. Structurally identical fields are exposed through
both APIs: `hv_vcpu_write_register(vcpu, HV_X86_CR3, ...)`,
`hv_vmx_vcpu_write_vmcs(vcpu, VMCS_GUEST_CR3, ...)` and
`hv_vcpu_write_msr(vcpu, MSR_FS_BASE, ...)` address the same state.

### x86_64: KVM does not expose VMX VMCS to userspace

`KVM_RUN` returns its own exit reasons; the backend translates them into VMCS
exit information (`VMCS_RO_EXIT_REASON`, `VMCS_GUEST_PHYSICAL_ADDRESS`,
`VMCS_RO_EXIT_QUALIFIC`, exit instruction length, interruptibility state) so
that a VMM written against Apple's API can drive a guest. Control fields are
remembered in a software shadow; KVM owns the real execution controls.

### x86_64: interrupts

When the host provides `KVM_CREATE_IRQCHIP`, the virtual LAPIC/IOAPIC are
in-kernel and the APIC entry points use `KVM_SIGNAL_MSI`, `KVM_IRQ_LINE`,
`KVM_GET/SET_LAPIC` and `KVM_GET/SET_IRQCHIP`. If the host cannot create an
in-kernel irqchip, the VM still runs and the APIC helpers report
`HV_UNSUPPORTED`.

## Building

See [docs/BUILDING.md](docs/BUILDING.md). Short version:

```sh
# macOS: framework through the Xcode project
xcodebuild -project Hypervisor.xcodeproj -scheme Hypervisor \
           -configuration Release build

# Linux (arm64 or x86_64): shared library
cmake -S . -B build && cmake --build build --parallel
```

On Linux both slices compile the same sources; the per-slice preprocessor
guards select one backend and one public API surface, and the vendored UAPI
header redirect (`vendor/linux-uapi/asm/kvm.h`) selects the arm64 or x86 KVM
ABI without changing the include path.

## Testing

```sh
make -f tests/Makefile test     # macOS or Linux
```

The Makefile selects the suite for the host architecture. On macOS both suites
run the contract checks (`HV_NO_DEVICE` for VM creation). On Linux with
`/dev/kvm`:

* **arm64**: creates a VM, maps guest RAM, runs a real AArch64 guest on a vCPU,
  and verifies the guest's side effects: the 64-bit token in mapped RAM and the
  data-abort exit (`HV_EXIT_REASON_EXCEPTION`, syndrome `0x90000010`) for an
  unmapped load.
* **x86_64**: builds a long-mode guest (page tables, `CR0.PG|PE`, `CR4.PAE`,
  `EFER.LME`), runs it, and verifies the token in mapped RAM as well as the
  translated VMCS exit state (`VMX_REASON_EPT_VIOLATION`,
  `VMCS_GUEST_PHYSICAL_ADDRESS`, EPT qualification). It also exercises the
  full register/VMCS/MSR/fpstate contract, VMX capability MSRs, APIC state and
  negative cases (wrong thread, invalid registers, calls before
  `hv_vm_create`).

### Testing inside Darling

`scripts/verify-darling-x86.sh` runs the x86_64 slice the way Darling uses
it: the framework is built as a Mach-O dylib for `x86_64-apple-darwin20` with
`__linux__` defined (Darling's host macro), installed into a Darling system
root's `System/Library/Frameworks/Hypervisor.framework`, and a Mach-O test
binary is executed through `darling shell`. Inside the guest the process is a
macOS process calling `hv_*`; the framework's `open("/dev/kvm")`, `ioctl`
and `mmap` are translated by Darling's libsystem to the host's real
`/dev/kvm`, so the full x86_64 suite (389 assertions, real long-mode guest)
runs there. It needs a Darling tree built for x86_64 and access to the host's
`/dev/kvm` (do not run it in a sandbox that hides the device).

Verification helpers:

| Script | Use |
|---|---|
| `scripts/verify-kvm.sh` | arm64 or x86_64 Linux host that already has `/dev/kvm` |
| `scripts/verify-kvm-qemu.sh` | a host **without** `/dev/kvm` (e.g. Apple M1/M2): boots an arm64 Linux guest under QEMU with emulated EL2, then runs the same suite |
| `scripts/verify-darling-x86.sh` | runs the x86_64 suite **inside Darling** (Mach-O framework + Mach-O test binary through `darling shell`, real host `/dev/kvm`) |
| `Dockerfile` | `docker run --device /dev/kvm` on a KVM-capable Linux host |

## Known limitations

| Area | Behaviour |
|---|---|
| SME (`hv_vcpu_*_sme_*`, `hv_sme_config_*`) | `HV_UNSUPPORTED` — KVM/arm64 does not expose SME state through ONE_REG |
| MSI frame registers (`hv_gic_get/set_msi_reg`) | `HV_UNSUPPORTED` — no ITS device is created |
| GIC state restore (`hv_gic_set_state`) | `HV_UNSUPPORTED` — KVM can save pending tables, but distributed register state would have to be walked by the VMM |
| `hv_vm_invalidate_tlb` (arm64) | `HV_UNSUPPORTED` — KVM has no range-scoped stage-1 flush on arm64 |
| `hv_vcpu_config_get_ccsidr_el1_sys_reg_values` | `HV_UNSUPPORTED` — per-level CCSIDR is not exposed |
| vCPU id reuse | not possible within one VM lifetime (see above) |
| x86_64 VM mitigation options (`HV_VM_SPECIFY_MITIGATIONS`, `HV_VM_MITIGATION_*`) | `HV_UNSUPPORTED` — KVM applies the host's mitigations; Apple's mitigation set is not emulated |
| x86_64 shadow VMCS | `HV_UNSUPPORTED` — KVM has no shadow-VMCS interface |
| x86_64 `hv_vcpu_run_until` with a finite deadline | `HV_UNSUPPORTED` — KVM does not expose the VMX preemption timer; `HV_DEADLINE_FOREVER` works |
| x86_64 managed MSRs (`hv_vcpu_enable_managed_msr`, `hv_vcpu_set_msr_access`) | `HV_UNSUPPORTED` — KVM's MSR filtering is not the VMX managed-MSR model |
| x86_64 additional address spaces (`hv_vm_space_*`) | `HV_UNSUPPORTED` — KVM exposes one guest-physical address space per VM |
| x86_64 `hv_vmx_get_msr_info` | `HV_SUCCESS` for `IA32_ARCH_CAPABILITIES` and `IA32_PERF_CAPABILITIES` (host value through a scratch vCPU, zero when KVM does not expose it); the remaining selectors return `HV_UNSUPPORTED` |
| x86_64 APIC write side effects | `hv_vcpu_apic_write` updates the in-kernel LAPIC register page; EOI/ICR/timer side effects are not dispatched by `KVM_SET_LAPIC`, and `no_side_effect` is false for those offsets so the caller can act on them |
| x86_64 `hv_vm_lapic_set_intr` | `HV_APIC_EDGE_TRIGGER_AEOI` is `HV_UNSUPPORTED`; edge and level triggers are delivered as MSIs to the vCPU's LAPIC |
| x86_64 ATPIC port / state APIs | `HV_UNSUPPORTED` — the in-kernel PIC is not addressable through a userspace port API |
| x86_64 APIC bus frequency | `HV_UNSUPPORTED` — the in-kernel APIC timer runs at a fixed host-derived rate |
| x86_64 HLT exit | with an in-kernel APIC, KVM handles `HLT` itself and `KVM_RUN` blocks until an interrupt instead of returning a `VMX_REASON_HLT` exit; unmapped accesses, port I/O and the other intercepted events still exit to the VMM |
| `hv_vcpu_flush` | `HV_UNSUPPORTED` — deprecated by Apple; the documented result is `HV_UNSUPPORTED` |

## Repository layout

```
Hypervisor/                  the Xcode target folder (synchronized group)
  Hypervisor.h               umbrella header (selects the slice)
  hv_*.h                     public headers
  hv_core.c                  arm64 backend-independent API implementation
  hv_gic.c                   arm64 GICv3 public surface
  hv_x86_core.c              x86_64 backend-independent API implementation
  hv_x86_internal.h          x86_64 internal interface (private header)
  hv_internal.h              arm64 internal interface (private header)
  hv_backend_linux.c         arm64 KVM backend
  hv_backend_linux_x86.c     x86_64 KVM backend
  hv_backend_macos.c         no-device backend (macOS; empty on Linux)
HypervisorTests/             XCTest suite driving the arm64 C API
tests/                       C conformance + end-to-end suites, guest programs
scripts/                     build and verification helpers
vendor/linux-uapi/           pruned Linux UAPI headers (redirects asm/kvm.h by slice)
vendor/linux-uapi-x86/       x86 Linux UAPI subset (selected by the redirect)
vendor/qemu/                 QEMU KVM sources used as the ABI reference
```

## License

MIT for this implementation. `vendor/linux-uapi/` and
`vendor/linux-uapi-x86/` are Linux UAPI
(`GPL-2.0 WITH Linux-syscall-note`); `vendor/qemu/` is QEMU (GPL-2.0) and is
**reference material only — no build input**. See the READMEs in those
directories.
