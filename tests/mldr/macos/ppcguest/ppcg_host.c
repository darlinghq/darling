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
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include "binder.h"
#include "emu_ppc_backend.h"
#include "gmem.h"
#include "guest_sys.h"
#include "macho_map.h"

#define WINDOW_SIZE (1ull << 32)
#define STACK_LO 0xEFF00000u
#define STACK_HI 0xF0000000u
#define MMAP_LO 0x20000000u
#define MMAP_HI 0x70000000u
#define START_BUDGET 0x40000u
#define CR0_SO 0x10000000u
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
#define SYS_dup2 90
#define SYS_fcntl 92
#define SYS_gettimeofday 116
#define SYS_pread 153
#define SYS_pwrite 154
#define SYS_openat 463
#define TRAP_swtch_pri (-59) /* the one Mach trap forwarded (sched_yield): r0 negative, returns to the instruction after sc */

extern size_t darwin_ppc_block_count(void);
extern void darwin_ppc_run(uintptr_t base, struct emu_ppc_cpu *, const struct emu_ppc_host_ops *);

static const char *g_libsystem;
static unsigned g_alarm = 10;
static uint64_t g_syscalls;
static int g_gargc;
static char **g_gargv;

static void vdie(const char *fmt, va_list ap)
{
	fputs("ppcg_host: ", stderr);
	vfprintf(stderr, fmt, ap);
	fputc('\n', stderr);
	fflush(stdout);
	_exit(70);
}

