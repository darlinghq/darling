/* SPDX-License-Identifier: GPL-3.0-only */
/* Host harness: maps ppc Mach-O guests and our libSystem into a 4 GiB gmem window, binds them and runs them on Dolphin's PPC cores.
 * Darwin ppc syscalls: r0 = number, success skips the instruction after `sc`, failure sets CR0.SO with errno in r3; status 70 is ours. */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <mach/mach_time.h>
#include <sched.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/random.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/uio.h>
#include <termios.h>
#include <unistd.h>

#include "binder.h"
#include "emu_ppc_backend.h"
#include "gmem.h"
#include "macho_map.h"
#include "ppc_mach.h"

#define WINDOW_SIZE (1ull << 32)
#define STACK_LO 0xEFF00000u
#define STACK_HI 0xF0000000u
#define MMAP_LO 0x20000000u
#define MMAP_HI 0x70000000u
#define START_BUDGET 0x40000u
#define CR0_SO 0x10000000u
#define MAP_SHARED_ 0x1
#define MAP_PRIVATE_ 0x2
#define MAP_FIXED_ 0x10
#define MAP_ANON_ 0x1000
#define SYS_exit 1
#define SYS_read 3
#define SYS_write 4
#define SYS_open 5
#define SYS_close 6
#define SYS_getpid 20
#define SYS_munmap 73
#define SYS_mprotect 74
#define SYS_select 93
#define SYS_mmap 197
#define SYS_lseek 199
#define SYS_unlink 10
#define SYS_chdir 12
#define SYS_getuid 24
#define SYS_geteuid 25
#define SYS_access 33
#define SYS_kill 37
#define SYS_getppid 39
#define SYS_dup 41
#define SYS_pipe 42
#define SYS_getegid 43
#define SYS_getgid 47
#define SYS_ioctl 54
#define SYS_stat_ppc 188 /* the 96-byte struct stat: 32-bit inode, no birth time */
#define SYS_fstat_ppc 189
#define SYS_lstat_ppc 190
#define SYS_readlink 58
#define SYS_umask 60
#define SYS_dup2 90
#define SYS_fcntl 92
#define SYS_gettimeofday 116
#define SYS_readv 120
#define SYS_writev 121
#define SYS_rename 128
#define SYS_mkdir 136
#define SYS_rmdir 137
#define SYS_pread 153
#define SYS_pwrite 154
#define SYS_ftruncate 201
#define SYS_issetugid 327
#define SYS_openat 463
#define SYS_getdirentries64 344
#define SYS_getentropy 500
#define TRAP_swtch_pri (-59) /* sched_yield Mach trap; other Mach traps dispatch through ppc_mach_trap() */
#define FIONREAD_ 0x4004667fu
#define FIONBIO_ 0x8004667eu
#define FIOCLEX_ 0x20006601u
#define FIONCLEX_ 0x20006602u
#define TIOCGWINSZ_ 0x40087468u
#define TIOCGETA_ 0x402c7413u /* BE 32-bit _IOR('t', 19, struct termios), 44 bytes */
#define IOV_MAX_ 1024

_Static_assert(sizeof(((struct termios *)0)->c_cc) == 20, "termios c_cc must be 20 bytes");

extern size_t darwin_ppc_block_count(void);
extern void darwin_ppc_run(uintptr_t base, struct emu_ppc_cpu *, const struct emu_ppc_host_ops *);

#define MAX_DYLIBS 8

struct dylib_map {
	char guest[MACHO_NAME_MAX];
	const char *host;
};

static uint8_t *g_win;
static bool g_fds[256]; /* host fds the guest opened: it may use these and the stdio fds only */
static bool g_stdio_dup[256]; /* guest fds that share a stdio fd's file description: no flag changes through them */
static uint32_t g_mmap_next = MMAP_LO;
static const char *g_libsystem;
static struct dylib_map g_dylibs[MAX_DYLIBS];
static int g_ndylibs;
static struct macho_image g_loaded[MAX_DYLIBS];
static const char *g_loaded_guest[MAX_DYLIBS];
static int g_loading[MAX_DYLIBS]; /* 1 = loading, 2 = linked */
static int g_nloaded;
static unsigned g_alarm = 10;
static uint64_t g_syscalls;
static int g_gargc;
static char **g_gargv;

