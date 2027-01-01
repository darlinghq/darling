/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared guest address window, fd table, and Darwin syscall policy for macOS harnesses (fex_host, ppcg_host). */
#include "guest_sys.h"
#include "gmem.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <unistd.h>

/* The host side of the vchroot rule that libSystem uses too. */
static int *v_err(void) { return &errno; }
static int v_open_raw(const char *p, int f, unsigned int m) { return open(p, f, (mode_t)m); }
static int v_close_raw(int fd) { return close(fd); }
static int v_fcntl_raw(int fd, int cmd, unsigned long arg) { return fcntl(fd, cmd, arg); }
static long v_readlink_raw(const char *p, char *b, unsigned long n) { return readlink(p, b, n); }
static int v_lstat_raw(const char *p, void *st) { return lstat(p, (struct stat *)st); }
#include "libsystem/vchroot_rule.h"
_Static_assert(V_AT_FDCWD == AT_FDCWD && VCHROOT_MAX == MAXPATHLEN, "the rule's constants");

bool guest_sys_in_window(const struct guest_sys *gs, uint64_t g, uint64_t len)
{
	return g < gs->win_size && len <= gs->win_size - g;
}

void *guest_sys_ptr(const struct guest_sys *gs, uint64_t g, uint64_t len)
{
	if (!guest_sys_in_window(gs, g, len)) {
		gs->die_fn("guest address range 0x%llx+0x%llx is outside the guest window", (unsigned long long)g, (unsigned long long)len);
		abort();
	}
	return gs->win + g;
}

bool guest_sys_ok(const struct guest_sys *gs, uint64_t g, uint64_t len, unsigned access)
{
	void *p = guest_sys_ptr(gs, g, len);
	return !gs->use_gmem || len == 0 || gmem_check((uint64_t)p, len, access) == 0;
}

int guest_sys_host_fd(const struct guest_sys *gs, uint64_t fd, unsigned stdio)
{
	if (fd < 3) return ((stdio >> fd) & 1u) ? (int)fd : -1;
	if (!(fd < sizeof gs->fds && gs->fds[fd])) return -1;
	/* a dup keeps the direction of its stdio descriptor. Mask 0 refuses 0 to 2 but accepts their dups in any
	 * direction: such callers must check guest_sys_shares_stdio() if they read or write */
	if (stdio && gs->stdio_dup[fd] && !((stdio >> (gs->stdio_dup[fd] - 1)) & 1u)) return -1;
	return (int)fd;
}

/* 0 for a descriptor that is not a stdio one or a dup of one, else that stdio number plus one. */
static uint8_t stdio_of(const struct guest_sys *gs, uint64_t fd)
{
	if (fd < 3) return (uint8_t)(fd + 1);
	return fd < sizeof gs->stdio_dup ? gs->stdio_dup[fd] : 0;
}

bool guest_sys_shares_stdio(const struct guest_sys *gs, uint64_t fd)
{
	return fd < 3 || (fd < sizeof gs->stdio_dup && gs->stdio_dup[fd]);
}

int guest_sys_own_fd(struct guest_sys *gs, int hfd, uint64_t *ret)
{
	if (hfd < 0 || (size_t)hfd >= sizeof gs->fds) {
		if (hfd >= 0) close(hfd);
		return EMFILE;
	}
	gs->fds[hfd] = true;
	gs->stdio_dup[hfd] = 0;
	*ret = (uint64_t)hfd;
	return 0;
}

bool guest_sys_opens_dev_fd(const char *path, int dirfd, int depth)
{
	char pre[PATH_MAX], link[PATH_MAX], tgt[PATH_MAX];
	struct stat devfd, st;
	size_t n = strlen(path);
	/* without /dev/fd nothing can be compared: refuse */
	if (depth >= 8 || n >= PATH_MAX || stat("/dev/fd", &devfd) != 0) return true;
	/* Compare the directory itself: /.vol, /.resolve and deep trees give names that realpath() cannot resolve. */
	if (path[0] != '/' && fstatat(dirfd, ".", &st, 0) == 0 && st.st_dev == devfd.st_dev && st.st_ino == devfd.st_ino) return true;
	for (size_t plen = n; plen > 0;) {
		snprintf(pre, sizeof pre, "%.*s", (int)plen, path);
		if (fstatat(dirfd, pre, &st, 0) == 0 && st.st_dev == devfd.st_dev && st.st_ino == devfd.st_ino) return true;
		while (plen > 0 && path[plen - 1] == '/') plen--;
		while (plen > 0 && path[plen - 1] != '/') plen--;
	}
	while (n > 1 && path[n - 1] == '/') n--;
	snprintf(pre, sizeof pre, "%.*s", (int)n, path);
	const ssize_t l = readlinkat(dirfd, pre, link, sizeof link - 1);
	if (l <= 0) return false;
	link[l] = 0;
	const char *slash = link[0] == '/' ? NULL : strrchr(pre, '/');
	const int dlen = slash ? (int)(slash - pre) + 1 : 0;
	if (snprintf(tgt, sizeof tgt, "%.*s%s", dlen, pre, link) >= (int)sizeof tgt) return true;
	return guest_sys_opens_dev_fd(tgt, dirfd, depth + 1);
}