static void die(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
static void die(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vdie(fmt, ap);
	va_end(ap);
	_exit(70);
}

static void gs_die(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void gs_die(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vdie(fmt, ap);
	va_end(ap);
}

static struct guest_sys g_gs = {
	.win_size = WINDOW_SIZE,
	.use_gmem = true,
	.allow_shared_fixed = false,
	.mmap_next = MMAP_LO,
	.mmap_hi = MMAP_HI,
	.die_fn = gs_die,
};

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put64(uint8_t *p, uint64_t v) { put32(p, (uint32_t)(v >> 32)); put32(p + 4, (uint32_t)v); }

static void *guest_ptr(uint64_t g, uint64_t len) { return guest_sys_ptr(&g_gs, g, len); }
static bool guest_ok(uint64_t g, uint64_t len, unsigned access) { return guest_sys_ok(&g_gs, g, len, access); }
static int host_fd(uint32_t fd, unsigned stdio) { return guest_sys_host_fd(&g_gs, fd, stdio); }
static int guest_path(uint32_t g, char *out, size_t cap) { return guest_sys_path(&g_gs, g, out, cap); }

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
		uint64_t r = 0;
		int err = guest_path(a0, path, sizeof path);
		if (err || (err = guest_sys_open(&g_gs, path, (int)a1, (int)a2, &r))) return fail(cpu, err);
		return succeed(cpu, (uint32_t)r);
	}
	case SYS_close: {
		int err = guest_sys_close(&g_gs, a0);
		return err ? fail(cpu, err) : succeed(cpu, 0);
	}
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
		uint64_t r = 0;
		int err = guest_path(a1, path, sizeof path);
		if (err || (err = guest_sys_openat(&g_gs, a0, path, (int)a2, (int)a3, &r))) return fail(cpu, err);
		return succeed(cpu, (uint32_t)r);
	}
	case SYS_unlink: case SYS_chdir: case SYS_access: {
		char path[1024];
		int err = guest_path(a0, path, sizeof path);
		if (err) return fail(cpu, err);
		int r = no == SYS_unlink ? unlink(path) : no == SYS_chdir ? chdir(path) : access(path, (int)a1);
		return r != 0 ? fail(cpu, errno) : succeed(cpu, 0);
	}
	case SYS_kill: {
		int err = guest_sys_kill(&g_gs, (int32_t)a0, (int32_t)a1, a2, "pc", cpu->pc - 4);
		return err ? fail(cpu, err) : succeed(cpu, 0);
	}
	case SYS_dup: {
		uint64_t r = 0;
		int err = guest_sys_dup(&g_gs, a0, &r);
		return err ? fail(cpu, err) : succeed(cpu, (uint32_t)r);
	}
	case SYS_dup2: {
		uint64_t r = 0;
		int err = guest_sys_dup2(&g_gs, a0, a1, &r);
		return err ? fail(cpu, err) : succeed(cpu, (uint32_t)r);
	}
	case SYS_pipe: {
		uint64_t r0 = 0, r1 = 0;
		int err = guest_sys_pipe(&g_gs, &r0, &r1);
		if (err) return fail(cpu, err);
		cpu->gpr[4] = (uint32_t)r1;
		return succeed(cpu, (uint32_t)r0);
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
	case SYS_ioctl: {
		int err = guest_sys_ioctl_check(&g_gs, a0, a1, "pc", cpu->pc - 4, &fd);
		if (err) return fail(cpu, err);
		const uint32_t len = (a1 >> 16) & 0x1fff;
		uint8_t tmp[16] = { 0 };
		if (a1 == GS_FIONBIO) {
			if (!guest_ok(a2, 4, GMEM_PROT_READ)) return fail(cpu, EFAULT);
			int v = (int)be32(guest_ptr(a2, 4));
			return ioctl(fd, a1, &v) != 0 ? fail(cpu, errno) : succeed(cpu, 0);
		}
		if (ioctl(fd, a1, tmp) != 0) return fail(cpu, errno);
		if (a1 == GS_FIOCLEX || a1 == GS_FIONCLEX) return succeed(cpu, 0);
		if (!guest_ok(a2, len, GMEM_PROT_WRITE)) return fail(cpu, EFAULT);
		uint8_t *dst = guest_ptr(a2, len);
		if (a1 == GS_FIONREAD) {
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
		uint64_t r = 0;
		int err = guest_sys_fcntl_check(&g_gs, a0, cmd, a2, "pc", cpu->pc - 4, &fd, &r);
		if (err) return fail(cpu, err);
		if (cmd == F_GETPATH) {
			char path[1024];
			if (fcntl(fd, F_GETPATH, path) != 0) return fail(cpu, errno);
			size_t len = strlen(path) + 1;
			if (!guest_ok(a2, len, GMEM_PROT_WRITE)) return fail(cpu, EFAULT);
			memcpy(guest_ptr(a2, len), path, len);
			return succeed(cpu, 0);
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
		uint64_t at = 0;
		int err = guest_sys_mmap(&g_gs, a0, a1, a2, a3, (int32_t)a4, (int64_t)(((uint64_t)cpu->gpr[8] << 32) | cpu->gpr[9]), &at);
		return err ? fail(cpu, err) : succeed(cpu, (uint32_t)at);
	}
	case SYS_munmap: {
		uint64_t plen = ((uint64_t)a1 + GMEM_PAGE - 1) & ~(GMEM_PAGE - 1);
		if ((a0 & (GMEM_PAGE - 1)) || a1 == 0 || a0 + plen > WINDOW_SIZE) return fail(cpu, EINVAL);
		long r = gmem_unmap((uint64_t)g_gs.win + a0, plen);
		return r < 0 ? fail(cpu, (int)-r) : succeed(cpu, 0);
	}
	case SYS_mprotect: {
		uint64_t plen = ((uint64_t)a1 + GMEM_PAGE - 1) & ~(GMEM_PAGE - 1);
		if ((a2 & ~7u) || ((a2 & 2) && (a2 & 4)) || (a0 & (GMEM_PAGE - 1))) return fail(cpu, EINVAL);
		if (!plen) return succeed(cpu, 0);
		if (a0 + plen > WINDOW_SIZE) return fail(cpu, ENOMEM);
		long r = gmem_protect((uint64_t)g_gs.win + a0, plen, (a2 & 3) | (a2 & 4 ? GMEM_PROT_READ : 0));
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
		top -= (uint32_t)n_; memcpy(g_gs.win + top, s, n_); dst = top; } while (0)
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
	uint8_t *v = g_gs.win + sp;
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

/* Maps the images into the gmem window and the stack; returns the entry address. */
static uint32_t load_macho(const char *path, uint32_t *sp)
{
	void *raw = mmap(NULL, 3 * WINDOW_SIZE, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
	if (raw == MAP_FAILED) die("reserve guest window: %s", strerror(errno));
	g_gs.win = (uint8_t *)(((uintptr_t)raw + (1u << 20) + WINDOW_SIZE - 1) & ~(WINDOW_SIZE - 1)); /* PROT_NONE space on both sides */
	if (munmap(g_gs.win, WINDOW_SIZE) != 0) die("release guest window: %s", strerror(errno));
	long r = gmem_init((uint64_t)g_gs.win, WINDOW_SIZE);
	if (r < 0) die("gmem_init failed (%ld)", r);
	static struct macho_image img, libs[MACHO_MAX_DEPS];
	const struct macho_image *lib_ptrs[MACHO_MAX_DEPS];
	macho_die_status = 70; /* a refused image is a harness failure, not a guest exit status */
	const uint64_t base = (uint64_t)g_gs.win;
	macho_map_image_as(&macho_arch_ppc, base, path, &img);
	for (int i = 0; i < img.ndeps; i++) {
		for (int j = 0; j < i; j++)
			if (strcmp(img.deps[i], img.deps[j]) == 0) die("duplicate dependency %s", img.deps[i]);
		if (strcmp(img.deps[i], "/usr/lib/libSystem.B.dylib") != 0 || !g_libsystem) die("no mapping for dependency %s", img.deps[i]);
		if (access(g_libsystem, R_OK) != 0) die("cannot open --libsystem %s: %s", g_libsystem, strerror(errno));
		macho_map_image_as(&macho_arch_ppc, base, g_libsystem, &libs[i]);
		binder_link(&libs[i], NULL, 0);
		lib_ptrs[i] = &libs[i];
		report_span("libsystem", &libs[i]);
	}
	binder_link(&img, lib_ptrs, img.ndeps);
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
		if (i + 1 >= argc) die("usage: ppcg_host [--libsystem DYLIB] [--alarm SECONDS] IMAGE [GUEST ARGS...]");
		if (strcmp(argv[i], "--libsystem") == 0) {
			g_libsystem = argv[i + 1];
		} else if (strcmp(argv[i], "--alarm") == 0) {
			char *end = NULL;
			unsigned long v = strtoul(argv[i + 1], &end, 10);
			if (!*argv[i + 1] || *end || v == 0 || v > 3600) die("--alarm wants 1 to 3600 seconds, got '%s'", argv[i + 1]);
			g_alarm = (unsigned)v;
		} else {
			die("unknown option %s", argv[i]);
		}
	}
	if (i >= argc) die("usage: ppcg_host [--libsystem DYLIB] [--alarm SECONDS] IMAGE [GUEST ARGS...]");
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
	darwin_ppc_run((uintptr_t)g_gs.win, &cpu, &ops);
	die("guest stopped without exit");
}