static void die(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
static void die(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	fputs("ppcg_host: ", stderr);
	vfprintf(stderr, fmt, ap);
	fputc('\n', stderr);
	va_end(ap);
	fflush(stdout);
	_exit(70);
}

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put64(uint8_t *p, uint64_t v) { put32(p, (uint32_t)(v >> 32)); put32(p + 4, (uint32_t)v); }

/* Guest range -> host pointer; a range that leaves the 4 GiB window is the harness's problem, not an errno. */
static void *guest_ptr(uint64_t g, uint64_t len)
{
	if (g >= WINDOW_SIZE || len > WINDOW_SIZE - g) die("guest address range 0x%llx+0x%llx is outside the guest window", (unsigned long long)g, (unsigned long long)len);
	return g_win + g;
}

/* [g, g+len) is mapped with `access` in the gmem table (the 4K pages, not the 16K host pages). */
static bool guest_ok(uint64_t g, uint64_t len, unsigned access)
{
	void *p = guest_ptr(g, len);
	return len == 0 || gmem_check((uint64_t)p, len, access) == 0;
}

static int host_fd(uint32_t fd, unsigned stdio)
{
	if (fd < 3) return (stdio >> fd) & 1 ? (int)fd : -1;
	return fd < sizeof g_fds && g_fds[fd] ? (int)fd : -1;
}

/* A path read that runs past the window top exits 70 (guest_ptr) instead of giving EFAULT. */
static int guest_path(uint32_t g, char *out, size_t cap)
{
	for (size_t i = 0; i < cap; i++) {
		if (!guest_ok((uint64_t)g + i, 1, GMEM_PROT_READ)) return EFAULT;
		out[i] = *(char *)guest_ptr((uint64_t)g + i, 1);
		if (!out[i]) return 0;
	}
	return ENAMETOOLONG;
}

/* Darwin mmap on 4K guest pages; shared maps (16K host pages) are not offered. Returns errno. */
static int guest_mmap(uint32_t addr, uint32_t len, uint32_t prot, uint32_t flags, int32_t fd, int64_t off, uint32_t *ret)
{
	const uint32_t kinds = MAP_SHARED_ | MAP_PRIVATE_;
	if (len == 0 || (prot & ~7u) || (flags & ~(kinds | MAP_FIXED_ | MAP_ANON_)) || __builtin_popcount(flags & kinds) != 1) return EINVAL;
	if ((flags & MAP_SHARED_) || (flags & MAP_FIXED_)) return EINVAL;
	if ((prot & 2) && (prot & 4)) return EACCES;
	uint64_t rlen = ((uint64_t)len + GMEM_PAGE - 1) & ~(GMEM_PAGE - 1);
	int hfd = -1;
	if (!(flags & MAP_ANON_)) {
		if ((hfd = host_fd((uint32_t)fd, 0)) < 0) return EBADF;
		if (off < 0 || (off & (GMEM_PAGE - 1))) return EINVAL;
	}
	uint64_t at = (g_mmap_next + GMEM_PAGE - 1) & ~(GMEM_PAGE - 1);
	if (at > MMAP_HI || rlen > MMAP_HI - at) return ENOMEM;
	unsigned gprot = (prot & 3) | (prot & 4 ? GMEM_PROT_READ : 0); /* X never reaches the host */
	long r = gmem_map((uint64_t)g_win + at, rlen, gprot, GMEM_MAP_PRIVATE | (flags & MAP_ANON_ ? GMEM_MAP_ANON : 0), hfd, (long)off);
	if (r < 0) return r == GMEM_EWXUNION ? EACCES : (int)-r;
	g_mmap_next = (uint32_t)(at + rlen);
	*ret = (uint32_t)at;
	return 0;
}

/* fd 0 to 2, or a guest fd duplicated from one: its file description is the harness's own stdio. */
static bool shares_stdio(uint32_t fd) { return fd < 3 || (fd < sizeof g_stdio_dup && g_stdio_dup[fd]); }

/* True if `path` (relative to dirfd, or the cwd) names an entry of /dev/fd, directly or through symlinks: opening one shares a stdio description. */
static bool opens_dev_fd(const char *path, int dirfd, int depth)
{
	char full[2048], dir[PATH_MAX], res[PATH_MAX], link[1024], tgt[2048];
	if (path[0] != '/' && dirfd != AT_FDCWD) {
		if (fcntl(dirfd, F_GETPATH, dir) != 0) return false;
		snprintf(full, sizeof full, "%s/%s", dir, path);
	} else {
		snprintf(full, sizeof full, "%s", path);
	}
	const char *slash = strrchr(full, '/');
	const int dlen = slash ? (int)(slash - full) + 1 : 0; /* the directory part, with its slash */
	snprintf(dir, sizeof dir, "%.*s", dlen ? dlen : 1, dlen ? full : ".");
	if (realpath(dir, res) && strcmp(res, "/dev/fd") == 0) return true;
	if (depth >= 8) return true; /* the kernel follows up to 32 hops: a chain this long is refused, not trusted */
	const ssize_t n = readlink(full, link, sizeof link - 1);
	if (n <= 0) return false;
	link[n] = 0;
	if (link[0] == '/') snprintf(tgt, sizeof tgt, "%s", link); else snprintf(tgt, sizeof tgt, "%.*s%s", dlen, full, link);
	return opens_dev_fd(tgt, AT_FDCWD, depth + 1);
}

/* Records a new host fd as the guest's; the fd is closed and EMFILE returned when the table has no slot for it. */
static int own_fd(int hfd, uint32_t *ret)
{
	if ((size_t)hfd >= sizeof g_fds) { close(hfd); return EMFILE; }
	g_fds[hfd] = true;
	g_stdio_dup[hfd] = false;
	*ret = (uint32_t)hfd;
	return 0;
}

/* Host struct stat to the guest's 96-byte ppc struct stat (big endian, 32-bit inode); EOVERFLOW when the inode does not fit. */
static int put_stat(uint32_t g, const struct stat *st)
{
	if (st->st_ino > UINT32_MAX) return EOVERFLOW;
	uint8_t b[96] = { 0 };
	put32(b + 0, (uint32_t)st->st_dev); put32(b + 4, (uint32_t)st->st_ino); put16(b + 8, st->st_mode); put16(b + 10, st->st_nlink);
	put32(b + 12, st->st_uid); put32(b + 16, st->st_gid); put32(b + 20, (uint32_t)st->st_rdev);
	put32(b + 24, (uint32_t)st->st_atimespec.tv_sec); put32(b + 28, (uint32_t)st->st_atimespec.tv_nsec);
	put32(b + 32, (uint32_t)st->st_mtimespec.tv_sec); put32(b + 36, (uint32_t)st->st_mtimespec.tv_nsec);
	put32(b + 40, (uint32_t)st->st_ctimespec.tv_sec); put32(b + 44, (uint32_t)st->st_ctimespec.tv_nsec);
	put64(b + 48, (uint64_t)st->st_size); put64(b + 56, (uint64_t)st->st_blocks);
	put32(b + 64, (uint32_t)st->st_blksize); put32(b + 68, st->st_flags); put32(b + 72, st->st_gen); put32(b + 76, (uint32_t)st->st_lspare);
	put64(b + 80, (uint64_t)st->st_qspare[0]); put64(b + 88, (uint64_t)st->st_qspare[1]);
	if (!guest_ok(g, sizeof b, GMEM_PROT_WRITE)) return EFAULT;
	memcpy(guest_ptr(g, sizeof b), b, sizeof b);
	return 0;
}

static int guest_iov(int fd, uint32_t g_iov, uint32_t cnt, bool rd, ssize_t *out)
{
	if ((int32_t)cnt <= 0 || cnt > IOV_MAX_) return EINVAL;
	if ((uint64_t)cnt * 8u > WINDOW_SIZE - (uint64_t)g_iov || !guest_ok(g_iov, (uint64_t)cnt * 8u, GMEM_PROT_READ)) return EFAULT;
	const uint8_t *p = guest_ptr(g_iov, (uint64_t)cnt * 8u);
	struct iovec hiov[IOV_MAX_];
	uint64_t total = 0;
	for (uint32_t k = 0; k < cnt; k++) {
		uint32_t base = be32(p + (size_t)k * 8);
		uint32_t len = be32(p + (size_t)k * 8 + 4);
		if (len > (uint64_t)INT32_MAX - total) return EINVAL;
		if (len && (len > WINDOW_SIZE - (uint64_t)base || !guest_ok(base, len, rd ? GMEM_PROT_WRITE : GMEM_PROT_READ))) return EFAULT;
		hiov[k].iov_base = len ? guest_ptr(base, len) : NULL;
		hiov[k].iov_len = len;
		total += len;
	}
	*out = rd ? readv(fd, hiov, (int)cnt) : writev(fd, hiov, (int)cnt);
	return *out < 0 ? errno : 0;
}

static enum emu_ppc_next fail(struct emu_ppc_cpu *cpu, int err)
{
	cpu->gpr[3] = (uint32_t)err;
	cpu->cr |= CR0_SO;
	return EMU_PPC_CONTINUE;
}

static enum emu_ppc_next succeed(struct emu_ppc_cpu *cpu, uint32_t v)
{
	cpu->gpr[3] = v;
	cpu->cr &= ~CR0_SO;
	cpu->pc += 4;
	return EMU_PPC_CONTINUE;
}

static ssize_t host_getdirentries64(int fd, void *buf, size_t nbytes, off_t *basep)
{
#if defined(__arm64__)
	register long x16 __asm__("x16") = SYS_getdirentries64;
	register long x0 __asm__("x0") = fd;
	register long x1 __asm__("x1") = (long)buf;
	register long x2 __asm__("x2") = (long)nbytes;
	register long x3 __asm__("x3") = (long)basep;
	__asm__ __volatile__("svc #0x80\n\tb.cc 1f\n\tneg x0, x0\n1:"
		: "+r"(x0), "+r"(x1) : "r"(x16), "r"(x2), "r"(x3) : "memory", "cc");
	if (x0 < 0) { errno = (int)-x0; return -1; }
	return (ssize_t)x0;
#else
	(void)fd; (void)buf; (void)nbytes; (void)basep;
	errno = ENOSYS;
	return -1;
#endif
}

static enum emu_ppc_next on_syscall(struct emu_ppc_cpu *cpu, uint32_t inst)
{
	(void)inst;
	const uint32_t no = cpu->gpr[0];
	const uint32_t a0 = cpu->gpr[3], a1 = cpu->gpr[4], a2 = cpu->gpr[5], a3 = cpu->gpr[6], a4 = cpu->gpr[7];
	g_syscalls++;
	int fd;
	ssize_t n;
	switch (no) {
	case SYS_exit:
		if (a0 > 255 || a0 == 70) die("guest exit status %u is out of range or reserved", a0);
		fprintf(stderr, "ppcg_host: translated_blocks=%zu guest_syscalls=%llu\n", darwin_ppc_block_count(), (unsigned long long)g_syscalls);
		fflush(stdout);
		_exit((int)a0);
	case SYS_write:
		if ((fd = host_fd(a0, 6)) < 0) return fail(cpu, EBADF);
		n = !a2 ? 0 : guest_ok(a1, a2, GMEM_PROT_READ) ? write(fd, guest_ptr(a1, a2), a2) : (errno = EFAULT, -1);
		return n < 0 ? fail(cpu, errno) : succeed(cpu, (uint32_t)n);
	case SYS_read:
		if ((fd = host_fd(a0, 1)) < 0) return fail(cpu, EBADF);
		n = !a2 ? 0 : guest_ok(a1, a2, GMEM_PROT_WRITE) ? read(fd, guest_ptr(a1, a2), a2) : (errno = EFAULT, -1);
		return n < 0 ? fail(cpu, errno) : succeed(cpu, (uint32_t)n);
	case SYS_open: {
		char path[1024];
		int err = guest_path(a0, path, sizeof path);
		if (err) return fail(cpu, err);
		if (opens_dev_fd(path, AT_FDCWD, 0)) return fail(cpu, EACCES); /* a /dev/fd entry shares one of the harness's own descriptions */
		fd = open(path, (int)a1, (mode_t)a2);
		if (fd < 0) return fail(cpu, errno);
		uint32_t r = 0;
		return (err = own_fd(fd, &r)) ? fail(cpu, err) : succeed(cpu, r);
	}
	case SYS_close:
		if ((fd = host_fd(a0, 0)) < 0) return fail(cpu, EBADF); /* the stdio fds are the harness's own */
		g_fds[fd] = false;
		g_stdio_dup[fd] = false;
		return close(fd) != 0 ? fail(cpu, errno) : succeed(cpu, 0);
	case SYS_getpid:
		return succeed(cpu, (uint32_t)getpid());
	case SYS_getuid: return succeed(cpu, getuid());
	case SYS_geteuid: return succeed(cpu, geteuid());
	case SYS_getgid: return succeed(cpu, getgid());
	case SYS_getegid: return succeed(cpu, getegid());
	case SYS_getppid: return succeed(cpu, (uint32_t)getppid());
	case (uint32_t)TRAP_swtch_pri:
		sched_yield();
		cpu->gpr[3] = 0;
		return EMU_PPC_CONTINUE;
	case SYS_openat: {
		char path[1024];
		int err = guest_path(a1, path, sizeof path), dirfd = AT_FDCWD; /* Darwin's AT_FDCWD is -2; an absolute path ignores the directory fd */
		if (err) return fail(cpu, err);
		if (path[0] != '/' && (int32_t)a0 != AT_FDCWD && (dirfd = host_fd(a0, 0)) < 0) return fail(cpu, EBADF);
		if (opens_dev_fd(path, dirfd, 0)) return fail(cpu, EACCES);
		fd = openat(dirfd, path, (int)a2, (mode_t)a3);
		uint32_t r = 0;
		if (fd < 0) return fail(cpu, errno);
		return (err = own_fd(fd, &r)) ? fail(cpu, err) : succeed(cpu, r);
	}
	case SYS_unlink: case SYS_chdir: case SYS_access: {
		char path[1024];
		int err = guest_path(a0, path, sizeof path);
		if (err) return fail(cpu, err);
		int r = no == SYS_unlink ? unlink(path) : no == SYS_chdir ? chdir(path) : access(path, (int)a1);
		return r != 0 ? fail(cpu, errno) : succeed(cpu, 0);
	}
	case SYS_kill: {
		/* A guest may probe any pid (signal 0) but signal only itself; the harness is not a sandbox, this just keeps kill(-1, sig) off the host. */
		if (a2 != 1) die("unsupported guest kill without POSIX semantics at pc 0x%08x", cpu->pc - 4);
		const int32_t pid = (int32_t)a0, sig = (int32_t)a1;
		if (sig < 0 || sig >= 32) return fail(cpu, EINVAL);
		if (sig != 0 && pid != getpid()) return fail(cpu, EPERM);
		return kill(pid, sig) != 0 ? fail(cpu, errno) : succeed(cpu, 0);
	}
	case SYS_dup: {
		uint32_t r = 0;
		int err;
		if ((fd = host_fd(a0, 7)) < 0) return fail(cpu, EBADF);
		const bool alias = shares_stdio(a0);
		if ((fd = dup(fd)) < 0) return fail(cpu, errno);
		if ((err = own_fd(fd, &r))) return fail(cpu, err);
		g_stdio_dup[fd] = alias;
		return succeed(cpu, r);
	}
	case SYS_dup2:
		/* the target must be a guest fd or an unused number: it may not replace a host fd the guest did not open */
		if ((fd = host_fd(a0, 7)) < 0 || a1 < 3 || a1 >= sizeof g_fds || (!g_fds[a1] && fcntl((int)a1, F_GETFD) != -1)) return fail(cpu, EBADF);
		const bool alias = shares_stdio(a0);
		if (dup2(fd, (int)a1) < 0) return fail(cpu, errno);
		g_fds[a1] = true;
		g_stdio_dup[a1] = alias;
		return succeed(cpu, a1);
	case SYS_pipe: {
		int p[2], err;
		uint32_t r0 = 0, r1 = 0;
		if (pipe(p) != 0) return fail(cpu, errno);
		if ((err = own_fd(p[0], &r0))) { close(p[1]); return fail(cpu, err); }
		if ((err = own_fd(p[1], &r1))) { g_fds[p[0]] = false; close(p[0]); return fail(cpu, err); }
		cpu->gpr[4] = r1;
		return succeed(cpu, r0);
	}
	case SYS_pread: case SYS_pwrite: { /* fd, buf, nbyte, off_t in r6:r7 */
		const bool rd = no == SYS_pread;
		if ((fd = host_fd(a0, rd ? 1 : 6)) < 0) return fail(cpu, EBADF);
		const off_t off = (off_t)(((uint64_t)a3 << 32) | a4);
		if (!a2) n = 0;
		else if (!guest_ok(a1, a2, rd ? GMEM_PROT_WRITE : GMEM_PROT_READ)) n = (errno = EFAULT, -1);
		else n = rd ? pread(fd, guest_ptr(a1, a2), a2, off) : pwrite(fd, guest_ptr(a1, a2), a2, off);
		return n < 0 ? fail(cpu, errno) : succeed(cpu, (uint32_t)n);
	}
	case SYS_stat_ppc: case SYS_lstat_ppc: case SYS_fstat_ppc: {
		struct stat st;
		int err;
		if (no == SYS_fstat_ppc) {
			if ((fd = host_fd(a0, 7)) < 0) return fail(cpu, EBADF);
			if (fstat(fd, &st) != 0) return fail(cpu, errno);
		} else {
			char path[1024];
			if ((err = guest_path(a0, path, sizeof path))) return fail(cpu, err);
			if ((no == SYS_stat_ppc ? stat(path, &st) : lstat(path, &st)) != 0) return fail(cpu, errno);
		}
		return (err = put_stat(a1, &st)) ? fail(cpu, err) : succeed(cpu, 0);
	}
	case SYS_gettimeofday: {
		if (a2) die("unsupported guest gettimeofday with a third argument at pc 0x%08x", cpu->pc - 4);
		if ((a0 && !guest_ok(a0, 8, GMEM_PROT_WRITE)) || (a1 && !guest_ok(a1, 8, GMEM_PROT_WRITE))) return fail(cpu, EFAULT);
		struct timeval tv;
		struct timezone tz;
		if (gettimeofday(&tv, &tz) != 0) return fail(cpu, errno);
		if (a0) { put32(guest_ptr(a0, 8), (uint32_t)tv.tv_sec); put32((uint8_t *)guest_ptr(a0, 8) + 4, (uint32_t)tv.tv_usec); }
		if (a1) { put32(guest_ptr(a1, 8), (uint32_t)tz.tz_minuteswest); put32((uint8_t *)guest_ptr(a1, 8) + 4, (uint32_t)tz.tz_dsttime); }
		return succeed(cpu, 0);
	}
	case SYS_readv: case SYS_writev: {
		const bool rd = no == SYS_readv;
		if ((fd = host_fd(a0, rd ? 1 : 6)) < 0) return fail(cpu, EBADF);
		int err = guest_iov(fd, a1, a2, rd, &n);
		return err ? fail(cpu, err) : succeed(cpu, (uint32_t)n);
	}
	case SYS_readlink: {
		char path[1024];
		int err = guest_path(a0, path, sizeof path);
		if (err) return fail(cpu, err);
		if (a2 && (a2 > WINDOW_SIZE - (uint64_t)a1 || !guest_ok(a1, a2, GMEM_PROT_WRITE))) return fail(cpu, EFAULT);
		n = readlink(path, a2 ? guest_ptr(a1, a2) : NULL, a2);
		return n < 0 ? fail(cpu, errno) : succeed(cpu, (uint32_t)n);
	}
	case SYS_umask:
		return succeed(cpu, (uint32_t)umask((mode_t)a0));
	case SYS_rename: {
		char oldp[1024], newp[1024];
		int err;
		if ((err = guest_path(a0, oldp, sizeof oldp)) || (err = guest_path(a1, newp, sizeof newp))) return fail(cpu, err);
		return rename(oldp, newp) != 0 ? fail(cpu, errno) : succeed(cpu, 0);
	}
	case SYS_mkdir: case SYS_rmdir: {
		char path[1024];
		int err = guest_path(a0, path, sizeof path);
		if (err) return fail(cpu, err);
		int r = no == SYS_mkdir ? mkdir(path, (mode_t)a1) : rmdir(path);
		return r != 0 ? fail(cpu, errno) : succeed(cpu, 0);
	}
	case SYS_ftruncate: { /* fd, off_t in r4:r5 */
		if ((fd = host_fd(a0, 0)) < 0 || shares_stdio(a0)) return fail(cpu, EBADF);
		off_t len = (off_t)(((uint64_t)a1 << 32) | a2);
		return ftruncate(fd, len) != 0 ? fail(cpu, errno) : succeed(cpu, 0);
	}
	case SYS_issetugid:
		return succeed(cpu, (uint32_t)issetugid());
	case SYS_getdirentries64: { /* fd, buf, nbytes, 64-bit BE off_t *basep */
		if ((fd = host_fd(a0, 0)) < 0 || shares_stdio(a0)) return fail(cpu, EBADF);
		if (a2 == 0) return fail(cpu, EINVAL);
		if (!a3 || 8u > WINDOW_SIZE - (uint64_t)a3 || !guest_ok(a3, 8, GMEM_PROT_WRITE)) return fail(cpu, EFAULT);
		if (!a1 || (uint64_t)a2 > WINDOW_SIZE - (uint64_t)a1 || !guest_ok(a1, a2, GMEM_PROT_WRITE)) return fail(cpu, EFAULT);
		uint8_t tmp[16384];
		size_t req = a2 > sizeof tmp ? sizeof tmp : a2;
		off_t pos = 0;
		n = host_getdirentries64(fd, tmp, req, &pos);
		if (n < 0) return fail(cpu, errno);
		size_t off = 0;
		while (off < (size_t)n) {
			size_t rem = (size_t)n - off;
			if (rem < 21) return fail(cpu, EIO);
			uint64_t d_ino, d_seekoff;
			uint16_t d_reclen, d_namlen;
			memcpy(&d_ino, tmp + off + 0, 8);
			memcpy(&d_seekoff, tmp + off + 8, 8);
			memcpy(&d_reclen, tmp + off + 16, 2);
			memcpy(&d_namlen, tmp + off + 18, 2);
			if (d_reclen < 21 || d_reclen > rem || d_namlen >= 1024 ||
			    (size_t)21 + d_namlen >= d_reclen || tmp[off + 21 + d_namlen] != '\0')
				return fail(cpu, EIO);
			put64(tmp + off + 0, d_ino);
			put64(tmp + off + 8, d_seekoff);
			put16(tmp + off + 16, d_reclen);
			put16(tmp + off + 18, d_namlen);
			off += d_reclen;
		}
		if (n > 0) memcpy(guest_ptr(a1, (size_t)n), tmp, (size_t)n);
		put64(guest_ptr(a3, 8), (uint64_t)pos);
		return succeed(cpu, (uint32_t)n);
	}
	case SYS_getentropy:
		if (a1 > 256) return fail(cpu, EINVAL); /* matches live macOS 26.1 (man 2 getentropy is stale and documents EIO) */
		if (a1 && (a1 > WINDOW_SIZE - (uint64_t)a0 || !guest_ok(a0, a1, GMEM_PROT_WRITE))) return fail(cpu, EFAULT);
		return getentropy(a1 ? guest_ptr(a0, a1) : NULL, a1) != 0 ? fail(cpu, errno) : succeed(cpu, 0);
	case SYS_ioctl: {
		/* Only the plain fd controls below; the number encodes direction and argument size. The arguments are big-endian ints (winsize: 4 shorts). */
		/* FIONBIO sets O_NONBLOCK on the description; FIOCLEX and FIONCLEX are F_SETFD, refused on stdio too */
		if ((fd = host_fd(a0, a1 == FIOCLEX_ || a1 == FIONCLEX_ ? 0 : 7)) < 0 || (a1 == FIONBIO_ && shares_stdio(a0))) return fail(cpu, EBADF);
		if (a1 != FIONREAD_ && a1 != FIONBIO_ && a1 != FIOCLEX_ && a1 != FIONCLEX_ && a1 != TIOCGWINSZ_ && a1 != TIOCGETA_)
			die("unsupported guest ioctl 0x%x at pc 0x%08x", a1, cpu->pc - 4);
		if (a1 == TIOCGETA_) {
			struct termios t;
			if (ioctl(fd, TIOCGETA, &t) != 0) return fail(cpu, errno);
			if (44u > WINDOW_SIZE - (uint64_t)a2 || !guest_ok(a2, 44, GMEM_PROT_WRITE)) return fail(cpu, EFAULT);
			uint8_t b[44];
			put32(b + 0, (uint32_t)t.c_iflag);
			put32(b + 4, (uint32_t)t.c_oflag);
			put32(b + 8, (uint32_t)t.c_cflag);
			put32(b + 12, (uint32_t)t.c_lflag);
			memcpy(b + 16, t.c_cc, 20);
			put32(b + 36, (uint32_t)t.c_ispeed);
			put32(b + 40, (uint32_t)t.c_ospeed);
			memcpy(guest_ptr(a2, 44), b, 44);
			return succeed(cpu, 0);
		}
		const uint32_t len = (a1 >> 16) & 0x1fff;
		uint8_t tmp[16] = { 0 };
		if (a1 == FIONBIO_) {
			if (!guest_ok(a2, 4, GMEM_PROT_READ)) return fail(cpu, EFAULT);
			int v = (int)be32(guest_ptr(a2, 4));
			return ioctl(fd, a1, &v) != 0 ? fail(cpu, errno) : succeed(cpu, 0);
		}
		if (ioctl(fd, a1, tmp) != 0) return fail(cpu, errno);
		if (a1 == FIOCLEX_ || a1 == FIONCLEX_) return succeed(cpu, 0);
		if (!guest_ok(a2, len, GMEM_PROT_WRITE)) return fail(cpu, EFAULT);
		uint8_t *dst = guest_ptr(a2, len);
		if (a1 == FIONREAD_) {
			int v;
			memcpy(&v, tmp, 4);
			put32(dst, (uint32_t)v);
		} else {
			uint16_t h[4];
			memcpy(h, tmp, 8);
			for (int k = 0; k < 4; k++) put16(dst + 2 * k, h[k]);
		}
		return succeed(cpu, 0);
	}
	case SYS_fcntl: {
		const int cmd = (int)a1;
		if (cmd != F_DUPFD && cmd != F_DUPFD_CLOEXEC && cmd != F_GETFD && cmd != F_SETFD && cmd != F_GETFL && cmd != F_SETFL && cmd != F_GETPATH)
			die("unsupported guest fcntl command %d at pc 0x%08x", cmd, cpu->pc - 4);
		/* the harness's own stdio descriptions (fd 0 to 2 and guest dups of them) keep their flags */
		if ((fd = host_fd(a0, cmd == F_SETFD || cmd == F_SETFL ? 0 : 7)) < 0 || (cmd == F_SETFL && shares_stdio(a0))) return fail(cpu, EBADF);
		if (cmd == F_GETPATH) {
			char path[1024];
			if (fcntl(fd, F_GETPATH, path) != 0) return fail(cpu, errno);
			size_t len = strlen(path) + 1;
			if (!guest_ok(a2, len, GMEM_PROT_WRITE)) return fail(cpu, EFAULT);
			memcpy(guest_ptr(a2, len), path, len);
			return succeed(cpu, 0);
		}
		int r = fcntl(fd, cmd, (int)a2);
		if (r < 0) return fail(cpu, errno);
		if (cmd == F_DUPFD || cmd == F_DUPFD_CLOEXEC) {
			uint32_t o = 0;
			const bool alias = shares_stdio(a0);
			int err = own_fd(r, &o);
			if (!err) g_stdio_dup[r] = alias;
			return err ? fail(cpu, err) : succeed(cpu, o);
		}
		return succeed(cpu, (uint32_t)r);
	}
	case SYS_lseek: { /* fd, off_t in r4:r5, whence; the new offset comes back in r3:r4 */
		if ((fd = host_fd(a0, 7)) < 0) return fail(cpu, EBADF);
		off_t r = lseek(fd, (off_t)(((uint64_t)a1 << 32) | a2), (int)a3);
		if (r < 0) return fail(cpu, errno);
		cpu->gpr[4] = (uint32_t)((uint64_t)r);
		return succeed(cpu, (uint32_t)((uint64_t)r >> 32));
	}
	case SYS_mmap: { /* the 64-bit offset is r8:r9 */
		uint32_t at = 0;
		int err = guest_mmap(a0, a1, a2, a3, (int32_t)a4, (int64_t)(((uint64_t)cpu->gpr[8] << 32) | cpu->gpr[9]), &at);
		return err ? fail(cpu, err) : succeed(cpu, at);
	}
	case SYS_munmap: {
		uint64_t plen = ((uint64_t)a1 + GMEM_PAGE - 1) & ~(GMEM_PAGE - 1);
		if ((a0 & (GMEM_PAGE - 1)) || a1 == 0 || a0 + plen > WINDOW_SIZE) return fail(cpu, EINVAL);
		long r = gmem_unmap((uint64_t)g_win + a0, plen);
		return r < 0 ? fail(cpu, (int)-r) : succeed(cpu, 0);
	}
	case SYS_mprotect: {
		uint64_t plen = ((uint64_t)a1 + GMEM_PAGE - 1) & ~(GMEM_PAGE - 1);
		if ((a2 & ~7u) || ((a2 & 2) && (a2 & 4)) || (a0 & (GMEM_PAGE - 1))) return fail(cpu, EINVAL);
		if (!plen) return succeed(cpu, 0);
		if (a0 + plen > WINDOW_SIZE) return fail(cpu, ENOMEM);
		long r = gmem_protect((uint64_t)g_win + a0, plen, (a2 & 3) | (a2 & 4 ? GMEM_PROT_READ : 0));
		return r < 0 ? fail(cpu, (int)-r) : succeed(cpu, 0);
	}
	case SYS_select: { /* only select(0, 0, 0, 0, &tv): the sleep libSystem's nanosleep is built on */
		if (a0 || a1 || a2 || a3 || !a4) die("unsupported guest select at pc 0x%08x (only a pure timeout)", cpu->pc - 4);
		if (!guest_ok(a4, 8, GMEM_PROT_READ)) return fail(cpu, EFAULT);
		const uint8_t *tvw = guest_ptr(a4, 8);
		struct timeval tv = { (time_t)(int32_t)be32(tvw), (suseconds_t)(int32_t)be32(tvw + 4) };
		return select(0, NULL, NULL, NULL, &tv) != 0 ? fail(cpu, errno) : succeed(cpu, 0);
	}
	default:
		if ((int32_t)no < 0) {
			struct ppc_mach_ctx mctx = { g_win, WINDOW_SIZE, &g_mmap_next, MMAP_LO, MMAP_HI };
			uint32_t margs[7] = { cpu->gpr[3], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], cpu->gpr[8], cpu->gpr[9] };
			uint32_t mret = 0;
			if (ppc_mach_trap(&mctx, (int32_t)no, margs, &mret)) {
				cpu->gpr[3] = mret;
				return EMU_PPC_CONTINUE;
			}
		}
		die("unsupported guest syscall %u at pc 0x%08x", no, cpu->pc - 4);
	}
}