int guest_sys_chdir(const char *path)
{
	struct stat devfd, st;
	/* /dev/fd itself may be the working directory, where every relative name is refused. Nothing below it may: a
	 * directory descriptor there belongs to the host process. macOS 26 answers ENOTDIR for it today. */
	const bool itself = stat("/dev/fd", &devfd) == 0 && stat(path, &st) == 0 && st.st_dev == devfd.st_dev && st.st_ino == devfd.st_ino;
	if (!itself && guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) return EACCES;
	return chdir(path) != 0 ? errno : 0;
}

int guest_sys_path(const struct guest_sys *gs, uint64_t g, char *out, size_t cap)
{
	if (!g) return EFAULT;
	for (size_t i = 0; i < cap; i++) {
		if (i > UINT64_MAX - g || !guest_sys_in_window(gs, g + i, 1)) return EFAULT;
		if (!guest_sys_ok(gs, g + i, 1, GMEM_PROT_READ)) return EFAULT;
		const void *p = guest_sys_ptr(gs, g + i, 1);
		if (gs->use_gmem) (void)gmem_host_sync((uint64_t)p, 1, 1);
		out[i] = *(const char *)p;
		if (gs->use_gmem) (void)gmem_host_sync((uint64_t)p, 1, 0);
		if (!out[i]) return 0;
	}
	return ENAMETOOLONG;
}

int guest_sys_open(struct guest_sys *gs, const char *path, int flags, int mode, uint64_t *ret)
{
	if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) return EACCES;
	int fd = open(path, flags, (mode_t)mode);
	if (fd < 0) return errno;
	return guest_sys_own_fd(gs, fd, ret);
}

int guest_sys_openat(struct guest_sys *gs, uint64_t dirfd_arg, const char *path, int flags, int mode, uint64_t *ret)
{
	int dirfd = AT_FDCWD;
	if (path[0] != '/' && (int32_t)dirfd_arg != AT_FDCWD && (dirfd = guest_sys_host_fd(gs, (uint32_t)dirfd_arg, 0)) < 0)
		return EBADF;
	if (guest_sys_opens_dev_fd(path, dirfd, 0)) return EACCES;
	int fd = openat(dirfd, path, flags, (mode_t)mode);
	if (fd < 0) return errno;
	return guest_sys_own_fd(gs, fd, ret);
}

int guest_sys_close(struct guest_sys *gs, uint64_t fd_arg)
{
	int fd = guest_sys_host_fd(gs, fd_arg, 0);
	if (fd < 0) return EBADF;
	gs->fds[fd] = false;
	gs->stdio_dup[fd] = 0;
	return close(fd) != 0 ? errno : 0;
}

int guest_sys_dup(struct guest_sys *gs, uint64_t fd_arg, uint64_t *ret)
{
	uint64_t a = (uint32_t)fd_arg;
	int fd = guest_sys_host_fd(gs, a, 7);
	if (fd < 0) return EBADF;
	uint8_t alias = stdio_of(gs, a);
	fd = dup(fd);
	if (fd < 0) return errno;
	int err = guest_sys_own_fd(gs, fd, ret);
	if (!err) gs->stdio_dup[fd] = alias;
	return err;
}

int guest_sys_dup2(struct guest_sys *gs, uint64_t old_arg, uint64_t new_arg, uint64_t *ret)
{
	uint64_t from = (uint32_t)old_arg, to = (uint32_t)new_arg;
	int fd = guest_sys_host_fd(gs, from, 7);
	if (fd < 0 || to < 3 || to >= sizeof gs->fds || (!gs->fds[to] && fcntl((int)to, F_GETFD) != -1)) return EBADF;
	uint8_t alias = stdio_of(gs, from);
	if (dup2(fd, (int)to) < 0) return errno;
	gs->fds[to] = true;
	gs->stdio_dup[to] = alias;
	*ret = to;
	return 0;
}

