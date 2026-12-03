#ifndef _MLDR_FEX_GUEST_ALLOC32_H_
#define _MLDR_FEX_GUEST_ALLOC32_H_

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The address space of a 32-bit (i386) guest. A 32-bit guest address is the host address zero-extended, so the
// guest's memory has to lie below 4 GiB of the host process, and the host's mmap(NULL) does not put it there (on
// aarch64 it returns addresses near 2^48, and there is no MAP_32BIT). This allocator is the one place that
// chooses guest addresses: hint-less requests are placed in a window by a first-fit search from the top, fixed
// requests are honoured anywhere in [0, 4 GiB), and nothing at the top of the space is reserved, so a fixed
// mapping at 0xffff0000 succeeds. It tracks only its own mappings; a mapping that something else owns in the
// guest range makes a placement attempt fail and the search moves on.
//
// A guest page is 4 KiB. The host maps in units of its page size: with larger pages sizes are rounded up to
// that unit and the kernel refuses a request that is not aligned to it (FEXCore itself needs 4 KiB pages).

#define FEX_GUEST32_TOP          (1ULL << 32)
#define FEX_GUEST32_WINDOW_LO    0x10000000ULL
#define FEX_GUEST32_WINDOW_HI    0xf0000000ULL

struct fex_guest_range {
	uint64_t start;
	uint64_t end; // exclusive, at most FEX_GUEST32_TOP
};

struct fex_guest_space32 {
	pthread_mutex_t lock;
	struct fex_guest_range* ranges; // sorted, disjoint, not adjacent
	size_t count;
	size_t cap;
	uint64_t window_lo;
	uint64_t window_hi;
};

// window_lo/window_hi bound where hint-less mmap and mremap(MAYMOVE) place memory. Both are page aligned.
void fex_guest32_init(struct fex_guest_space32* space, uint64_t window_lo, uint64_t window_hi);

// Return the guest address, or -errno. The flags are the Linux MAP_* values (the ones the i386 and arm64 ABIs
// share; MAP_32BIT is dropped), offset is in bytes.
long fex_guest32_mmap(struct fex_guest_space32* space, uint32_t addr, uint32_t len, int prot, int flags,
	int fd, uint64_t offset);
long fex_guest32_munmap(struct fex_guest_space32* space, uint32_t addr, uint32_t len);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_FEX_GUEST_ALLOC32_H_
