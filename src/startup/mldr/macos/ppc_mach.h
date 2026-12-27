/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room PPC (32-bit big-endian) to arm64 (little-endian) Mach trap and message translation.
 * Host-side module linked into ppcg_host; zero APSL-2.0 source, zero private SDK headers. */
#ifndef MACMLDR_PPC_MACH_H
#define MACMLDR_PPC_MACH_H

#include <mach/mach.h>
#include <stddef.h>
#include <stdint.h>

enum { PPC_MACH_MSG_MAX = 8192, PPC_MACH_MAX_DESC = 16 };

struct ppc_mach_ctx {
	uint8_t *win;
	uint64_t win_size;
	uint64_t *mmap_next; /* the guest_sys cursor: one owner, shared with the BSD mmap path */
	uint32_t mmap_lo;
	uint32_t mmap_hi;
};

/* Swap nwords 32-bit values after an 8-byte NDR record when int_rep (byte 4: 0 BE, 1 LE) differs from target_int_rep. */
void ppc_mach_ndr_swap_u32(uint8_t *ndr_and_words, size_t nwords, uint8_t target_int_rep);

/* Translate a PPC (BE) Mach message header + port descriptors into host (LE) layout. Body bytes copy verbatim. */
kern_return_t ppc_mach_msg_to_host(const uint8_t *gbuf, uint32_t send_size, uint8_t *hbuf, size_t hcap, uint32_t *out_ndesc);

/* Translate a host (LE) Mach message header + port descriptors into PPC (BE) layout. Body bytes copy verbatim. */
kern_return_t ppc_mach_msg_from_host(const uint8_t *hbuf, uint32_t rcv_cap, uint8_t *gbuf, uint32_t *out_size);

/* Handle one PPC Mach trap (negative trap_no). Returns 1 if handled (result in *ret), 0 if unhandled. */
int ppc_mach_trap(struct ppc_mach_ctx *ctx, int32_t trap_no, const uint32_t args[7], uint32_t *ret);

#endif
