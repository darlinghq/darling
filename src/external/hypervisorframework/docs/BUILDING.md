# Building and verifying

## Requirements

| Platform | Needs |
|---|---|
| macOS (build only) | Xcode 16+ (or just the command line tools), no `/dev/kvm` |
| Linux (real hypervisor) | gcc or clang, cmake 3.16+ (optional), access to `/dev/kvm`; supported slices: arm64 and x86_64 |

The KVM backends use the Linux kernel UAPI. The build always uses the pruned
copy in `vendor/linux-uapi/` (which redirects `asm/kvm.h` to
`vendor/linux-uapi-x86/` on the x86_64 slice), so cross-builds are independent
of the host's own kernel headers.

---

## 1. Build the framework on macOS (Xcode project)

This is the primary way to build the `.framework`. All sources live inside
`Hypervisor/`, which the project tracks with a synchronized group, so new files
are picked up without editing the project file.

```sh
xcodebuild -project Hypervisor.xcodeproj -scheme Hypervisor \
           -configuration Debug build
```

To control where artifacts land:

```sh
xcodebuild -project Hypervisor.xcodeproj -scheme Hypervisor \
           -configuration Debug -derivedDataPath build/xc \
           CODE_SIGNING_ALLOWED=NO build
```

Result: `build/xc/Build/Products/Debug/Hypervisor.framework`, containing

* `Headers/` — the public headers for both slices (the arm64 headers compile
  empty on x86_64 and vice versa)
* `PrivateHeaders/hv_internal.h` — implementation detail, not public
* `Hypervisor` — the dylib, install name `@rpath/Hypervisor.framework/Versions/A/Hypervisor`

Run the XCTest suite:

```sh
xcodebuild -project Hypervisor.xcodeproj -scheme Hypervisor test
```

macOS has no `/dev/kvm`, so the live-VM test skips itself and
`hv_vm_create()` is asserted to return `HV_NO_DEVICE`. The XCTest source
drives the arm64 API; the x86_64 surface is covered by the C suite.

### Building without Xcode

```sh
scripts/build-framework.sh [output-dir]      # macOS: .framework
                                             # Linux: libHypervisor.so
```

---

## 2. Build on Linux (arm64 or x86_64)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

or with the plain script:

```sh
scripts/build-framework.sh        # -> build/libHypervisor.so
```

Then run the suite:

```sh
make -f tests/Makefile test
# or
ctest --test-dir build --output-on-failure
```

The test binary links only against the library and the public headers. The
Makefile and CMake select the suite for the host architecture:
`tests/test_hypervisor.c` on arm64 and `tests/test_hypervisor_x86.c` on
x86_64.

---

## 3. Verify against real KVM

### 3a. On an arm64 Linux host with `/dev/kvm`

```sh
scripts/verify-kvm.sh
```

It checks the environment, builds, and runs the suite. A passing run ends with:

```
passed: 191   failed: 0   skipped: 0
RESULT: PASS (exit 0)
```

and prints, from the real guest execution:

```
   exit reason: 1
   syndrome:    0x90000010
   phys addr:   0x50000000
   guest token verified: 0x5a5a5a5a5a5a5a5a
```

### 3a'. On an x86_64 Linux host with `/dev/kvm`

```sh
scripts/verify-kvm.sh
```

or directly:

```sh
export CCACHE_DISABLE=1        # if ccache is read-only on the machine
make -f tests/Makefile test
```

The suite builds a long-mode x86_64 guest (page tables, `CR0.PG|PE`,
`CR4.PAE`, `EFER.LME`), runs it on a KVM vCPU, and prints:

```
   exit reason: 48
   guest physical address: 0x50000000
   guest token verified: 0x5a5a5a5a5a5a5a5a

passed: 385   failed: 0   skipped: 0
```

The exit reason is `VMX_REASON_EPT_VIOLATION` (48), read back through
`hv_vmx_vcpu_read_vmcs`; `VMCS_GUEST_PHYSICAL_ADDRESS` is the unmapped
address the guest loaded from. The guest's token is read back through the
host mapping.

### 3b. On a host **without** `/dev/kvm` (Apple M1/M2, or any machine that
cannot nested-virtualise)

Hardware virtualization is unavailable, but KVM only needs the guest kernel to
run at EL2. QEMU's TCG can emulate the ARM Virtualization Extensions, which is
enough for the guest kernel to initialise KVM and expose `/dev/kvm`. (This is
the arm64 path; an x86_64 host without VT-x/svm can run the suite in a KVM
container on another machine instead.)

```sh
brew install qemu          # macOS
scripts/verify-kvm-qemu.sh # boots an arm64 Ubuntu guest, builds, runs the suite
```

The script:

1. downloads the Ubuntu arm64 cloud image (once)
2. boots it with `-M virt,virtualization=on -cpu max -accel tcg`
3. waits for SSH, confirms `/dev/kvm` exists in the guest
4. installs `gcc`/`make`, copies the source in
5. builds and runs the suite inside the guest, with `sg kvm` for device access

Fully emulated, so boot takes several minutes; the suite itself is fast. This
is how the arm64 implementation was validated on an Apple M1, which has no
nested virtualization (Apple added it only from M3).

### 3b'. Inside Darling (the intended consumer)

`scripts/verify-darling-x86.sh` builds the x86_64 slice for
`x86_64-apple-darwin20` as Darling does (Mach-O dylib with `__linux__`
defined), installs it into a Darling system root, and runs the Mach-O
`hvtest` binary through `darling shell` against the host's real `/dev/kvm`:

