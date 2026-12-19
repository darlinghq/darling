# Vendored Linux x86_64 UAPI header

Unmodified Linux v6.8 `arch/x86/include/uapi/asm/kvm.h`, vendored for the
x86_64 KVM backend.

Source: Linux v6.8 x86 UAPI (`arch/x86/include/uapi/asm/kvm.h`).

`vendor/linux-uapi/asm/kvm.h` includes this file when `__x86_64__` is defined,
so the build uses the same `-I vendor/linux-uapi` include path for both the
arm64 and x86_64 slices; the selection is done by the preprocessor. The generic
`linux/kvm.h` and common headers stay in `vendor/linux-uapi`.

**License:** `GPL-2.0 WITH Linux-syscall-note`, which permits inclusion in
non-GPL programs.