static enum emu_ppc_next on_exception(struct emu_ppc_cpu *cpu, enum emu_ppc_exception kind, uint32_t cause, uint32_t address)
{
	die("guest exception %d (cause 0x%x) at pc 0x%08x, address 0x%08x", (int)kind, cause, cpu->pc, address);
}

static uint64_t on_time_base(void) { return mach_absolute_time(); }
static enum emu_ppc_next on_interrupt(struct emu_ppc_cpu *cpu) { (void)cpu; return EMU_PPC_CONTINUE; }

static void on_alarm(int sig)
{
	static const char m[] = "ppcg_host: guest ran too long (alarm)\n";
	(void)sig;
	(void)!write(2, m, sizeof m - 1);
	_exit(70);
}

static void report_span(const char *what, const struct macho_image *img)
{
	uint64_t lo = ~0ull, hi = 0;
	for (int i = 0; i < img->nsegs; i++) {
		if (!img->segs[i].mapped) continue;
		if (img->segs[i].vmaddr < lo) lo = img->segs[i].vmaddr;
		if (img->segs[i].vmaddr + img->segs[i].vmsize > hi) hi = img->segs[i].vmaddr + img->segs[i].vmsize;
	}
	fprintf(stderr, "ppcg_host: span %s 0x%08llx 0x%08llx\n", what, (unsigned long long)lo, (unsigned long long)hi);
}

