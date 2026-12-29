/* Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui */
/*
 * guest_hello_x86.h — GENERATED from tests/guest/hello_x86.S, do not edit by hand.
 *
 * x86_64 long-mode code that stores GUEST_TOKEN_VALUE (64-bit) to
 * GUEST_TOKEN_ADDR (mapped RAM), then loads from GUEST_UNMAPPED_ADDR, which has
 * no memory slot and therefore exits to userspace (KVM_EXIT_MMIO).
 */

#ifndef HV_GUEST_HELLO_X86_H
#define HV_GUEST_HELLO_X86_H

#include <stdint.h>

/* Guest physical address the code is loaded at (entry RIP). */
#define GUEST_CODE_ADDR     0x40000000ull
/* Guest physical address the token is written to (inside mapped RAM). */
#define GUEST_TOKEN_ADDR    0x40001000ull
/* Value the guest writes (full 64-bit). */
#define GUEST_TOKEN_VALUE   0x5a5a5a5a5a5a5a5aull
/* Unmapped address the guest loads from, to force a userspace exit. */
#define GUEST_UNMAPPED_ADDR 0x50000000ull

static const uint8_t kGuestHelloX86Code[] = {
    0x48, 0xb8, 0x5a, 0x5a, 0x5a, 0x5a, 0x5a, 0x5a, 0x5a, 0x5a,
    0x48, 0xbb, 0x00, 0x10, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00,
    0x48, 0x89, 0x03,
    0x48, 0xb9, 0x00, 0x00, 0x00, 0x50, 0x00, 0x00, 0x00, 0x00,
    0x48, 0x8b, 0x11,
    0xf4, 0xeb, 0xfd,
};

#define GUEST_HELLO_X86_SIZE (sizeof(kGuestHelloX86Code))

#endif /* HV_GUEST_HELLO_X86_H */