int guest_sys_pipe(struct guest_sys *gs, uint64_t *r0, uint64_t *r1)
{
	int p[2], err;
	if (pipe(p) != 0) return errno;
	if ((err = guest_sys_own_fd(gs, p[0], r0))) { close(p[1]); return err; }
	if ((err = guest_sys_own_fd(gs, p[1], r1))) { gs->fds[p[0]] = false; close(p[0]); return err; }
	return 0;
}

int guest_sys_kill(const struct guest_sys *gs, int32_t pid, int32_t sig, uint64_t posix, const char *pc_name, uint64_t pc)
{
	if (posix != 1) {
		gs->die_fn("unsupported guest kill without POSIX semantics at %s 0x%llx", pc_name, (unsigned long long)pc);
		abort();
	}
	if (sig < 0 || sig >= 32) return EINVAL;
	if (sig != 0 && pid != getpid()) return EPERM;
	return kill(pid, sig) != 0 ? errno : 0;
}

int guest_sys_fcntl_check(struct guest_sys *gs, uint64_t fd_arg, int cmd, uint64_t arg, const char *pc_name, uint64_t pc, int *out_fd, uint64_t *out_ret)
{
	if (cmd != F_DUPFD && cmd != F_DUPFD_CLOEXEC && cmd != F_GETFD && cmd != F_SETFD && cmd != F_GETFL && cmd != F_SETFL && cmd != F_GETPATH) {
		gs->die_fn("unsupported guest fcntl command %d at %s 0x%llx", cmd, pc_name, (unsigned long long)pc);
		abort();
	}
	uint64_t a = (uint32_t)fd_arg;
	int fd = guest_sys_host_fd(gs, a, cmd == F_SETFD || cmd == F_SETFL ? 0 : 7);
	if (fd < 0 || (cmd == F_SETFL && guest_sys_shares_stdio(gs, a))) return EBADF;
	*out_fd = fd;
	if (cmd == F_GETPATH) return 0;
	int r = fcntl(fd, cmd, (int)arg);
	if (r < 0) return errno;
	if (cmd == F_DUPFD || cmd == F_DUPFD_CLOEXEC) {
		uint8_t alias = stdio_of(gs, a);
		int err = guest_sys_own_fd(gs, r, out_ret);
		if (!err) gs->stdio_dup[r] = alias;
		return err;
	}
	*out_ret = (uint64_t)r;
	return 0;
}

int guest_sys_ioctl_check(const struct guest_sys *gs, uint64_t fd_arg, uint32_t cmd, const char *pc_name, uint64_t pc, int *out_fd)
{
	uint64_t a = (uint32_t)fd_arg;
	int fd = guest_sys_host_fd(gs, a, cmd == GS_FIOCLEX || cmd == GS_FIONCLEX ? 0 : 7);
	if (fd < 0 || (cmd == GS_FIONBIO && guest_sys_shares_stdio(gs, a))) return EBADF;
	if (cmd != GS_FIONREAD && cmd != GS_FIONBIO && cmd != GS_FIOCLEX && cmd != GS_FIONCLEX &&
	    cmd != GS_TIOCGWINSZ && cmd != GS_TIOCGETA_32 && cmd != GS_TIOCGETA_64) {
		gs->die_fn("unsupported guest ioctl 0x%x at %s 0x%llx", cmd, pc_name, (unsigned long long)pc);
		abort();
	}
	*out_fd = fd;
	return 0;
}