/* [argc][argv..., 0][envp..., 0][apple..., 0] as 32-bit big-endian words at the top of the stack; returns sp. */
static uint32_t build_start(const char *exe)
{
	uint32_t top = STACK_HI;
	uint32_t av[64], ev[256], pv[1];
	int nav = 0, nev = 0;
	#define PUT(dst, s) do { size_t n_ = strlen(s) + 1; \
		if (n_ > START_BUDGET || STACK_HI - top > START_BUDGET - n_) die("arguments and environment exceed %u bytes", START_BUDGET); \
		top -= (uint32_t)n_; memcpy(g_win + top, s, n_); dst = top; } while (0)
	if (g_gargc > 64) die("too many guest arguments");
	for (int i = 0; i < g_gargc; i++) PUT(av[nav++], g_gargv[i]);
	extern char **environ;
	for (char **e = environ; *e && nev < 256; e++) PUT(ev[nev++], *e); /* environ beyond 256 entries is dropped */
	char real[PATH_MAX], ap[PATH_MAX + 32];
	snprintf(ap, sizeof ap, "executable_path=%s", realpath(exe, real) ? real : exe);
	PUT(pv[0], ap);
	size_t words = 1 + (size_t)nav + 1 + (size_t)nev + 1 + 1 + 1;
	uint32_t sp = (top & ~15u) - (uint32_t)((words * 4 + 15) & ~15u);
	if (STACK_HI - sp > START_BUDGET) die("arguments and environment exceed %u bytes", START_BUDGET);
	uint8_t *v = g_win + sp;
	size_t k = 0;
	put32(v + 4 * k++, (uint32_t)nav);
	for (int i = 0; i < nav; i++) put32(v + 4 * k++, av[i]);
	put32(v + 4 * k++, 0);
	for (int i = 0; i < nev; i++) put32(v + 4 * k++, ev[i]);
	put32(v + 4 * k++, 0);
	put32(v + 4 * k++, pv[0]);
	put32(v + 4 * k++, 0);
	return sp;
}

