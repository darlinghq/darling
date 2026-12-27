/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest-side vchroot path remapping for private libSystem.B.dylib. All state is in .bss (zero rebase opcodes).
 * Compiles freestanding for arm64 Darwin and with -DVCHROOT_HOST_UNIT for host unit tests. */
#include "libsystem_vchroot.h"

#define V_ENOENT 2
#define V_EBADF 9
#define V_EACCES 13
#define V_EBUSY 16
#define V_ENOTDIR 20
#define V_EINVAL 22
#define V_ELOOP 62
#define V_ENAMETOOLONG 63
#define V_AT_FDCWD (-2)
#define V_O_RDONLY 0
#define V_O_NOFOLLOW 0x0100
#define V_O_CREAT 0x0200
#define V_O_EXCL 0x0800
#define V_F_GETPATH 50
#define V_S_IFMT 0170000
#define V_S_IFDIR 0040000

static unsigned long v_slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }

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
static void v_die(const char *msg) { (void)write(2, msg, v_slen(msg)); _exit(70); }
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
static void v_die(const char *msg) { (void)write(2, msg, v_slen(msg)); _exit(70); }
#endif

static char g_root[VCHROOT_MAX]; static unsigned long g_root_len; static int g_active;
static int v_eq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int v_starts(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static void v_copy(char *d, const char *s, unsigned long n) { for (unsigned long i = 0; i < n; i++) d[i] = s[i]; }

static int set_root(const char *val)
{
	if (!val || val[0] != '/') return -1;
	unsigned long n = v_slen(val);
	while (n > 1 && val[n - 1] == '/') n--;
	if (n <= 1 || n >= VCHROOT_MAX) return -1;
	for (unsigned long i = 0; i < n; i++) {
		if (val[i] != '/') continue;
		if (i + 1 < n && val[i + 1] == '/') return -1;
		if (i + 1 < n && val[i + 1] == '.' && (i + 2 == n || val[i + 2] == '/')) return -1;
		if (i + 2 < n && val[i + 1] == '.' && val[i + 2] == '.' && (i + 3 == n || val[i + 3] == '/')) return -1;
	}
	v_copy(g_root, val, n); g_root[n] = '\0'; g_root_len = n; g_active = 1;
	return 0;
}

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

VCHROOT_HIDDEN int vchroot_unexpand(const char *host, char *out, unsigned long cap)
{
	if (!g_active || !host || !out || cap < 2 || !v_starts(host, g_root)) return -1;
	const char *rest = host + g_root_len;
	if (*rest == '\0') { out[0] = '/'; out[1] = '\0'; return 0; }
	if (*rest != '/') return -1;
	unsigned long n = v_slen(rest);
	if (n + 1 > cap) return -1;
	v_copy(out, rest, n + 1);
	return 0;
}

VCHROOT_HIDDEN void libsystem_vchroot_strip(char *path)
{
	char tmp[VCHROOT_MAX];
	if (g_active && path && vchroot_unexpand(path, tmp, sizeof(tmp)) == 0)
		v_copy(path, tmp, v_slen(tmp) + 1);
}

static int is_safe_dev(const char *g)
{
	return v_eq(g, "/dev/null") || v_eq(g, "/dev/zero") || v_eq(g, "/dev/urandom") ||
		v_eq(g, "/dev/random") || v_eq(g, "/dev/tty");
}

static int join_host(const char *g, char *out, unsigned long cap)
{
	unsigned long glen = v_slen(g);
	if (glen == 1 && g[0] == '/') {
		if (g_root_len + 1 > cap) return V_ENAMETOOLONG;
		v_copy(out, g_root, g_root_len + 1);
		return 0;
	}
	if (g_root_len + glen + 1 > cap) return V_ENAMETOOLONG;
	v_copy(out, g_root, g_root_len);
	v_copy(out + g_root_len, g, glen + 1);
	return 0;
}

static long probe_readlink(const char *host, char *buf, unsigned long cap)
{
	int saved = *v_err();
	long r = v_readlink_raw(host, buf, cap);
	int err = r < 0 ? *v_err() : 0;
	*v_err() = saved;
	return r < 0 ? -err : r;
}

static int probe_isdir(const char *host)
{
	struct { int dev; unsigned short mode; unsigned char pad[138]; } st;
	int saved = *v_err(), rc = v_lstat_raw(host, &st);
	int err = rc < 0 ? *v_err() : ((st.mode & V_S_IFMT) == V_S_IFDIR ? 0 : V_ENOTDIR);
	*v_err() = saved;
	return err;
}

static int base_dir_for(int dirfd, char *cur, unsigned long *cur_len)
{
	char host[VCHROOT_MAX];
	int saved = *v_err(), err = 0;
	if (dirfd == V_AT_FDCWD) {
		int fd = v_open_raw(".", V_O_RDONLY, 0);
		if (fd < 0) { err = *v_err(); *v_err() = saved; return err; }
		if (v_fcntl_raw(fd, V_F_GETPATH, (unsigned long)host) < 0) err = *v_err();
		(void)v_close_raw(fd);
	} else if (dirfd >= 0) {
		if (v_fcntl_raw(dirfd, V_F_GETPATH, (unsigned long)host) < 0) err = *v_err();
	} else {
		*v_err() = saved;
		return V_EBADF;
	}
	*v_err() = saved;
	if (err) return err;
	if (vchroot_unexpand(host, cur, VCHROOT_MAX) != 0) return V_EACCES;
	if (dirfd >= 0 && (err = probe_isdir(host)) != 0) return err;
	*cur_len = v_slen(cur);
	return 0;
}

static void pop_component(char *cur, unsigned long *cur_len)
{
	if (*cur_len <= 1) { cur[0] = '/'; cur[1] = '\0'; *cur_len = 1; return; }
	while (*cur_len > 1 && cur[*cur_len - 1] != '/') (*cur_len)--;
	if (*cur_len > 1) (*cur_len)--;
	cur[*cur_len] = '\0';
}

static int emit_path(const char *src, int want_dir, char *out, unsigned long cap)
{
	unsigned long len = v_slen(src);
	int add_slash = (want_dir && !(len == 1 && src[0] == '/'));
	if (len + (unsigned long)add_slash + 1 > cap) return V_ENAMETOOLONG;
	v_copy(out, src, len);
	if (add_slash) out[len++] = '/';
	out[len] = '\0';
	return 0;
}

static int resolve_path(const char *path, int follow_last, int allow_dev, int dirfd, char *out, unsigned long cap)
{
	char cur[VCHROOT_MAX], rem[VCHROOT_MAX], next_rem[VCHROOT_MAX], host[VCHROOT_MAX], linkbuf[VCHROOT_MAX];
	unsigned long cur_len = 1;

	if (!path) return V_EINVAL;
	if (path[0] == '\0') return V_ENOENT;
	unsigned long plen = v_slen(path);
	if (plen >= sizeof(rem)) return V_ENAMETOOLONG;
	v_copy(rem, path, plen + 1);

	if (rem[0] == '/') {
		cur[0] = '/'; cur[1] = '\0';
	} else {
		int berr = base_dir_for(dirfd, cur, &cur_len);
		if (berr) return berr;
	}

	unsigned long pos = 0;
	int symlinks = 0, want_dir = 0;
	while (rem[pos]) {
		while (rem[pos] == '/') pos++;
		if (!rem[pos]) break;
		unsigned long cs = pos;
		while (rem[pos] && rem[pos] != '/') pos++;
		unsigned long ce = pos, clen = ce - cs;
		int has_slash = (rem[ce] == '/');
		unsigned long after = ce;
		while (rem[after] == '/') after++;
		int more = (rem[after] != '\0');

		if (clen == 1 && rem[cs] == '.') { if (!more) want_dir = 1; continue; }
		if (clen == 2 && rem[cs] == '.' && rem[cs + 1] == '.') {
			if (cur_len > 1) {
				int jerr = join_host(cur, host, sizeof(host)); if (jerr) return jerr;
				int derr = probe_isdir(host); if (derr) return derr;
			}
			pop_component(cur, &cur_len); if (!more) want_dir = 1;
			continue;
		}
		unsigned long add = (cur_len > 1 ? 1 : 0) + clen;
		if (cur_len + add >= sizeof(cur)) return V_ENAMETOOLONG;
		if (cur_len > 1) cur[cur_len++] = '/';
		v_copy(cur + cur_len, rem + cs, clen);
		cur_len += clen;
		cur[cur_len] = '\0';
		want_dir = (has_slash && !more);

		if (more || has_slash || follow_last) {
			int jerr = join_host(cur, host, sizeof(host));
			if (jerr) return jerr;
			long n = probe_readlink(host, linkbuf, sizeof(linkbuf));
			if (n >= 0) {
				if (++symlinks > VCHROOT_MAX_SYMLINKS) return V_ELOOP;
				if (n == 0) return V_ENOENT;
				if ((unsigned long)n >= sizeof(linkbuf)) return V_ENAMETOOLONG;
				linkbuf[n] = '\0';
				if (linkbuf[0] == '/') { cur[0] = '/'; cur[1] = '\0'; cur_len = 1; }
				else pop_component(cur, &cur_len);
				unsigned long tail = v_slen(rem + after);
				unsigned long sep = (has_slash && linkbuf[n - 1] != '/') ? 1 : 0;
				if ((unsigned long)n + sep + tail >= sizeof(next_rem)) return V_ENAMETOOLONG;
				v_copy(next_rem, linkbuf, (unsigned long)n);
				if (sep) next_rem[n] = '/';
				v_copy(next_rem + n + sep, rem + after, tail + 1);
				v_copy(rem, next_rem, (unsigned long)n + sep + tail + 1);
				pos = 0;
			}
		}
	}

	int jerr = join_host(cur, host, sizeof(host));
	if (jerr) return jerr;
	if (allow_dev && is_safe_dev(cur)) {
		char probe[2];
		if (probe_readlink(host, probe, sizeof(probe)) == -V_ENOENT)
			return emit_path(cur, want_dir, out, cap);
	}
	return emit_path(host, want_dir && !(cur_len == 1 && cur[0] == '/'), out, cap);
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
