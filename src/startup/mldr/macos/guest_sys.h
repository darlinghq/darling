/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared guest address window, fd table, and Darwin syscall policy for macOS harnesses (fex_host, ppcg_host). */
#ifndef MACMLDR_GUEST_SYS_H
#define MACMLDR_GUEST_SYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct guest_sys {
	uint8_t *win;
	uint64_t win_size;
	bool use_gmem;
	bool allow_shared_fixed;
	uint64_t mmap_next;
	uint64_t mmap_hi;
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
void guest_sys_invalidate(const struct guest_sys *gs, uint64_t addr, uint64_t len); /* the one place that calls the hook */
int guest_sys_mmap(struct guest_sys *gs, uint64_t addr, uint64_t len, uint64_t prot, uint64_t flags, int32_t fd, int64_t off, uint64_t *ret);

#endif