static void add_dylib_map(const char *guest, const char *host, bool from_libsystem)
{
	const char *opt = from_libsystem ? "--libsystem" : "--dylib";
	if (!guest[0] || guest[0] != '/') die("%s guest path must be absolute: '%s'", opt, guest);
	size_t glen = strlen(guest);
	if (glen >= MACHO_NAME_MAX) die("%s guest path too long: '%s'", opt, guest);
	if (!host[0]) die("%s host path must not be empty for %s", opt, guest);
	for (int j = 0; j < g_ndylibs; j++)
		if (strcmp(g_dylibs[j].guest, guest) == 0) die("duplicate --dylib mapping for %s", guest);
	if (g_ndylibs >= MAX_DYLIBS) die("too many --dylib mappings (max %d)", MAX_DYLIBS);
	if (access(host, R_OK) != 0) die("cannot open %s %s: %s", opt, host, strerror(errno));
	memcpy(g_dylibs[g_ndylibs].guest, guest, glen + 1);
	g_dylibs[g_ndylibs].host = host;
	g_ndylibs++;
}

static void parse_dylib_arg(const char *spec)
{
	const char *eq = strchr(spec, '=');
	if (!eq) die("--dylib expects GUEST_PATH=HOST_PATH, got '%s'", spec);
	size_t glen = (size_t)(eq - spec);
	if (glen == 0 || glen >= MACHO_NAME_MAX) die("--dylib guest path must be 1 to %d bytes in '%s'", MACHO_NAME_MAX - 1, spec);
	char guest[MACHO_NAME_MAX];
	memcpy(guest, spec, glen);
	guest[glen] = '\0';
	const char *host = eq + 1;
	add_dylib_map(guest, host, false);
}