int guest_sys_mmap(struct guest_sys *gs, uint64_t addr, uint64_t len, uint64_t prot, uint64_t flags, int32_t fd, int64_t off, uint64_t *ret)
{
	const uint64_t kinds = GS_MAP_SHARED | GS_MAP_PRIVATE;
	if (!gs->use_gmem || len == 0 || (prot & ~7ull) || (flags & ~(kinds | GS_MAP_FIXED | GS_MAP_ANON)) || __builtin_popcountll(flags & kinds) != 1)
		return EINVAL;
	if (!gs->allow_shared_fixed && ((flags & GS_MAP_SHARED) || (flags & GS_MAP_FIXED))) return EINVAL;
	if (len > gs->win_size) return ENOMEM;
	bool shared = (flags & GS_MAP_SHARED) != 0;
	uint64_t unit = shared ? GMEM_HOST_PAGE : GMEM_PAGE;
	uint64_t rlen = (len + unit - 1) & ~(unit - 1);
	if (rlen < len) return ENOMEM;
	if ((prot & 2) && (prot & 4)) return EACCES;
	int hfd = -1;
	if (!(flags & GS_MAP_ANON) && (hfd = guest_sys_host_fd(gs, (uint64_t)(uint32_t)fd, 0)) < 0) return EBADF;
	if (!(flags & GS_MAP_ANON) && (off < 0 || (off & (int64_t)(unit - 1)))) return EINVAL;
	if (hfd >= 0) {
		struct stat st;
		int fl = fcntl(hfd, F_GETFL);
		if (fl < 0 || fstat(hfd, &st) != 0) return EBADF;
		if (!S_ISREG(st.st_mode)) return ENODEV;
		if ((fl & O_ACCMODE) == O_WRONLY || (shared && (prot & 2) && (fl & O_ACCMODE) != O_RDWR)) return EACCES;
	}
	uint64_t at = (gs->mmap_next + unit - 1) & ~(unit - 1);
	if (flags & GS_MAP_FIXED) {
		if (addr & (unit - 1)) return EINVAL;
		if (!guest_sys_in_window(gs, addr, rlen)) return ENOMEM;
		at = addr;
		gmem_unmap((uint64_t)gs->win + at, rlen);
	} else {
		if (at > gs->mmap_hi || rlen > gs->mmap_hi - at) return ENOMEM;
		gs->mmap_next = at + rlen;
	}
	unsigned gprot = (unsigned)(prot & 3) | (prot & 4 ? GMEM_PROT_READ : 0);
	unsigned gflags = (shared ? GMEM_MAP_SHARED : GMEM_MAP_PRIVATE) | (flags & GS_MAP_ANON ? GMEM_MAP_ANON : 0);
	long r = gmem_map((uint64_t)gs->win + at, rlen, gprot, gflags, hfd, (long)off);
	if (r < 0) return r == GMEM_EWXUNION ? EACCES : (int)(-r);
	*ret = at;
	return 0;
}

/* F_GETPATH's spelling of an existing path: 0 or an errno. */
static int canonical(const char *path, char out[VCHROOT_MAX])
{
	char real[PATH_MAX];
	if (!realpath(path, real)) return errno;
	const int fd = open(real, O_RDONLY | O_NONBLOCK);
	if (fd < 0) return errno;
	const int err = fcntl(fd, F_GETPATH, out) != 0 ? errno : 0;
	close(fd);
	return err;
}

static char g_typed[VCHROOT_MAX]; /* the root as the starter wrote it, which may differ from F_GETPATH's spelling */

int guest_sys_set_root(const char *dir)
{
	char canon[VCHROOT_MAX];
	struct stat st;
	const int err = canonical(dir, canon);
	if (err) return err;
	if (stat(canon, &st) != 0) return errno;
	if (!S_ISDIR(st.st_mode)) return ENOTDIR;
	if (set_root(canon) != 0) return EINVAL;
	size_t n = strlen(dir);
	while (n > 1 && dir[n - 1] == '/') n--;
	if (dir[0] == '/' && n > 1 && n < sizeof g_typed) memcpy(g_typed, dir, n), g_typed[n] = '\0';
	return 0;
}

/* Cuts every `root` out of s; "/" stays where nothing follows. ROOT2 and ROOT.old are other names, so they are left. */
static void cut_root(char *s, const char *root)
{
	const size_t n = strlen(root);
	if (n < 2) return;
	for (char *p = s; (p = strstr(p, root));) {
		char *end = p + n;
		if (*end && !strchr("/:;,\"'", *end)) { p = end; continue; }
		if (*end != '/') *p++ = '/';
		memmove(p, end, strlen(end) + 1);
	}
}

void guest_sys_hide_root(const struct guest_sys *gs, char *s)
{
	if (!gs->vchroot) return;
	cut_root(s, g_root);
	/* /tmp and /var are links to /private. A root that is /private/tmp itself has the short form /tmp, which is a guest path too: it stays */
	const char *const other[] = { g_typed, v_starts(g_root, "/private/") ? g_root + 8 : "" };
	for (int i = 0; i < 2; i++)
		if (other[i][0] && strchr(other[i] + 1, '/')) cut_root(s, other[i]);
}

