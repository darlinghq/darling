/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared guest address window, fd table, and Darwin syscall policy for macOS harnesses (fex_host, ppcg_host). */
#include "guest_sys.h"
#include "gmem.h"
#include "winalloc.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

extern ssize_t __getdirentries64(int fd, void *buf, size_t nbytes, off_t *basep); /* libSystem, any host arch */

/* The fd table: one lock for every read and write of fds and stdio_dup, held over no host call that can block. open can
 * (a FIFO), and so can close and a dup2 onto an open descriptor: macOS makes them wait for a read in progress on a
 * terminal or FIFO, which another guest thread may have to end through this table. Those two mark the number busy instead,
 * and only a call that holds the same number (close, dup2 onto it, fd_hold) waits for it. */
static pthread_mutex_t g_fd_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_fd_free = PTHREAD_COND_INITIALIZER;
static bool g_fd_busy[256];

static void fd_lock(void) { if (pthread_mutex_lock(&g_fd_lock)) abort(); }
static void fd_unlock(void) { if (pthread_mutex_unlock(&g_fd_lock)) abort(); }
/* both with the lock held */
static void fd_wait_free(uint64_t fd) { while (fd < sizeof g_fd_busy && g_fd_busy[fd]) if (pthread_cond_wait(&g_fd_free, &g_fd_lock)) abort(); }
static void fd_done(uint64_t fd) { g_fd_busy[fd] = false; if (pthread_cond_broadcast(&g_fd_free)) abort(); }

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

static int host_fd(const struct guest_sys *gs, uint64_t fd, unsigned stdio)
{
	if (fd < 3) return ((stdio >> fd) & 1u) ? (int)fd : -1;
	return fd < sizeof gs->fds && gs->fds[fd] ? (int)fd : -1;
}

int guest_sys_host_fd(const struct guest_sys *gs, uint64_t fd, unsigned stdio)
{
	fd_lock();
	const int r = host_fd(gs, fd, stdio);
	fd_unlock();
	return r;
}

static bool shares_stdio(const struct guest_sys *gs, uint64_t fd)
{
	return fd < 3 || (fd < sizeof gs->stdio_dup && gs->stdio_dup[fd]);
}

bool guest_sys_shares_stdio(const struct guest_sys *gs, uint64_t fd)
{
	fd_lock();
	const bool r = shares_stdio(gs, fd);
	fd_unlock();
	return r;
}

/* For a call that checks a number and then uses it. In one hold: the guest owns fd (never 0 to 2), its stdio mark, and
 * the number marked busy, so that no close or dup2 puts another file on it until fd_release. A second holder of the number
 * waits for the first. -1, and nothing marked, if the guest does not own it. Not for a call that can block for long. */
static int fd_hold(const struct guest_sys *gs, uint64_t fd, bool *alias)
{
	fd_lock();
	fd_wait_free(fd);
	const int r = host_fd(gs, fd, 0);
	if (r >= 0) {
		g_fd_busy[r] = true;
		*alias = shares_stdio(gs, fd);
	}
	fd_unlock();
	return r;
}

static void fd_release(int fd)
{
	if (fd < 0) return;
	fd_lock();
	fd_done((uint64_t)fd);
	fd_unlock();
}

static int own_fd(struct guest_sys *gs, int hfd, uint64_t *ret)
{
	if (hfd < 0 || (size_t)hfd >= sizeof gs->fds) {
		if (hfd >= 0) close(hfd);
		return EMFILE;
	}
	gs->fds[hfd] = true;
	gs->stdio_dup[hfd] = false;
	*ret = (uint64_t)hfd;
	return 0;
}

int guest_sys_own_fd(struct guest_sys *gs, int hfd, uint64_t *ret)
{
	fd_lock();
	const int r = own_fd(gs, hfd, ret);
	fd_unlock();
	return r;
}

static bool is_dev_fd_path(const char *p)
{
	return strcmp(p, "/dev/fd") == 0 || strncmp(p, "/dev/fd/", 8) == 0;
}

