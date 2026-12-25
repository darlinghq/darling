# Vendored Linux UAPI headers (arm64 + x86_64)

Minimal, unmodified subset of the Linux userspace API headers, vendored so the
KVM backend (`Hypervisor/hv_backend_linux.c`) builds on a host that does not
already provide kernel headers, and so the Xcode project can index the KVM ABI.

Source: Ubuntu `linux-libc-dev` 6.8.0-155.155 (arm64), plus the Linux v6.8
x86 UAPI `arch/x86/include/uapi/asm/kvm.h` under `vendor/linux-uapi-x86/`.

The 20 headers reachable from `linux/kvm.h` for arm64 are kept here. The x86
slice reuses the common headers in this directory; `asm/kvm.h` redirects to
`vendor/linux-uapi-x86/asm/kvm.h` when `__x86_64__` is defined, so the same
include path works for both slices and the selection is done by the
preprocessor. Regenerate the arm64 list with:

    clang -M -D__linux__=1 -D__aarch64__=1 \
          -I. -IHypervisor -Ivendor/linux-uapi \
          Hypervisor/hv_backend_linux.c

The build prefers system kernel headers when present and falls back to this
directory otherwise (see `CMakeLists.txt` and `scripts/build-framework.sh`).

**License:** Linux UAPI headers are `GPL-2.0 WITH Linux-syscall-note`, which
explicitly permits inclusion in non-GPL programs.