```sh
scripts/verify-darling-x86.sh \
    --darling-root /home/bobby/darling \
    --build-dir /home/bobby/darling/build-cross \
    --sysroot /home/bobby/darling/.plan/xc26-full \
    --prefix /home/bobby/darling/.plan/hv-prefix
```

Defaults derive all four from the Darling checkout two directories above this
repository. A passing run inside Darling ends with:

```
   exit reason: 48
   guest physical address: 0x50000000
   guest token verified: 0x5a5a5a5a5a5a5a5a

passed: 389   failed: 0   skipped: 0
RESULT: PASS (exit 0)
```

This is the target shape: a macOS process calling `hv_*`, with Darling's
libsystem translating the framework's `open`/`ioctl`/`mmap` to the Linux
host's `/dev/kvm`. It must run where `/dev/kvm` is visible (on the host, not
in a sandbox that hides the device). The script needs a Darling tree already
built for x86_64 and a writable system root (the CMake install tree); the
dylib mappings are reused from a generated Darling `link.txt`.

### 3c. Docker

On a KVM-capable Linux host:

```sh
docker build -t hvf-verify .
docker run --rm --device /dev/kvm hvf-verify
```

`--device /dev/kvm` is required; without it the suite reports that no
hypervisor backend is present. On SELinux hosts (Fedora) mounting a source
tree read-only needs `:ro,Z`.

---

## 4. Cross-compiling for arm64 Linux from macOS

Useful for producing a Linux build artifact without a Linux toolchain:

1. create a sysroot (glibc + kernel headers) under `build/sysroot`:

   ```sh
   # Ubuntu arm64 libc6, libc6-dev, linux-libc-dev
   # extract each .deb into build/sysroot
   ```

2. run:

   ```sh
   scripts/cross-build-linux.sh build/sysroot
   ```

This needs `lld` for cross-linking; plain Apple `ld` cannot link Linux ELF.
The script is a convenience only — building on Linux or using 3b/3c is simpler.
It builds the arm64 slice; the x86_64 slice is built natively on x86_64.

---

## 5. Guest programs used by the end-to-end tests

### arm64: `tests/guest/hello.S`

```asm
movz x1, #0x4000, lsl #16   ; x1 = 0x40000000 (mapped RAM base)
movk x1, #0x1000            ; x1 = 0x40001000 (token address)
movz x2, #0x5a5a            ; x2 = 0x5a5a5a5a5a5a5a5a
movk x2, #0x5a5a, lsl #16
movk x2, #0x5a5a, lsl #32
movk x2, #0x5a5a, lsl #48
str  x2, [x1]               ; 1. store token into mapped RAM
movz x3, #0x5000, lsl #16   ; x3 = 0x50000000 (no memory slot)
ldr  x4, [x3]               ; 2. unmapped load -> KVM_EXIT_MMIO -> hv_vcpu_run returns
```

The host verifies both effects: the token in guest RAM and the reported exit
reason / faulting address. Rebuild the embedded machine code with:

```sh
clang --target=aarch64-none-elf -c tests/guest/hello.S -o /tmp/hello.o
# then extract .text and regenerate tests/guest_hello.h
```

### x86_64: `tests/guest/hello_x86.S`

```asm
movabs  $0x5a5a5a5a5a5a5a5a, %rax
movabs  $0x40001000, %rbx
mov     %rax, (%rbx)        ; 1. store token into mapped RAM
movabs  $0x50000000, %rcx
mov     (%rcx), %rdx        ; 2. unmapped load -> KVM_EXIT_MMIO -> EPT violation exit
```

The host sets up long mode (identity page tables, `CR0.PG|PE`, `CR4.PAE`,
`EFER.LME`), enters at `0x40000000`, and verifies the token in guest RAM plus
the translated VMCS exit state. Rebuild the embedded bytes with:

```sh
gcc -c tests/guest/hello_x86.S -o /tmp/hello_x86.o
objcopy -O binary -j .text /tmp/hello_x86.o /tmp/hello_x86.bin
# then regenerate tests/guest_hello_x86.h
```

---

## Troubleshooting

| Symptom | Cause |
|---|---|
| `hv_vm_create()` returns `0xfae94006` (`HV_NO_DEVICE`) | no `/dev/kvm`; on macOS this is expected |
| `hv_vm_create()` returns `HV_DENIED` | user cannot read `/dev/kvm`; add to the `kvm` group and re-login (or `sg kvm -c ...`) |
| `KVM_CREATE_VCPU` fails with `EEXIST` | vCPU id reused; see "KVM vCPU ids cannot be reused" in the README |
| `KVM_SET_ONE_REG` fails with `EINVAL` on an arm64 SIMD register | wrong access size or index; see "Core-register offsets are not guessable" |
| `hv_vcpu_run()` on an x86_64 vCPU never returns | the guest executed `HLT`; with an in-kernel APIC KVM handles HLT in the kernel and blocks until an interrupt (see README limitations) |
| Guest exits with `VMX_REASON_VMENTRY_GUEST` / `hv_vcpu_run()` returns `HV_ERROR` | KVM rejected the guest state at entry; check page tables, `EFER.LME`, `CR4.PAE` and segment attributes, and read `hv_vcpu_vmx_status()` |
| `xcodebuild` cannot write its build arena | point `-derivedDataPath` at a writable location |
| guest never becomes reachable under QEMU | check `build/qemu-verify/serial.log`; boot needs several minutes |
