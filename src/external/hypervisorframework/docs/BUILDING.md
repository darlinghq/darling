# Building and verifying

## Requirements

| Platform | Needs |
|---|---|
| macOS (build only) | Xcode 16+ (or just the command line tools), no `/dev/kvm` |
| arm64 Linux (real hypervisor) | gcc or clang, cmake 3.16+ (optional), access to `/dev/kvm` |

The KVM backend uses the Linux kernel UAPI. If the build host has system
kernel headers (`linux-libc-dev`), they are used; otherwise the pruned copy in
`vendor/linux-uapi/` is picked up automatically.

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

* `Headers/` — the 15 public headers, flat, as Apple ships them
* `PrivateHeaders/hv_internal.h` — implementation detail, not public
* `Hypervisor` — the dylib, install name `@rpath/Hypervisor.framework/Versions/A/Hypervisor`

Run the XCTest suite:

```sh
xcodebuild -project Hypervisor.xcodeproj -scheme Hypervisor test
```

macOS has no `/dev/kvm`, so the live-VM test skips itself and
`hv_vm_create()` is asserted to return `HV_NO_DEVICE`.

### Building without Xcode

```sh
scripts/build-framework.sh [output-dir]      # macOS: .framework
                                             # Linux: libHypervisor.so
```

---

## 2. Build on arm64 Linux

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

The test binary links only against the library and the public headers.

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

### 3b. On a host **without** `/dev/kvm` (Apple M1/M2, or any machine that
cannot nested-virtualise)

Hardware virtualization is unavailable, but KVM only needs the guest kernel to
run at EL2. QEMU's TCG can emulate the ARM Virtualization Extensions, which is
enough for the guest kernel to initialise KVM and expose `/dev/kvm`.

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
is how the implementation was validated on an Apple M1, which has no nested
virtualization (Apple added it only from M3).

### 3c. Docker

On a KVM-capable Linux host:

```sh
docker build -t hvf-verify .
docker run --rm --device /dev/kvm hvf-verify
```

`--device /dev/kvm` is required; without it the suite reports that no
hypervisor backend is present.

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

---

## 5. Guest program used by the end-to-end test

`tests/guest/hello.S` is a tiny AArch64 program:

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

---

## Troubleshooting

| Symptom | Cause |
|---|---|
| `hv_vm_create()` returns `0xfae94006` (`HV_NO_DEVICE`) | no `/dev/kvm`; on macOS this is expected |
| `hv_vm_create()` returns `HV_DENIED` | user cannot read `/dev/kvm`; add to the `kvm` group and re-login (or `sg kvm -c ...`) |
| `KVM_CREATE_VCPU` fails with `EEXIST` | vCPU id reused; see "KVM vCPU ids cannot be reused" in the README |
| `KVM_SET_ONE_REG` fails with `EINVAL` on a SIMD register | wrong access size or index; see "Core-register offsets are not guessable" |
| `xcodebuild` cannot write its build arena | point `-derivedDataPath` at a writable location |
| guest never becomes reachable under QEMU | check `build/qemu-verify/serial.log`; boot needs several minutes |