bool guest_sys_opens_dev_fd(const char *path, int dirfd, int depth)
{
	char full[2048], dir[PATH_MAX], res[PATH_MAX], link[1024], tgt[2048];
	if (path[0] != '/' && dirfd != AT_FDCWD) {
		if (fcntl(dirfd, F_GETPATH, dir) != 0) return false;
		snprintf(full, sizeof full, "%s/%s", dir, path);
	} else {
		snprintf(full, sizeof full, "%s", path);
	}
	if (full[0] != '/' && realpath(".", res) && is_dev_fd_path(res)) return true;
	/* Walk full and each parent prefix so /dev/fd, /dev/fd/N/, and /dev/./fd/N/sub all match. */
	size_t plen = strlen(full);
	while (plen > 0) {
		snprintf(dir, sizeof dir, "%.*s", (int)plen, full);
		if (realpath(dir, res) && is_dev_fd_path(res)) return true;
		while (plen > 0 && full[plen - 1] == '/') plen--;
		while (plen > 0 && full[plen - 1] != '/') plen--;
	}
	const char *slash = strrchr(full, '/');
	const int dlen = slash ? (int)(slash - full) + 1 : 0;
	if (depth >= 8) return true;
	const ssize_t n = readlink(full, link, sizeof link - 1);
	if (n <= 0) return false;
	link[n] = 0;
	if (link[0] == '/') snprintf(tgt, sizeof tgt, "%s", link);
	else snprintf(tgt, sizeof tgt, "%.*s%s", dlen, full, link);
	return guest_sys_opens_dev_fd(tgt, AT_FDCWD, depth + 1);
}