static const struct dylib_map *lookup_dylib_map(const char *guest)
{
	for (int i = 0; i < g_ndylibs; i++)
		if (strcmp(g_dylibs[i].guest, guest) == 0) return &g_dylibs[i];
	return NULL;
}

static void check_dylib_clear(const char *guest, const struct macho_image *img)
{
	for (int i = 0; i < img->nsegs; i++) {
		if (!img->segs[i].mapped) continue;
		uint64_t lo = img->segs[i].vmaddr, hi = lo + img->segs[i].vmsize;
		if (lo < STACK_HI && hi > STACK_LO) die("dylib %s overlaps guest stack", guest);
		if (lo < MMAP_HI && hi > MMAP_LO) die("dylib %s overlaps guest mmap arena", guest);
	}
}

static void load_image_deps(uint64_t base, const struct macho_image *img, const struct macho_image **dep_ptrs, int *ndep_ptrs);

static int load_dylib(uint64_t base, const char *guest, const char *host)
{
	for (int k = 0; k < g_nloaded; k++) {
		if (strcmp(g_loaded_guest[k], guest) == 0) {
			if (g_loading[k] == 1) die("cyclic dependency %s", guest);
			return k;
		}
	}
	if (g_nloaded >= MAX_DYLIBS) die("too many loaded dylibs (max %d)", MAX_DYLIBS);
	int idx = g_nloaded++;
	g_loaded_guest[idx] = guest;
	g_loading[idx] = 1;
	macho_map_image_as(&macho_arch_ppc, base, host, &g_loaded[idx]);
	check_dylib_clear(guest, &g_loaded[idx]);
	const struct macho_image *my_deps[MACHO_MAX_DEPS];
	int nmy_deps = 0;
	load_image_deps(base, &g_loaded[idx], my_deps, &nmy_deps);
	binder_link(&g_loaded[idx], my_deps, nmy_deps);
	g_loading[idx] = 2;
	report_span(strcmp(guest, "/usr/lib/libSystem.B.dylib") == 0 ? "libsystem" : guest, &g_loaded[idx]);
	return idx;
}

