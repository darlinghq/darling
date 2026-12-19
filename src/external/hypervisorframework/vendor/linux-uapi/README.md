# Vendored Linux UAPI headers (arm64)

Minimal, unmodified subset of the Linux userspace API headers, vendored so the
KVM backend (`Hypervisor/hv_backend_linux.c`) builds on a host that does not
already provide kernel headers, and so the Xcode project can index the KVM ABI.

Source: Ubuntu `linux-libc-dev` 6.8.0-155.155 (arm64).

Only the 20 headers reachable from `linux/kvm.h` for arm64 are kept. Regenerate
the list with:

    clang -M -D__linux__=1 -D__aarch64__=1 \
          -I. -IHypervisor -Ivendor/linux-uapi \
          Hypervisor/hv_backend_linux.c

The build prefers system kernel headers when present and falls back to this
directory otherwise (see `CMakeLists.txt` and `scripts/build-framework.sh`).

**License:** Linux UAPI headers are `GPL-2.0 WITH Linux-syscall-note`, which
explicitly permits inclusion in non-GPL programs.