int guest_sys_path(const struct guest_sys *gs, uint64_t g, char *out, size_t cap)
{
	if (!g) return EFAULT;
	for (size_t i = 0; i < cap; i++) {
		if (i > UINT64_MAX - g || !guest_sys_in_window(gs, g + i, 1)) return EFAULT;
		const void *p = guest_sys_ptr(gs, g + i, 1);
		if (gs->use_gmem && gmem_pin((uint64_t)p, 1, GMEM_PROT_READ) != 0) return EFAULT;
		out[i] = *(const char *)p;
		if (gs->use_gmem) gmem_unpin((uint64_t)p, 1);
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

/* A second descriptor of the file behind fd, above the guest's table where the descriptor limit allows it; -1 with none
 * free. Closing it drops the process's record locks on that file: see the condition in fcntl_check_locked. */
static int private_copy(int fd)
{
	const int table = (int)sizeof ((struct guest_sys *)0)->fds;
	int copy = fcntl(fd, F_DUPFD_CLOEXEC, table);
	struct rlimit r;
	if (copy >= 0 || getrlimit(RLIMIT_NOFILE, &r) != 0) return copy;
	/* the limit is no higher than the table: the highest free number, so that the lowest stays the next one handed out */
	errno = 0;
	for (int n = r.rlim_cur < (rlim_t)table ? (int)r.rlim_cur - 1 : table - 1; copy < 0 && n >= 3 && errno != EBADF; n--) copy = fcntl(fd, F_DUPFD_CLOEXEC, n);
	return copy;
}

int guest_sys_openat(struct guest_sys *gs, uint64_t dirfd_arg, const char *path, int flags, int mode, uint64_t *ret)
{
	int dirfd = AT_FDCWD, copy = -1;
	if (path[0] != '/' && (int32_t)dirfd_arg != AT_FDCWD) {
		/* A copy, so that the directory tested for /dev/fd is the one opened from. No mark: an open can wait for long (a
		 * FIFO), and a close of the directory must not wait with it. */
		fd_lock();
		/* While the kernel replaces a number in a dup2, a copy of it fails with EBADF: the mark says to wait. */
		while ((dirfd = host_fd(gs, (uint32_t)dirfd_arg, 0)) >= 0 && (copy = private_copy(dirfd)) < 0 && g_fd_busy[dirfd])
			fd_wait_free((uint64_t)dirfd);
		fd_unlock();
		if (dirfd < 0) return EBADF;
		if (copy < 0) return EMFILE;
		dirfd = copy;
	}
	int err = 0;
	if (guest_sys_opens_dev_fd(path, dirfd, 0)) err = EACCES;
	int fd = err ? -1 : openat(dirfd, path, flags, (mode_t)mode);
	if (!err && fd < 0) err = errno;
	if (copy >= 0) close(copy); /* of the directory */
	return err ? err : guest_sys_own_fd(gs, fd, ret);
}

int guest_sys_close(struct guest_sys *gs, uint64_t fd_arg)
{
	fd_lock();
	fd_wait_free(fd_arg);
	int fd = host_fd(gs, fd_arg, 0);
	if (fd < 0) {
		fd_unlock();
		return EBADF;
	}
	/* gone from the table first: nothing may use a number that is being closed */
	gs->fds[fd] = false;
	gs->stdio_dup[fd] = false;
	g_fd_busy[fd] = true;
	fd_unlock();
	const int r = close(fd) != 0 ? errno : 0;
	fd_lock();
	fd_done((uint64_t)fd);
	fd_unlock();
	return r;
}

static int dup_locked(struct guest_sys *gs, uint64_t fd_arg, uint64_t *ret)
{
	uint64_t a = (uint32_t)fd_arg;
	int fd = host_fd(gs, a, 7);
	if (fd < 0) return EBADF;
	bool alias = shares_stdio(gs, a);
	fd = dup(fd);
	if (fd < 0) return errno;
	int err = own_fd(gs, fd, ret);
	if (!err) gs->stdio_dup[fd] = alias;
	return err;
}

int guest_sys_dup(struct guest_sys *gs, uint64_t fd_arg, uint64_t *ret)
{
	fd_lock();
	const int r = dup_locked(gs, fd_arg, ret);
	fd_unlock();
	return r;
}

int guest_sys_dup2(struct guest_sys *gs, uint64_t old_arg, uint64_t new_arg, uint64_t *ret)
{
	uint64_t from = (uint32_t)old_arg, to = (uint32_t)new_arg;
	int err = 0;
	fd_lock();
again:
	fd_wait_free(to);
	int fd = host_fd(gs, from, 7);
	if (fd < 0 || to < 3 || to >= sizeof gs->fds || (!gs->fds[to] && fcntl((int)to, F_GETFD) != -1)) {
		fd_unlock();
		return EBADF;
	}
	bool alias = shares_stdio(gs, from);
	if (from != to && fcntl((int)to, F_GETFD) == -1) { /* nothing to close, so nothing to wait for */
		if (dup2(fd, (int)to) < 0) err = errno;
	} else if (from != to) {
		/* A private copy of the source, so that only the target is held while dup2 waits: a close of the source, or a
		 * dup2 the other way round, goes on. It keeps that file open as long. */
		const int copy = private_copy(fd);
		/* With no number free for a copy the source is marked too, both marks in one step, and a close of it waits.
		 * stdio cannot be closed or replaced by the guest. */
		const bool mark_from = copy < 0 && from >= 3;
		if (mark_from && g_fd_busy[from]) {
			fd_wait_free(from);
			goto again;
		}
		const bool was = gs->stdio_dup[to];
		gs->stdio_dup[to] = was || alias; /* the stricter of the two while it may be either */
		g_fd_busy[to] = true;
		if (mark_from) g_fd_busy[from] = true;
		fd_unlock();
		if (dup2(copy < 0 ? fd : copy, (int)to) < 0) err = errno;
		if (copy >= 0) close(copy);
		fd_lock();
		gs->stdio_dup[to] = was;
		fd_done(to);
		if (mark_from) fd_done(from);
	}
	if (err) {
		fd_unlock();
		return err;
	}
	gs->fds[to] = true;
	gs->stdio_dup[to] = alias;
	*ret = to;
	fd_unlock();
	return 0;
}

static int pipe_locked(struct guest_sys *gs, uint64_t *r0, uint64_t *r1)
{
	int p[2], err;
	if (pipe(p) != 0) return errno;
	if ((err = own_fd(gs, p[0], r0))) { close(p[1]); return err; }
	if ((err = own_fd(gs, p[1], r1))) { gs->fds[p[0]] = false; close(p[0]); return err; }
	return 0;
}

int guest_sys_pipe(struct guest_sys *gs, uint64_t *r0, uint64_t *r1)
{
	fd_lock();
	const int r = pipe_locked(gs, r0, r1);
	fd_unlock();
	return r;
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

static int fcntl_check_locked(struct guest_sys *gs, uint64_t fd_arg, int cmd, uint64_t arg, const char *pc_name, uint64_t pc, int *out_fd, uint64_t *out_ret)
{
	/* Before F_SETLK or another record lock is allowed here: closing any descriptor of a file drops the process's locks on
	 * it, so the copies private_copy makes must be replaced first. guest_sys_dup2 closes one of its source, and
	 * guest_sys_openat one of its dirfd (a directory takes a read lock too). */
	if (cmd != F_DUPFD && cmd != F_DUPFD_CLOEXEC && cmd != F_GETFD && cmd != F_SETFD && cmd != F_GETFL && cmd != F_SETFL && cmd != F_GETPATH) {
		gs->die_fn("unsupported guest fcntl command %d at %s 0x%llx", cmd, pc_name, (unsigned long long)pc);
		abort();
	}
	uint64_t a = (uint32_t)fd_arg;
	int fd = host_fd(gs, a, cmd == F_SETFD || cmd == F_SETFL ? 0 : 7);
	if (fd < 0 || (cmd == F_SETFL && shares_stdio(gs, a))) return EBADF;
	*out_fd = fd;
	if (cmd == F_GETPATH) return 0;
	int r = fcntl(fd, cmd, (int)arg);
	if (r < 0) return errno;
	if (cmd == F_DUPFD || cmd == F_DUPFD_CLOEXEC) {
		bool alias = shares_stdio(gs, a);
		int err = own_fd(gs, r, out_ret);
		if (!err) gs->stdio_dup[r] = alias;
		return err;
	}
	*out_ret = (uint64_t)r;
	return 0;
}

int guest_sys_fcntl_check(struct guest_sys *gs, uint64_t fd_arg, int cmd, uint64_t arg, const char *pc_name, uint64_t pc, int *out_fd, uint64_t *out_ret)
{
	fd_lock();
	const int r = fcntl_check_locked(gs, fd_arg, cmd, arg, pc_name, pc, out_fd, out_ret);
	fd_unlock();
	return r;
}

/* FIONBIO changes the open file, which stdio shares with whoever started the guest */
static bool stdio_refused(uint32_t cmd, bool alias)
{
	return cmd == GS_FIONBIO && alias;
}

/* The stdio numbers an ioctl may name, for the check and for a call that looks the number up again. FIOCLEX and FIONCLEX
 * change what F_SETFD changes, which stdio refuses. */
static unsigned ioctl_stdio(uint32_t cmd) { return cmd == GS_FIOCLEX || cmd == GS_FIONCLEX ? 0 : 7; }

int guest_sys_ioctl_check(const struct guest_sys *gs, uint64_t fd_arg, uint32_t cmd, const char *pc_name, uint64_t pc, int *out_fd)
{
	uint64_t a = (uint32_t)fd_arg;
	int fd = guest_sys_host_fd(gs, a, ioctl_stdio(cmd));
	if (fd < 0 || stdio_refused(cmd, guest_sys_shares_stdio(gs, a))) return EBADF;
	if (cmd != GS_FIONREAD && cmd != GS_FIONBIO && cmd != GS_FIOCLEX && cmd != GS_FIONCLEX &&
	    cmd != GS_TIOCGWINSZ && cmd != GS_TIOCGETA_32 && cmd != GS_TIOCGETA_64) {
		gs->die_fn("unsupported guest ioctl 0x%x at %s 0x%llx", cmd, pc_name, (unsigned long long)pc);
		abort();
	}
	*out_fd = fd;
	return 0;
}

int guest_sys_fionbio(const struct guest_sys *gs, uint64_t fd_arg, int on)
{
	bool alias = false;
	const int fd = fd_hold(gs, (uint32_t)fd_arg, &alias);
	if (fd < 0) return EBADF;
	const int err = stdio_refused(GS_FIONBIO, alias) ? EBADF : ioctl(fd, GS_FIONBIO, &on) != 0 ? errno : 0;
	fd_release(fd);
	return err;
}

int guest_sys_fioclex(const struct guest_sys *gs, uint64_t fd_arg, uint32_t cmd)
{
	/* it cannot block, so the fd lock is kept over the call: no mark, and a number in a close is no longer listed */
	fd_lock();
	const int fd = host_fd(gs, (uint32_t)fd_arg, ioctl_stdio(cmd));
	const int err = fd < 0 ? EBADF : ioctl(fd, cmd, NULL) != 0 ? errno : 0;
	fd_unlock();
	return err;
}

int guest_sys_ftruncate(const struct guest_sys *gs, uint64_t fd_arg, off_t len)
{
	bool alias = false;
	const int fd = fd_hold(gs, (uint32_t)fd_arg, &alias);
	if (fd < 0) return EBADF;
	const int err = alias ? EBADF : ftruncate(fd, len) != 0 ? errno : 0;
	fd_release(fd);
	return err;
}

int guest_sys_futimes(const struct guest_sys *gs, uint64_t fd_arg, const struct timeval *tv)
{
	bool alias = false;
	const int fd = fd_hold(gs, (uint32_t)fd_arg, &alias);
	if (fd < 0) return EBADF;
	const int err = alias ? EBADF : futimes(fd, tv) != 0 ? errno : 0;
	fd_release(fd);
	return err;
}

ssize_t guest_sys_getdirentries(const struct guest_sys *gs, uint64_t fd_arg, void *buf, size_t len, int64_t *pos)
{
	bool alias = false;
	const int fd = fd_hold(gs, (uint32_t)fd_arg, &alias);
	off_t base = 0;
	ssize_t n = -1;
	int err = EBADF;
	if (fd >= 0 && !alias) {
		n = __getdirentries64(fd, buf, len, &base);
		err = errno;
		if (n >= 0) *pos = base;
	}
	fd_release(fd);
	if (n < 0) errno = err;
	return n;
}

void guest_sys_invalidate(const struct guest_sys *gs, uint64_t addr, uint64_t len)
{
	if (gs->invalidate && len) gs->invalidate(addr, len);
}

/* The part of guest_sys_mmap after the descriptor is chosen: hfd is the number it holds, or -1 for anonymous memory. */
static int map_fd(struct guest_sys *gs, uint64_t addr, uint64_t rlen, uint64_t unit, bool shared, uint64_t prot, uint64_t flags, int hfd, bool alias, int64_t off, uint64_t *ret)
{
	if (!(flags & GS_MAP_ANON) && (off < 0 || (off & (int64_t)(unit - 1)))) return EINVAL;
	if (hfd >= 0) {
		struct stat st;
		int fl = fcntl(hfd, F_GETFL);
		if (fl < 0 || fstat(hfd, &st) != 0) return EBADF;
		if (!S_ISREG(st.st_mode)) return ENODEV;
		/* a dup of stdin or stdout can be a file the guest may use in one direction only: a shared map reads and, after
		 * mprotect, writes it whatever prot says */
		if (shared && alias) return EACCES;
		if ((fl & O_ACCMODE) == O_WRONLY || (shared && (prot & 2) && (fl & O_ACCMODE) != O_RDWR)) return EACCES;
	}
	uint64_t at = 0;
	unsigned gprot = (unsigned)(prot & 3) | (prot & 4 ? GMEM_PROT_READ : 0);
	unsigned gflags = (shared ? GMEM_MAP_SHARED : GMEM_MAP_PRIVATE) | (flags & GS_MAP_ANON ? GMEM_MAP_ANON : 0);
	long r;
	if (flags & GS_MAP_FIXED) {
		if (addr & (unit - 1)) return EINVAL;
		if (!guest_sys_in_window(gs, addr, rlen)) return ENOMEM;
		at = addr;
		/* One hold of win_lock over reserve, unmap, map and rollback: a munmap or another fixed map of the range between
		 * the steps would otherwise free or remap what this call is still building. */
		win_lock();
		int wr = win_reserve(at, rlen, WIN_OWNER_GUEST);
		long ur = wr ? 0 : gmem_unmap((uint64_t)gs->win + at, rlen); /* it can fail after it unmapped, so the hook runs either way */
		r = wr ? 0 : gmem_map((uint64_t)gs->win + at, rlen, gprot, gflags, hfd, (long)off);
		/* Free only a range known to be unmapped: after a refused or failed unmap it may still be mapped, and a
		 * leaked range is safe where a reused one is not. */
		if (!wr && r < 0 && ur == 0) win_free(at, rlen, WIN_OWNER_ANY);
		win_unlock();
		if (wr) return ENOMEM;
		guest_sys_invalidate(gs, at, rlen); /* also when the new map failed: the old pages may be gone */
	} else {
		win_lock();
		if (win_alloc(rlen, unit, WIN_OWNER_GUEST, &at) != 0) {
			win_unlock();
			return ENOMEM;
		}
		r = gmem_map((uint64_t)gs->win + at, rlen, gprot, gflags, hfd, (long)off);
		if (r < 0) win_free(at, rlen, WIN_OWNER_ANY);
		win_unlock();
		if (r >= 0) guest_sys_invalidate(gs, at, rlen); /* the decoder may have cached this range as not executable */
	}
	if (r < 0) return r == GMEM_EWXUNION ? EACCES : (int)(-r);
	*ret = at;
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
	/* held, so that the file checked is the file mapped */
	int hfd = -1;
	bool alias = false;
	if (!(flags & GS_MAP_ANON) && (hfd = fd_hold(gs, (uint64_t)(uint32_t)fd, &alias)) < 0) return EBADF;
	const int err = map_fd(gs, addr, rlen, unit, shared, prot, flags, hfd, alias, off, ret);
	fd_release(hfd);
	return err;
}

int guest_sys_win_init(struct guest_sys *gs, uint64_t lo, uint64_t hi)
{
	(void)gs;
	win_lock();
	int r = win_init(lo, hi);
	win_unlock();
	return r == 0 ? 0 : EINVAL;
}

int guest_sys_win_reserve(struct guest_sys *gs, uint64_t addr, uint64_t len)
{
	(void)gs;
	win_lock();
	int r = win_reserve(addr, len, WIN_OWNER_GUEST);
	win_unlock();
	return r == 0 ? 0 : r == WIN_ETABLE || r == WIN_ENOMEM ? ENOMEM : EINVAL;
}

/* A range stays owned until gmem_unmap succeeded and the hook ran, and any gmem_unmap error leaves it owned: after
 * GMEM_EIO the pages may not be what the table says, and a leaked range is safe where a reused one is not. The unmap
 * and the retag to GS_OWNER_DYING are one hold of win_lock, so no other thread can map the range in between; a fixed
 * map that takes it while the hook runs (the hook is outside the lock) makes it its own, and the final win_free then
 * only releases what is still dying. A full table cannot take the retag: the range then stays owned by its old owner
 * and munmap still returns 0. Overlapping munmaps share the one tag, so the first to finish may free the other's part
 * before that one's hook ran: harmless while every map calls the hook too. */
int guest_sys_munmap(struct guest_sys *gs, uint64_t addr, uint64_t len)
{
	if ((addr & (GMEM_PAGE - 1)) || len == 0 || len > gs->win_size) return EINVAL;
	uint64_t rlen = (len + GMEM_PAGE - 1) & ~(uint64_t)(GMEM_PAGE - 1);
	if (!guest_sys_in_window(gs, addr, rlen)) return EINVAL;
	win_lock();
	long r = gmem_unmap((uint64_t)gs->win + addr, rlen);
	bool dying = r == 0 && win_reserve(addr, rlen, GS_OWNER_DYING) == 0; /* a guest munmap beats a bridge tag */
	win_unlock();
	guest_sys_invalidate(gs, addr, rlen); /* whatever r is: gmem can fail after it unmapped */
	if (r < 0) return (int)-r;
	if (dying) {
		win_lock();
		win_free(addr, rlen, GS_OWNER_DYING);
		win_unlock();
	}
	return 0;
}

int guest_sys_vm_alloc(struct guest_sys *gs, bool anywhere, uint64_t req, uint64_t len, uint64_t align, uint64_t *at)
{
	uint64_t rlen = (len + GMEM_PAGE - 1) & ~(uint64_t)(GMEM_PAGE - 1);
	const unsigned prot = GMEM_PROT_READ | GMEM_PROT_WRITE, fl = GMEM_MAP_PRIVATE | GMEM_MAP_ANON;
	long r;
	if (anywhere) {
		if (!align) align = GMEM_PAGE;
		if ((align & (align - 1)) || align < GMEM_PAGE) return EINVAL;
	}
	if (len == 0 || rlen < len) return ENOMEM;
	if (anywhere) {
		win_lock();
		if (win_alloc(rlen, align, WIN_OWNER_GUEST, &req) != 0) {
			win_unlock();
			return ENOMEM;
		}
		r = gmem_map((uint64_t)gs->win + req, rlen, prot, fl, -1, 0);
		if (r < 0) win_free(req, rlen, WIN_OWNER_ANY);
		win_unlock();
	} else {
		if ((req & (GMEM_PAGE - 1)) || !guest_sys_in_window(gs, req, rlen)) return EINVAL;
		win_lock(); /* map and reserve are one step: a thread allocating in between would be handed the new mapping's range */
		/* a reservation adds at most two ranges: checked before the map, because a map that cannot be recorded would
		 * have to be undone, and an undo that fails leaves pages mapped but unowned */
		if (win_nranges() + 2 > win_capacity()) {
			win_unlock();
			return ENOMEM;
		}
		r = gmem_map((uint64_t)gs->win + req, rlen, prot, fl, -1, 0);
		if (r >= 0 && win_reserve(req, rlen, WIN_OWNER_GUEST) != 0) r = GMEM_ENOMEM; /* cannot happen after the check */
		win_unlock();
	}
	if (r < 0) return r == GMEM_EEXIST ? EEXIST : r == GMEM_ENOMEM ? ENOMEM : EIO;
	guest_sys_invalidate(gs, req, rlen); /* the decoder may have cached this range as not executable */
	*at = req;
	return 0;
}

int guest_sys_vm_free(struct guest_sys *gs, uint64_t addr, uint64_t len)
{
	return guest_sys_munmap(gs, addr, len);
}
