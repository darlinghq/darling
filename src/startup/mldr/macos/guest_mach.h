/* SPDX-License-Identifier: GPL-3.0-only */
/* Mach messages between a guest's ABI (x86_64, i386, PPC) and the host's. Host-only: no FEX, no traps, no kernel MIG.
 * Public Mach ABI structs only; layouts are those of the SDK's mach_msg_*32_t and *64_t types. */
#ifndef MACMLDR_GUEST_MACH_H
#define MACMLDR_GUEST_MACH_H

#include <mach/mach.h>
#include <stdbool.h>
#include <stdint.h>

enum guest_mach_abi {
	GM_ABI_X86_64, /* little endian, 64-bit descriptors: the host's own layout */
	GM_ABI_I386,   /* little endian, 32-bit descriptors */
	GM_ABI_PPC,    /* big endian, 32-bit descriptors */
};

enum { GM_MAX_DESC = 64 };

struct guest_mach {
	enum guest_mach_abi abi;
};

/* What a send remembers about its message. */
struct guest_mach_send {
	uint32_t ndesc, gsize, hsize;
};

/* Guest message (gsize bytes, a private copy) to host layout in hmsg (hcap bytes). Returns MACH_MSG_SUCCESS or a MACH_SEND_* code. */
kern_return_t guest_mach_send_prepare(const struct guest_mach *gm, const uint8_t *gmsg, uint32_t gsize,
    uint8_t *hmsg, uint32_t hcap, uint32_t *hsize, struct guest_mach_send *st);

/* Host message received into hmsg (hlen bytes: message plus trailer) to guest layout in gmsg (gcap bytes), trailer included.
 * A 32-bit guest's context and AV trailers are 4 bytes shorter than the host's (56 and 64, not 60 and 68). *gtotal is the guest size.
 * MACH_RCV_TOO_LARGE leaves hmsg untouched and says in *gtotal how much room the guest needs. */
kern_return_t guest_mach_recv_convert(const struct guest_mach *gm, uint8_t *hmsg, uint32_t hlen, uint8_t *gmsg,
    uint32_t gcap, uint32_t *gtotal);

#endif
