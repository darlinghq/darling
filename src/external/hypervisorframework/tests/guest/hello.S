/* Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui */
/*
 * hello.S — minimal AArch64 guest for the KVM end-to-end test.
 *
 * Two observable effects, both checked by the host:
 *   1. store a token to a mapped guest-physical address (host reads it back)
 *   2. load from an unmapped guest-physical address, which makes KVM exit to
 *      userspace (KVM_EXIT_MMIO) so hv_vcpu_run() returns
 *
 * Assemble with:
 *   clang --target=aarch64-none-elf -c tests/guest/hello.S -o hello.o
 * The resulting text bytes are embedded in tests/guest_hello.h.
 */
    .section .text
    .global _start
_start:
    /* x1 = 0x40001000: token address, inside the mapped RAM region */
    movz    x1, #0x4000, lsl #16
    movk    x1, #0x1000
    /* x2 = 0x5a5a5a5a5a5a5a5a (full 64-bit token) */
    movz    x2, #0x5a5a
    movk    x2, #0x5a5a, lsl #16
    movk    x2, #0x5a5a, lsl #32
    movk    x2, #0x5a5a, lsl #48
    /* store token: str x2, [x1] */
    str     x2, [x1]
    /* x3 = 0x50000000: deliberately unmapped -> KVM_EXIT_MMIO */
    movz    x3, #0x5000, lsl #16
    ldr     x4, [x3]
1:  b       1b
