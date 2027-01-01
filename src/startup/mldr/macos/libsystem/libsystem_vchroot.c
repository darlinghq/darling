/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest-side vchroot path remapping for private libSystem.B.dylib. All state is in .bss (zero rebase opcodes).
 * Compiles freestanding for arm64 Darwin and with -DVCHROOT_HOST_UNIT for host unit tests. */
#include "libsystem_vchroot.h"

#ifdef VCHROOT_HOST_UNIT
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <sys/stat.h>
#include <unistd.h>
_Static_assert(sizeof(struct stat) == 144 && offsetof(struct stat, st_mode) == 4, "darwin arm64 stat");
static int *v_err(void) { return &errno; }
static int v_open_raw(const char *p, int f, unsigned int m) { return open(p, f, m); }
static int v_close_raw(int fd) { return close(fd); }
static int v_fcntl_raw(int fd, int cmd, unsigned long arg) { return fcntl(fd, cmd, arg); }
static long v_readlink_raw(const char *p, char *b, unsigned long n) { return readlink(p, b, n); }
static int v_lstat_raw(const char *p, void *st) { return lstat(p, (struct stat *)st); }
#else
#include <stdarg.h>
extern int *__error(void);
extern int vraw_open(const char *p, int f, ...);
extern int vraw_openat(int dfd, const char *p, int f, ...);
extern int vraw_unlink(const char *p);
extern int vraw_chdir(const char *p);
extern int vraw_mkdir(const char *p, unsigned int mode);
extern int vraw_rmdir(const char *p);
extern int vraw_rename(const char *oldpath, const char *newpath);
extern int vraw_access(const char *p, int mode);
extern int vraw_fcntl(int fd, int cmd, ...);
extern int vraw_stat(const char *p, void *st);
extern int vraw_lstat(const char *p, void *st);
extern long vraw_readlink(const char *p, char *b, unsigned long n);
extern int close(int fd);
extern long write(int fd, const void *buf, unsigned long n);
extern void _exit(int code);
static int *v_err(void) { return __error(); }
static int v_open_raw(const char *p, int f, unsigned int m) { return vraw_open(p, f, m); }
static int v_close_raw(int fd) { return close(fd); }
static int v_fcntl_raw(int fd, int cmd, unsigned long arg) { return vraw_fcntl(fd, cmd, arg); }
static long v_readlink_raw(const char *p, char *b, unsigned long n) { return vraw_readlink(p, b, n); }
static int v_lstat_raw(const char *p, void *st) { return vraw_lstat(p, st); }
#endif

#include "vchroot_rule.h"

static void v_die(const char *msg) { (void)write(2, msg, v_slen(msg)); _exit(70); }

VCHROOT_HIDDEN void libsystem_vchroot_init(char **apple)
{
	g_active = 0; g_root_len = 0; g_root[0] = '\0';
	if (!apple) return;
	for (char **a = apple; *a; a++) {
		if (!v_starts(*a, "darling_vchroot=")) continue;
		if (set_root(*a + 16) != 0) v_die("libSystem: invalid darling_vchroot\n");
		return;
	}
}

VCHROOT_HIDDEN int vchroot_active(void) { return g_active; }

VCHROOT_HIDDEN int vchroot_unexpand(const char *host, char *out, unsigned long cap) { return v_unexpand(host, out, cap); }

VCHROOT_HIDDEN void libsystem_vchroot_strip(char *path)
{
	char tmp[VCHROOT_MAX];
	if (g_active && path && vchroot_unexpand(path, tmp, sizeof(tmp)) == 0)
		v_copy(path, tmp, v_slen(tmp) + 1);
}

#ifdef VCHROOT_HOST_UNIT
int vchroot_test_set_root(const char *root) { return set_root(root); }
int vchroot_test_resolve(const char *path, int follow_last, int allow_dev, int dirfd, char *out, unsigned long cap, int *errp)
{
	int err = resolve_path(path, follow_last, allow_dev, dirfd, out, cap);
	if (errp) *errp = err;
	return err ? -1 : 0;
}
#else
static int open_follow_last(int flags)
{
	if (flags & V_O_NOFOLLOW) return 0;
	if ((flags & (V_O_CREAT | V_O_EXCL)) == (V_O_CREAT | V_O_EXCL)) return 0;
	return 1;
}