static void load_image_deps(uint64_t base, const struct macho_image *img, const struct macho_image **dep_ptrs, int *ndep_ptrs)
{
	int n = 0;
	for (int i = 0; i < img->ndeps; i++) {
		const char *dep = img->deps[i];
		for (int j = 0; j < i; j++)
			if (strcmp(dep, img->deps[j]) == 0) die("duplicate dependency %s", dep);
		const struct dylib_map *m = lookup_dylib_map(dep);
		if (!m) {
			if (strcmp(dep, "/usr/lib/libSystem.B.dylib") != 0 || !g_libsystem) die("no mapping for dependency %s", dep);
		}
		int idx = load_dylib(base, m ? m->guest : "/usr/lib/libSystem.B.dylib", m ? m->host : g_libsystem);
		dep_ptrs[n++] = &g_loaded[idx];
	}
	*ndep_ptrs = n;
}

/* Maps the images into the gmem window and the stack; returns the entry address. */
static uint32_t load_macho(const char *path, uint32_t *sp)
{
	void *raw = mmap(NULL, 3 * WINDOW_SIZE, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
	if (raw == MAP_FAILED) die("reserve guest window: %s", strerror(errno));
	g_win = (uint8_t *)(((uintptr_t)raw + (1u << 20) + WINDOW_SIZE - 1) & ~(WINDOW_SIZE - 1)); /* PROT_NONE space on both sides */
	if (munmap(g_win, WINDOW_SIZE) != 0) die("release guest window: %s", strerror(errno));
	long r = gmem_init((uint64_t)g_win, WINDOW_SIZE);
	if (r < 0) die("gmem_init failed (%ld)", r);
	static struct macho_image img;
	const struct macho_image *lib_ptrs[MACHO_MAX_DEPS];
	int nlibs = 0;
	macho_die_status = 70; /* a refused image is a harness failure, not a guest exit status */
	const uint64_t base = (uint64_t)g_win;
	g_nloaded = 0;
	macho_map_image_as(&macho_arch_ppc, base, path, &img);
	load_image_deps(base, &img, lib_ptrs, &nlibs);
	binder_link(&img, lib_ptrs, nlibs);
	report_span("exe", &img);
	r = gmem_map(base + STACK_LO, STACK_HI - STACK_LO, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
	if (r < 0) die("map stack failed (%ld)", r);
	*sp = build_start(path);
	fprintf(stderr, "ppcg_host: window 0x%llx\n", (unsigned long long)base);
	return (uint32_t)img.entry;
}

int main(int argc, char **argv)
{
	int i = 1;
	for (; i < argc && argv[i][0] == '-' && argv[i][1] == '-'; i += 2) {
		if (i + 1 >= argc) die("usage: ppcg_host [--libsystem DYLIB] [--dylib GUEST_PATH=HOST_PATH]... [--alarm SECONDS] IMAGE [GUEST ARGS...]");
		if (strcmp(argv[i], "--libsystem") == 0) {
			add_dylib_map("/usr/lib/libSystem.B.dylib", argv[i + 1], true);
			g_libsystem = argv[i + 1];
		} else if (strcmp(argv[i], "--dylib") == 0) {
			parse_dylib_arg(argv[i + 1]);
		} else if (strcmp(argv[i], "--alarm") == 0) {
			char *end = NULL;
			unsigned long v = strtoul(argv[i + 1], &end, 10);
			if (!*argv[i + 1] || *end || v == 0 || v > 3600) die("--alarm wants 1 to 3600 seconds, got '%s'", argv[i + 1]);
			g_alarm = (unsigned)v;
		} else {
			die("unknown option %s", argv[i]);
		}
	}
	if (i >= argc) die("usage: ppcg_host [--libsystem DYLIB] [--dylib GUEST_PATH=HOST_PATH]... [--alarm SECONDS] IMAGE [GUEST ARGS...]");
	g_gargc = argc - i;
	g_gargv = argv + i;
	int translated = 0;
	size_t tsz = sizeof translated;
	if (sysctlbyname("sysctl.proc_translated", &translated, &tsz, NULL, 0) != 0) translated = 0;
#if defined(__arm64__)
	const char *arch = "arm64";
#else
	const char *arch = "other";
#endif
	fprintf(stderr, "ppcg_host: host arch=%s rosetta_translated=%d core=%s\n", arch, translated, getenv("DARLING_PPC_CORE") ? getenv("DARLING_PPC_CORE") : "default");

	struct emu_ppc_cpu cpu;
	memset(&cpu, 0, sizeof cpu);
	uint32_t sp = 0;
	cpu.pc = load_macho(argv[i], &sp);
	cpu.gpr[1] = sp;
	struct sigaction sa;
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = on_alarm;
	sigaction(SIGALRM, &sa, NULL);
	alarm(g_alarm);
	static const struct emu_ppc_host_ops ops = { on_syscall, on_exception, on_time_base, on_interrupt };
	darwin_ppc_run((uintptr_t)g_win, &cpu, &ops);
	die("guest stopped without exit");
}
