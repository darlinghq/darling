/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared guest address window, fd table, and Darwin syscall policy for macOS harnesses (fex_host, ppcg_host). */
#ifndef MACMLDR_GUEST_SYS_H
#define MACMLDR_GUEST_SYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* winalloc owner of a range gmem_unmap has unmapped and whose hook has not run yet (private to guest_sys_munmap) */
#define GS_OWNER_DYING 2u

struct guest_sys {
	uint8_t *win;
	uint64_t win_size;
	bool use_gmem;
	bool allow_shared_fixed;
	/* A window range no guest call may change (the commpage): multiples of GMEM_PAGE, set before the guest runs, and
	 * outside the area of guest_sys_win_init, whose "anywhere" allocations do not test it. slot_len 0: none.
	 * alias: a second, out-of-window guest address of the slot's first page, through which the host only reads (the
	 * slot is read-only); 0: none. */
	uint64_t slot, slot_len, alias;
	/* Called after guest-visible memory changed (guest addresses): the emulator drops translations of it. NULL: none. */
	void (*invalidate)(uint64_t addr, uint64_t len);
	bool fds[256];
	bool stdio_dup[256];
	void (*die_fn)(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
};

enum {
	GS_MAP_SHARED = 0x1,
	GS_MAP_PRIVATE = 0x2,
	GS_MAP_FIXED = 0x10,
	GS_MAP_ANON = 0x1000,
	GS_FIONREAD = 0x4004667fu,
	GS_FIONBIO = 0x8004667eu,
	GS_FIOCLEX = 0x20006601u,
	GS_FIONCLEX = 0x20006602u,
	GS_TIOCGWINSZ = 0x40087468u,
	GS_TIOCGETA_32 = 0x402c7413u,
	GS_TIOCGETA_64 = 0x40487413u,
};

bool guest_sys_in_window(const struct guest_sys *gs, uint64_t g, uint64_t len);
/* Whether [addr, addr+len), which the caller has rounded to whole pages, overlaps the slot; also for ranges that wrap.
 * guest_sys_mmap (MAP_FIXED) and guest_sys_mprotect then return ENOMEM, guest_sys_munmap and a fixed guest_sys_vm_alloc
 * EINVAL, with nothing changed. It does not replace guest_sys_in_window. */
bool guest_sys_hits_slot(const struct guest_sys *gs, uint64_t addr, uint64_t len);
/* Where the host finds [g, g+len): the slot for a range inside the alias page, else g. */
uint64_t guest_sys_xlate(const struct guest_sys *gs, uint64_t g, uint64_t len);
void *guest_sys_ptr(const struct guest_sys *gs, uint64_t g, uint64_t len);
bool guest_sys_ok(const struct guest_sys *gs, uint64_t g, uint64_t len, unsigned access);
int guest_sys_host_fd(const struct guest_sys *gs, uint64_t fd, unsigned stdio);
bool guest_sys_shares_stdio(const struct guest_sys *gs, uint64_t fd);
int guest_sys_own_fd(struct guest_sys *gs, int hfd, uint64_t *ret);
bool guest_sys_opens_dev_fd(const char *path, int dirfd, int depth);
int guest_sys_path(const struct guest_sys *gs, uint64_t g, char *out, size_t cap);

int guest_sys_open(struct guest_sys *gs, const char *path, int flags, int mode, uint64_t *ret);
int guest_sys_openat(struct guest_sys *gs, uint64_t dirfd_arg, const char *path, int flags, int mode, uint64_t *ret);
int guest_sys_close(struct guest_sys *gs, uint64_t fd_arg);
int guest_sys_dup(struct guest_sys *gs, uint64_t fd_arg, uint64_t *ret);
int guest_sys_dup2(struct guest_sys *gs, uint64_t old_arg, uint64_t new_arg, uint64_t *ret);
int guest_sys_pipe(struct guest_sys *gs, uint64_t *r0, uint64_t *r1);
int guest_sys_kill(const struct guest_sys *gs, int32_t pid, int32_t sig, uint64_t posix, const char *pc_name, uint64_t pc);
int guest_sys_fcntl_check(struct guest_sys *gs, uint64_t fd_arg, int cmd, uint64_t arg, const char *pc_name, uint64_t pc, int *out_fd, uint64_t *out_ret);
int guest_sys_ioctl_check(const struct guest_sys *gs, uint64_t fd_arg, uint32_t cmd, const char *pc_name, uint64_t pc, int *out_fd);
/* The window area the allocator hands out from: [lo, hi) of guest addresses, multiples of GMEM_PAGE. Forgets every range. */
int guest_sys_win_init(struct guest_sys *gs, uint64_t lo, uint64_t hi);
/* Marks a range that was mapped without the allocator (the main image) as taken, so no map is placed on it. The part
 * outside the area is ignored. */
int guest_sys_win_reserve(struct guest_sys *gs, uint64_t addr, uint64_t len);
/* All return 0 or a Darwin errno. With a full range table (or one free
 * entry, when the middle of a range goes) munmap still returns 0 after the pages are gone, and the range
 * stays owned (leaked, never reused): a refused free is safe, a reused range that was still mapped is not. */
int guest_sys_munmap(struct guest_sys *gs, uint64_t addr, uint64_t len);
/* Mach vm_allocate. anywhere: a range is picked and req is ignored; align is in bytes, a power of two, applied to the
 * guest address; 0 means GMEM_PAGE, anything else (or less than a page) is EINVAL with nothing changed. Not anywhere:
 * req must be GMEM_PAGE aligned and in the window, align is ignored and the caller checks its own mask.
 * ENOMEM: no room, EEXIST: the fixed range overlaps a mapping, EIO: gmem refused it. With fewer than two free entries in
 * the range table every fixed request gets ENOMEM, also one that needs no entry or that overlaps. */
int guest_sys_vm_alloc(struct guest_sys *gs, bool anywhere, uint64_t req, uint64_t len, uint64_t align, uint64_t *at);
int guest_sys_vm_free(struct guest_sys *gs, uint64_t addr, uint64_t len);
void guest_sys_invalidate(const struct guest_sys *gs, uint64_t addr, uint64_t len); /* the one place that calls the hook: after every map, unmap and
 * mprotect, never with win_lock or gmem's lock held */
/* Darwin's mprotect over gmem's 4K pages: len is rounded up, 0 succeeds, a hole refuses the whole range, and X reaches
 * gmem as R. Without gmem it is the host's mprotect. */
int guest_sys_mprotect(struct guest_sys *gs, uint64_t addr, uint64_t len, uint64_t prot);
int guest_sys_mmap(struct guest_sys *gs, uint64_t addr, uint64_t len, uint64_t prot, uint64_t flags, int32_t fd, int64_t off, uint64_t *ret);

#endif
