#ifndef _MLDR_EMU_GUEST_ALLOC32_H_
#define _MLDR_EMU_GUEST_ALLOC32_H_

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

// The address space of a 32-bit (i386) guest: a guest address is a host address below 4 GiB, and the host's mmap(NULL)
// does not put memory there on aarch64, so this allocator chooses the guest's addresses. Hint-less requests are
// placed in a window by a first-fit search from the top; fixed ones go anywhere in [0, 4 GiB), nothing at the
// top is reserved (0xffff0000 maps). Enforced, and nothing more: a MAP_FIXED, munmap, mprotect or mremap over a
// host mapping the allocator does not own (read from the maps file when asked) is refused with a diagnostic, and
// so is a range that crosses 4 GiB. Host mappings created after that check and unseen are not protected.
// Mappings the loader makes must go through this allocator, or they count as the host's.
//
// A guest page is 4 KiB; the host maps in its own page size. i386 through FEX needs 4 KiB host pages; PowerPC does
// not.

#define EMU_GUEST32_TOP          (1ULL << 32)
#define EMU_GUEST32_WINDOW_LO    0x10000000ULL
#define EMU_GUEST32_WINDOW_HI    0xf0000000ULL

struct emu_guest_range {
	uint64_t start;
	uint64_t end; // exclusive, at most EMU_GUEST32_TOP
};

struct emu_guest_space32 {
	pthread_mutex_t lock;
	struct emu_guest_range* ranges; // sorted, disjoint, not adjacent
	size_t count;
	size_t cap;
	uint64_t window_lo;
	uint64_t window_hi;
	uint64_t brk_start; // 0: no program break
	uint64_t brk_cur;
	uint64_t brk_mapped_end;
	const char* maps_path; // where the host's mappings are read from ("/proc/self/maps"; a test may point elsewhere)
	bool guest_maps_directly; // see emu_guest32_set_guest_maps_directly()
	// Places a hint-less search found taken by mappings the allocator does not own (sorted, disjoint, not
	// adjacent). Later searches step over them instead of trying each again; they are forgotten when the
	// window has no other room, or when the allocator maps or unmaps there itself.
	struct emu_guest_range* taken;
	size_t taken_count;
	size_t taken_cap;
	// The 4 KiB pieces of mapped host pages that the guest does not use (sorted, disjoint, not adjacent): a host page
	// larger than the guest's is unmapped only once every piece of it is here. Empty on a host with 4 KiB pages.
	struct emu_guest_range* released;
	size_t released_count;
	size_t released_cap;
	// The System V shared memory segments the guest has attached, one entry each in no order. Unmapping or replacing the
	// start of one forgets it; doing so further in shortens it.
	struct emu_guest_range* attached;
	size_t attached_count;
	size_t attached_cap;
};

// window_lo/window_hi bound where hint-less mmap and mremap(MAYMOVE) place memory. Both are page aligned.
void emu_guest32_init(struct emu_guest_space32* space, uint64_t window_lo, uint64_t window_hi);

// Names (on stderr) the host mappings below 4 GiB that are not the allocator's and returns how many there are; none
// of that is given to the guest. The default space does this when it is created.
// -1 when the maps file cannot be read: every request that is not inside the allocator's own ranges is then refused.
int emu_guest32_report_host_mappings(struct emu_guest_space32* space);
// 0, or -ENOMEM when [addr, addr + len) crosses 4 GiB or covers a host mapping: for the guest's mprotect.
long emu_guest32_check_range(struct emu_guest_space32* space, uint32_t addr, uint32_t len);

// For a backend whose guest makes its Linux syscalls straight to the kernel (compatibility mode on x86_64): the guest
// maps memory the allocator never sees, and unmaps whatever it likes itself, so guarding munmap against unknown
// mappings protects nothing and only refuses to free the guest's own memory (such as a thread's stack, which the
// thread's end unmaps on the guest's behalf). With this set, emu_guest32_munmap unmaps such ranges too.
void emu_guest32_set_guest_maps_directly(struct emu_guest_space32* space, bool directly);

// The process-wide guest space of a 32-bit guest, initialised on first use with the default window.
struct emu_guest_space32* emu_guest32_default(void);

// Return the guest address, or -errno. The flags are the Linux MAP_* values (the ones the i386 and arm64 ABIs
// share; MAP_32BIT is dropped), offset is in bytes.
long emu_guest32_mmap(struct emu_guest_space32* space, uint32_t addr, uint32_t len, int prot, int flags,
	int fd, uint64_t offset);
long emu_guest32_munmap(struct emu_guest_space32* space, uint32_t addr, uint32_t len);
long emu_guest32_mremap(struct emu_guest_space32* space, uint32_t old_addr, uint32_t old_len, uint32_t new_len,
	int flags, uint32_t new_addr);

// shmat and shmdt. A segment without an address goes where a hint-less mmap would; an address that is taken is -EINVAL, as
// on Linux without SHM_REMAP, which is not supported. *size is the number of bytes attached or given back.
long emu_guest32_shmat(struct emu_guest_space32* space, int shmid, uint32_t addr, int flags, uint32_t* size);
long emu_guest32_shmdt(struct emu_guest_space32* space, uint32_t addr, uint32_t* size);

// mmap and munmap on the default space with the host calls' convention (MAP_FAILED and errno), for mldr's loader and
// the main thread's stack: what they map is the guest's. An address of 4 GiB or more fails with EINVAL.
void* emu_guest32_host_mmap(void* addr, size_t len, int prot, int flags, int fd, off_t offset);
int emu_guest32_host_munmap(void* addr, size_t len);

// The program break begins at `start` (the end of the guest's image). Linux brk: returns the break after the
// call; a request that cannot be met leaves it unchanged.
void emu_guest32_set_brk(struct emu_guest_space32* space, uint32_t start);
uint32_t emu_guest32_brk(struct emu_guest_space32* space, uint32_t addr);

// Serialises fork() against concurrent guest-space mutations; re-initialises the mutex in the child.
void emu_guest32_fork_lock(void);
void emu_guest32_fork_unlock(int is_child);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_GUEST_ALLOC32_H_
