/* Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui */
/*
 * guest_hello.h — GENERATED from tests/guest/hello.S, do not edit by hand.
 *
 * AArch64 code that stores GUEST_TOKEN_VALUE (64-bit) to GUEST_TOKEN_ADDR
 * (mapped RAM), then loads from GUEST_UNMAPPED_ADDR, which has no memory
 * slot and therefore exits to userspace (KVM_EXIT_MMIO).
 */

#ifndef HV_GUEST_HELLO_H
#define HV_GUEST_HELLO_H

#include <stdint.h>

/* Guest physical address the token is written to (inside mapped RAM). */
#define GUEST_TOKEN_ADDR    0x40001000ull
/* Value the guest writes (full 64-bit). */
#define GUEST_TOKEN_VALUE   0x5a5a5a5a5a5a5a5aull
/* Unmapped address the guest loads from, to force a userspace exit. */
#define GUEST_UNMAPPED_ADDR 0x50000000ull

static const uint32_t kGuestHelloCode[] = {
    0xd2a80001, 0xf2820001, 0xd28b4b42, 0xf2ab4b42,
    0xf2cb4b42, 0xf2eb4b42, 0xf9000022, 0xd2aa0003,
    0xf9400064, 0x14000000,
};

#define GUEST_HELLO_WORDS 10
#define GUEST_HELLO_SIZE (GUEST_HELLO_WORDS * 4)

#endif /* HV_GUEST_HELLO_H */
