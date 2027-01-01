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
	bool vchroot; /* guest paths are mapped into the root given to guest_sys_set_root() */
	uint64_t mmap_next;
	uint64_t mmap_hi;
	bool fds[256];
	uint8_t stdio_dup[256]; /* 0, or 1 + the stdio descriptor this one is a dup of */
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
int guest_sys_chdir(const char *path); /* 0 or an errno */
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
int guest_sys_mmap(struct guest_sys *gs, uint64_t addr, uint64_t len, uint64_t prot, uint64_t flags, int32_t fd, int64_t off, uint64_t *ret);

/* --root and --vchroot. Every int result is 0 or an errno. The engines take each guest path through guest_sys_vpath()
 * or guest_sys_vopen(), never through guest_sys_path(). */
enum { GS_PATH_FOLLOW = 1, GS_PATH_DEV = 2, GS_PATH_NOTROOT = 4 }; /* follow a last link; let /dev/null through; not the root itself */
int guest_sys_set_root(const char *dir);
int guest_sys_image(const char *path, char *out, size_t cap); /* the program: a host path that must lie inside the root */
int guest_sys_root_lookup(const char *guest, char *out, size_t cap); /* a library the guest names, inside the root */
const char *guest_sys_show(const struct guest_sys *gs, const char *host, char *buf, size_t cap);
/* an argument or NAME=VALUE for the guest, changed in place: the root's own path out of it, it only gets shorter */
void guest_sys_hide_root(const struct guest_sys *gs, char *s);
int guest_sys_enter_root(void); /* chdir into the root if the working folder is outside it */
int guest_sys_vpath(const struct guest_sys *gs, uint64_t g, unsigned how, char *out, size_t cap);
int guest_sys_vopen(struct guest_sys *gs, uint64_t dirfd_arg, uint64_t g, int flags, int mode, uint64_t *ret);
int guest_sys_vgetpath(const struct guest_sys *gs, int fd, char out[1024]);

#endif
