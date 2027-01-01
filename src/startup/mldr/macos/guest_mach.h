/* SPDX-License-Identifier: GPL-3.0-only */
/* Mach messages between a guest's ABI (x86_64, i386, PPC) and the host's. Host-only: no FEX, no traps, no kernel MIG.
 * The host context (window, pin, map) comes in as callbacks so the module does not depend on gmem or the allocator.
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

struct guest_mach_ops {
	void *arg;
	/* Host pointer for a guest range, or NULL when it is not mapped for that access. Stays valid until unpin. */
	void *(*pin)(void *arg, uint64_t gaddr, uint64_t len, bool write);
	void (*unpin)(void *arg, uint64_t gaddr, uint64_t len);
	/* Give the guest a fresh zeroed region of len bytes (rounded to its pages) in its window; 0 or an errno. */
	int (*map)(void *arg, uint64_t len, uint64_t *gaddr);
	int (*unmap)(void *arg, uint64_t gaddr, uint64_t len);
	/* May the guest lose this range (whole 4 KiB guest pages, exactly what unmap will be given)? Asked once per range sent with
	 * deallocate, for all of them, before anything is sent; false (it covers the commpage slot, say) sends that descriptor from
	 * the guard, so the kernel refuses the message with MACH_SEND_INVALID_MEMORY and the range is never unmapped. May be NULL. */
	bool (*can_unmap)(void *arg, uint64_t gaddr, uint64_t len);
	/* A host address that is never readable (the PROT_NONE guard). A range we could not pin is sent from there, so the
	 * kernel fails the send and consumes the rights as it does natively for a bad address. */
	const void *guard;
};

struct guest_mach {
	enum guest_mach_abi abi;
	struct guest_mach_ops ops;
};

/* What a send remembers about its message and its out-of-line ranges, until guest_mach_send_finish. */
struct guest_mach_send {
	uint32_t ndesc, gsize, hsize;
	bool ports_over; /* the port arrays together reach the kernel's limit: they are sent from the guard */
	int first_bad;    /* index of the first descriptor whose range could not be pinned, or -1 */
	int first_rights; /* index of the first descriptor that carries a right (port, guarded port, port array), or -1 */
	uint32_t nrights; /* how many carry one */
	struct gm_ool {
		uint32_t idx; /* descriptor index */
		bool active, pinned, dealloc;
		uint8_t type, copy;
		uint64_t gaddr, len;
		const void *sent; /* the host address the kernel was given */
		void *copy_buf;   /* PPC port arrays: the byte-swapped host copy */
	} *ool;         /* one per out-of-line descriptor, in order; freed by guest_mach_send_finish */
	uint32_t nool, cap;
};

/* Guest message (gsize bytes, a private copy) to host layout in hmsg (hcap bytes). Out-of-line ranges are pinned and the
 * host descriptors point at them with deallocate cleared. A range the guest sent with deallocate goes out as a virtual copy
 * (the kernel refuses a physical copy from 8 MiB), so a receiver sees copy 1 where the guest wrote 0. Returns MACH_MSG_SUCCESS or a MACH_SEND_* code (nothing pinned, nothing to free).
 * After a success guest_mach_send_finish must be called exactly once. There is no limit on descriptors but the message size.
 * Most the host allocates for one sent message: the state list, 96 bytes per out-of-line descriptor once it has grown (a
 * descriptor is at least 12 bytes of the message, so 8 times gsize), up to 144 bytes (12 times gsize) while it grows, because the
 * old and the new list exist together, and 384 bytes for a single descriptor, as the list starts at 8 entries; plus the byte-swapped copies of PPC port arrays. The names of all port
 * arrays of a message are counted together, in 64 bits, before anything is copied; a message whose arrays reach the kernel's limit of
 * 0x10000 / 4 names in all sends every port array from the guard (the kernel refuses such a message), so the copies never exceed 64 KiB in all.
 * Many descriptors on one range cost the list entry and a pin each, never a copy of the range. */
kern_return_t guest_mach_send_prepare(const struct guest_mach *gm, const uint8_t *gmsg, uint32_t gsize,
    uint8_t *hmsg, uint32_t hcap, uint32_t *hsize, struct guest_mach_send *st);

/* After the host send returned kr: unpin, and unmap the ranges the guest sent with deallocate that the kernel has taken: all
 * of them after a success, those before the unreadable one after MACH_SEND_INVALID_MEMORY, and after MACH_SEND_INVALID_RIGHT
 * those before the first descriptor that carries a right (plus that descriptor's own port array when it is the only one).
 * Known difference: with two or more such descriptors the kernel has taken every range before the bad descriptor, the first
 * port array included; the module cannot tell which name was bad, so it unmaps only those before the first such descriptor and the
 * guest leaks the rest (nothing is corrupted). Known difference: the same deallocate range in two descriptors is refused by the
 * kernel natively (MACH_SEND_INVALID_MEMORY); the module does not look for it, so the send succeeds and unmap is called twice for
 * the range. A returned port array that had to be put in a new region comes back with deallocate set: the guest owns it. After MACH_SEND_TIMED_OUT or
 * MACH_SEND_INTERRUPTED the kernel hands the message back in hmsg; it is converted into gmsg (the guest's original size), with
 * the guest's own OOL addresses and deallocate flags, the returned port names written into the guest's port arrays (or into a
 * new array if that one is gone), and the host's new copies freed. Rights were moved back under new names: the guest must see them.
 * A returned port array at address 0 is never read: the guest gets an empty array. Returned memory at address 0 gets the guest's
 * own length back. Only simulated in the tests: the real kernel was not brought to return either. */
kern_return_t guest_mach_send_finish(const struct guest_mach *gm, struct guest_mach_send *st, kern_return_t kr,
    uint8_t *hmsg, uint8_t *gmsg);

/* Host message received into hmsg (hlen bytes: message plus trailer) to guest layout in gmsg (gcap bytes), trailer included.
 * A 32-bit guest's context and AV trailers are 4 bytes shorter than the host's (56 and 64, not 60 and 68). *gtotal is the guest size.
 * Out-of-line memory and port arrays are copied into fresh guest regions and the host's copies are freed.
 * Most the host allocates here: one 32-byte entry per out-of-line descriptor (3 times hlen at most); the regions themselves
 * are the kernel's and are freed as they are copied.
 *
 * Who owns the message afterwards:
 *   MACH_MSG_SUCCESS     the module has consumed it: rights now belong to the guest, host copies are freed.
 *   MACH_RCV_TOO_LARGE   the caller still owns it, complete and byte for byte unchanged (it is decided before anything is
 *                        changed, mapped or freed); *gtotal says how much room the guest needs. Keep it for a MACH_RCV_LARGE
 *                        receive, or hand it to guest_mach_destroy_host.
 *   every other error    (INVALID_DATA, INVALID_TYPE, BODY_ERROR | MACH_MSG_VM_SPACE) the module has already destroyed it, with
 *                        its rights and host memory; the guest regions made so far are unmapped. Do not touch it again. */
kern_return_t guest_mach_recv_convert(const struct guest_mach *gm, uint8_t *hmsg, uint32_t hlen, uint8_t *gmsg,
    uint32_t gcap, uint32_t *gtotal);

/* Destroy a received host message (hlen bytes): all its rights, inline and in port arrays, and its out-of-line memory,
 * VOLATILE descriptors included. Walks only inside hlen. */
void guest_mach_destroy_host(uint8_t *hmsg, uint32_t hlen);

#endif