static int v_err_ret(int e) { *v_err() = e; return -1; }
static int remap_or_self(const char *path, int follow_last, int allow_dev, int dirfd, char *buf, const char **out)
{
	if (!g_active || !path || path[0] == '\0') { *out = path; return 0; }
	int err = resolve_path(path, follow_last, allow_dev, dirfd, buf, VCHROOT_MAX);
	if (err) return v_err_ret(err);
	*out = buf; return 0;
}

VCHROOT_HIDDEN long __libsystem_vchroot_open_raw(const char *path, int flags, unsigned int mode)
{
	char buf[VCHROOT_MAX];
	int saved = *v_err();
	const char *p = path;
	if (g_active && path && path[0] != '\0') {
		int err = resolve_path(path, open_follow_last(flags), 1, V_AT_FDCWD, buf, sizeof(buf));
		if (err) { *v_err() = saved; return -err; }
		p = buf;
	}
	int fd = vraw_open(p, flags, mode);
	int err = fd < 0 ? *v_err() : 0;
	*v_err() = saved;
	return fd < 0 ? -err : fd;
}

int open(const char *path, int flags, ...)
{
	unsigned int mode = 0;
	if (flags & V_O_CREAT) { va_list ap; va_start(ap, flags); mode = va_arg(ap, unsigned int); va_end(ap); }
	char buf[VCHROOT_MAX]; const char *p;
	if (remap_or_self(path, open_follow_last(flags), 1, V_AT_FDCWD, buf, &p) < 0) return -1;
	return vraw_open(p, flags, mode);
}

int openat(int dirfd, const char *path, int flags, ...)
{
	unsigned int mode = 0;
	if (flags & V_O_CREAT) { va_list ap; va_start(ap, flags); mode = va_arg(ap, unsigned int); va_end(ap); }
	char buf[VCHROOT_MAX]; const char *p;
	if (remap_or_self(path, open_follow_last(flags), 1, dirfd, buf, &p) < 0) return -1;
	return vraw_openat(dirfd, p, flags, mode);
}

#define V_UNARY(fn, fl, ad, call) int fn { char buf[VCHROOT_MAX]; const char *p; if (remap_or_self(path, fl, ad, V_AT_FDCWD, buf, &p) < 0) return -1; return call; }
V_UNARY(unlink(const char *path), 0, 0, vraw_unlink(p))
V_UNARY(chdir(const char *path), 1, 0, vraw_chdir(p))
V_UNARY(access(const char *path, int mode), 1, 1, vraw_access(p, mode))
V_UNARY(stat(const char *path, void *st), 1, 1, vraw_stat(p, st))
V_UNARY(lstat(const char *path, void *st), 0, 1, vraw_lstat(p, st))

int rmdir(const char *path)
{
	char buf[VCHROOT_MAX]; const char *p;
	if (remap_or_self(path, 0, 0, V_AT_FDCWD, buf, &p) < 0) return -1;
	if (g_active && p && v_eq(p, g_root)) return v_err_ret(V_EBUSY);
	return vraw_rmdir(p);
}

int mkdir(const char *path, unsigned int mode)
{
	char buf[VCHROOT_MAX]; const char *p;
	if (remap_or_self(path, 0, 0, V_AT_FDCWD, buf, &p) < 0) return -1;
	return vraw_mkdir(p, mode);
}

int rename(const char *oldpath, const char *newpath)
{
	char obuf[VCHROOT_MAX], nbuf[VCHROOT_MAX]; const char *op, *np;
	if (remap_or_self(oldpath, 0, 0, V_AT_FDCWD, obuf, &op) < 0) return -1;
	if (remap_or_self(newpath, 0, 0, V_AT_FDCWD, nbuf, &np) < 0) return -1;
	if (g_active && ((op && v_eq(op, g_root)) || (np && v_eq(np, g_root)))) return v_err_ret(V_EBUSY);
	return vraw_rename(op, np);
}

long readlink(const char *path, char *buf, unsigned long bufsiz)
{
	char pbuf[VCHROOT_MAX]; const char *p;
	if (remap_or_self(path, 0, 0, V_AT_FDCWD, pbuf, &p) < 0) return -1;
	return vraw_readlink(p, buf, bufsiz);
}

int fcntl(int fd, int cmd, ...)
{
	/* Reads the optional third argument from [sp], matching the arm64 Darwin STUBV ABI. */
	va_list ap; va_start(ap, cmd); unsigned long arg = va_arg(ap, unsigned long); va_end(ap);
	int rc = vraw_fcntl(fd, cmd, arg);
	if (rc >= 0 && g_active && cmd == V_F_GETPATH && arg != 0)
		libsystem_vchroot_strip((char *)arg);
	return rc;
}
#endif
