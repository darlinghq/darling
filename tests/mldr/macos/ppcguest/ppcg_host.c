/* SPDX-License-Identifier: GPL-3.0-only */
/* Host harness: maps ppc Mach-O guests and our libSystem into a 4 GiB gmem window, binds them and runs them on Dolphin's PPC cores.
 * Darwin ppc syscalls: r0 = number, success skips the instruction after `sc`, failure sets CR0.SO with errno in r3; status 70 is ours. */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <mach/mach_time.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include "binder.h"
#include "emu_ppc_backend.h"
#include "gmem.h"
#include "macho_map.h"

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

extern size_t darwin_ppc_block_count(void);
extern void darwin_ppc_run(uintptr_t base, struct emu_ppc_cpu *, const struct emu_ppc_host_ops *);

static uint8_t *g_win;
static bool g_fds[256]; /* host fds the guest opened: it may use these and the stdio fds only */
static uint32_t g_mmap_next = MMAP_LO;
static const char *g_libsystem;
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
		int err = guest_path(a0, path, sizeof path);
		if (err) return fail(cpu, err);
		fd = open(path, (int)a1, (mode_t)a2);
		if (fd < 0) return fail(cpu, errno);
		if ((size_t)fd >= sizeof g_fds) { close(fd); return fail(cpu, EMFILE); }
		g_fds[fd] = true;
		return succeed(cpu, (uint32_t)fd);
	}
	case SYS_close:
		if ((fd = host_fd(a0, 0)) < 0) return fail(cpu, EBADF); /* the stdio fds are the harness's own */
		g_fds[fd] = false;
		return close(fd) != 0 ? fail(cpu, errno) : succeed(cpu, 0);
	case SYS_getpid:
		return succeed(cpu, (uint32_t)getpid());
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

/* Maps the images into the gmem window and the stack; returns the entry address. */
static uint32_t load_macho(const char *path, uint32_t *sp)
{
	void *raw = mmap(NULL, 3 * WINDOW_SIZE, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
	if (raw == MAP_FAILED) die("reserve guest window: %s", strerror(errno));
	g_win = (uint8_t *)(((uintptr_t)raw + (1u << 20) + WINDOW_SIZE - 1) & ~(WINDOW_SIZE - 1)); /* PROT_NONE space on both sides */
	if (munmap(g_win, WINDOW_SIZE) != 0) die("release guest window: %s", strerror(errno));
	long r = gmem_init((uint64_t)g_win, WINDOW_SIZE);
	if (r < 0) die("gmem_init failed (%ld)", r);
	static struct macho_image img, libs[MACHO_MAX_DEPS];
	const struct macho_image *lib_ptrs[MACHO_MAX_DEPS];
	macho_die_status = 70; /* a refused image is a harness failure, not a guest exit status */
	const uint64_t base = (uint64_t)g_win;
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
	darwin_ppc_run((uintptr_t)g_win, &cpu, &ops);
	die("guest stopped without exit");
}