int guest_sys_image(const char *path, char *out, size_t cap)
{
	char canon[VCHROOT_MAX], guest[VCHROOT_MAX];
	const int err = canonical(path, canon);
	if (err) return err;
	if (v_unexpand(canon, guest, sizeof guest) != 0) return EACCES;
	return (size_t)snprintf(out, cap, "%s", canon) >= cap ? ENAMETOOLONG : 0;
}

int guest_sys_root_lookup(const char *guest, char *out, size_t cap)
{
	struct stat st;
	if (!g_active || guest[0] != '/') return ENOENT;
	const int err = resolve_path(guest, 1, 0, AT_FDCWD, out, cap);
	if (err) return err;
	if (stat(out, &st) != 0) return errno;
	return S_ISREG(st.st_mode) ? 0 : ENOENT;
}

const char *guest_sys_show(const struct guest_sys *gs, const char *host, char *buf, size_t cap)
{
	return gs->vchroot && v_unexpand(host, buf, cap) == 0 ? buf : host;
}

int guest_sys_enter_root(void)
{
	char here[VCHROOT_MAX], guest[VCHROOT_MAX];
	if (canonical(".", here) == 0 && v_unexpand(here, guest, sizeof guest) == 0) return 0;
	return chdir(g_root) != 0 ? errno : 0;
}

/* The guest's path `raw` as the host path to use. Without vchroot it is `raw` itself. */
static int map_path(const struct guest_sys *gs, const char *raw, int dirfd, unsigned how, char *out, size_t cap)
{
	if (!gs->vchroot || !raw[0]) return (size_t)snprintf(out, cap, "%s", raw) >= cap ? ENAMETOOLONG : 0;
	/* refused both as the guest names it and as it comes out */
	if (guest_sys_opens_dev_fd(raw, dirfd, 0)) return EACCES;
	const int err = resolve_path(raw, (how & GS_PATH_FOLLOW) != 0, (how & GS_PATH_DEV) != 0, dirfd, out, cap);
	if (err) return err;
	if (guest_sys_opens_dev_fd(out, AT_FDCWD, 0)) return EACCES;
	return (how & GS_PATH_NOTROOT) && strcmp(out, g_root) == 0 ? EBUSY : 0;
}

int guest_sys_vpath(const struct guest_sys *gs, uint64_t g, unsigned how, char *out, size_t cap)
{
	char raw[VCHROOT_MAX];
	const int err = guest_sys_path(gs, g, raw, sizeof raw);
	return err ? err : map_path(gs, raw, AT_FDCWD, how, out, cap);
}

int guest_sys_vopen(struct guest_sys *gs, uint64_t dirfd_arg, uint64_t g, int flags, int mode, uint64_t *ret)
{
	char raw[VCHROOT_MAX], path[VCHROOT_MAX];
	int err, dirfd = AT_FDCWD;
	if ((err = guest_sys_path(gs, g, raw, sizeof raw))) return err;
	/* without vchroot guest_sys_openat() looks at the folder handle itself */
	const int32_t at = (int32_t)dirfd_arg;
	if (gs->vchroot && raw[0] != '/' && at != AT_FDCWD && (dirfd = guest_sys_host_fd(gs, (uint32_t)at, 0)) < 0) return EBADF;
	const bool follow = !(flags & (O_NOFOLLOW | O_SYMLINK)) && (flags & (O_CREAT | O_EXCL)) != (O_CREAT | O_EXCL);
	if ((err = map_path(gs, raw, dirfd, (follow ? GS_PATH_FOLLOW : 0) | GS_PATH_DEV, path, sizeof path))) return err;
	/* the mapped path has no links left: refuse one that appears after the look at it. With O_SYMLINK a last link still opens as itself */
	if (gs->vchroot) flags = (flags & ~O_NOFOLLOW) | O_NOFOLLOW_ANY;
	return guest_sys_openat(gs, dirfd_arg, path, flags, mode, ret);
}

int guest_sys_vgetpath(const struct guest_sys *gs, int fd, char out[1024])
{
	char host[VCHROOT_MAX];
	if (fcntl(fd, F_GETPATH, host) != 0) return errno;
	if (!gs->vchroot || is_safe_dev(host)) {
		memcpy(out, host, strlen(host) + 1);
		return 0;
	}
	return v_unexpand(host, out, VCHROOT_MAX) != 0 ? EACCES : 0;
}
