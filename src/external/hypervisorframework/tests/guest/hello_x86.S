/* Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui */
/*
 * hello_x86.S — minimal x86_64 long-mode guest for the KVM end-to-end test.
 *
 * The host sets up long mode (page tables, CR0/CR4/EFER, CS.L=1) and enters
 * at _start.  Two observable effects are checked by the host:
 *   1. store a 64-bit token to a mapped guest-physical address (the host
 *      reads it back through the mapped RAM)
 *   2. load from an unmapped guest-physical address, which makes KVM exit to
 *      userspace (KVM_EXIT_MMIO) so hv_vcpu_run() returns
 *
 * Assemble with:
 *   gcc -c tests/guest/hello_x86.S -o hello_x86.o
 *   objcopy -O binary -j .text hello_x86.o hello_x86.bin
 * The text bytes are embedded in tests/guest_hello_x86.h.
 */
    .section .text
    .code64
    .global _start
_start:
    /* rax = 0x5a5a5a5a5a5a5a5a (full 64-bit token) */
    movabs  $0x5a5a5a5a5a5a5a5a, %rax
    /* rbx = 0x40001000: token address, inside the mapped RAM region */
    movabs  $0x40001000, %rbx
    /* store token: mov %rax, (%rbx) */
    mov     %rax, (%rbx)
    /* rcx = 0x50000000: deliberately unmapped -> EPT violation */
    movabs  $0x50000000, %rcx
    mov     (%rcx), %rdx
1:  hlt
    jmp     1b
