/* SPDX-License-Identifier: GPL-3.0-only */
/* Host harness: maps a 32-bit big-endian PowerPC Mach-O into a 4 GiB guest window of this arm64 process
 * and runs it on Dolphin's PPC cores through darwin_ppc.cpp (Darling's backend ABI, emu_ppc_backend.h).
 * Uses normal libc: the engine is C++ and needs it anyway. Guest syscalls follow the Darwin PPC
 * convention (number in r0, args r3..; success skips the instruction after `sc`, error sets CR0.SO
 * and returns errno in r3) and are translated here to host syscalls. Unknown ones are fatal.
 *
 * A guest address is an offset into the window (arm64 macOS needs a 4 GiB __PAGEZERO, so the low 4 GiB
 * of the process cannot hold the guest as it does for Darling on Linux). */
#include <errno.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include "emu_ppc_backend.h"
#include "host/ha_cpu.h"
#include "host/ha_page.h"

#define GUEST_LO ((unsigned)HA_PAGE_SIZE)     /* leave the first host page unmapped, as a guest null page */
#define GUEST_STACK_TOP 0xF0000000u
#define GUEST_STACK_SIZE 0x100000u
#define HOST_PAGE ((unsigned)HA_PAGE_SIZE)
#define SYS_exit 1
#define SYS_write 4
#define CR0_SO 0x10000000u

extern size_t darwin_ppc_block_count(void);
extern void darwin_ppc_run(uintptr_t base, struct emu_ppc_cpu *, const struct emu_ppc_host_ops *);

static uint8_t *g_win; /* host address of guest address 0 */

static int g_exit_status = -1;

static void die(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
#include <stdarg.h>
static void die(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	fputs("ppc_host: ", stderr);
	vfprintf(stderr, fmt, ap);
	fputc('\n', stderr);
	va_end(ap);
	exit(70);
}

static uint32_t be32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* Maps the image and fills the registers in `cpu`; every malformed input is fatal. */
static void load_image(const char *path, struct emu_ppc_cpu *cpu)
{
	int fd = open(path, O_RDONLY);
	if (fd < 0)
		die("%s: %s", path, strerror(errno));
	struct stat st;
	if (fstat(fd, &st) != 0 || st.st_size < 28 || st.st_size > (1 << 28))
		die("%s: bad size", path);
	size_t len = (size_t)st.st_size;
	uint8_t *f = malloc(len);
	if (!f || read(fd, f, len) != (ssize_t)len)
		die("%s: read failed", path);
	close(fd);

	if (be32(f) != 0xFEEDFACEu)
		die("not a 32-bit big-endian Mach-O (magic 0x%08x)", be32(f));
	if (be32(f + 4) != 18)
		die("cputype %u is not PowerPC (18)", be32(f + 4));
	if (be32(f + 12) != 2)
		die("filetype %u is not MH_EXECUTE", be32(f + 12));
	uint32_t ncmds = be32(f + 16), sizeofcmds = be32(f + 20);
	if (sizeofcmds > len - 28 || ncmds > sizeofcmds / 8)
		die("load commands exceed the file");

	int have_pc = 0;
	size_t off = 28;
	for (uint32_t i = 0; i < ncmds; i++) {
		if (off + 8 > 28 + sizeofcmds)
			die("load command %u outside the command area", i);
		uint32_t cmd = be32(f + off), size = be32(f + off + 4);
		if (size < 8 || size % 4 || off + size > 28 + sizeofcmds)
			die("load command %u has size %u", i, size);
		if (cmd == 0x1) { /* LC_SEGMENT */
			if (size < 56)
				die("short LC_SEGMENT");
			const uint8_t *s = f + off;
			uint32_t vmaddr = be32(s + 24), vmsize = be32(s + 28), fileoff = be32(s + 32),
				 filesize = be32(s + 36), initprot = be32(s + 44);
			if (vmsize == 0 && filesize == 0)
				goto next;
			if (vmaddr < GUEST_LO || vmaddr % HOST_PAGE)
				die("segment at 0x%x: below 0x%x or not aligned to the host page (0x%x)", vmaddr, GUEST_LO, HOST_PAGE);
			if (vmsize < filesize || vmaddr + (uint64_t)vmsize > GUEST_STACK_TOP - GUEST_STACK_SIZE)
				die("segment at 0x%x: bad vmsize 0x%x", vmaddr, vmsize);
			if (fileoff > len || filesize > len - fileoff)
				die("segment at 0x%x: file range outside the file", vmaddr);
			uint64_t span = ((uint64_t)vmsize + HOST_PAGE - 1) & ~(uint64_t)(HOST_PAGE - 1);
			void *m = mmap(g_win + vmaddr, span, PROT_READ | PROT_WRITE,
				       MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
			if (m == MAP_FAILED)
				die("mmap guest segment at 0x%x: %s", vmaddr, strerror(errno));
			memcpy(m, f + fileoff, filesize);
			/* The interpreter reads guest memory with host loads; keep it readable, honour w/x. */
			int prot = PROT_READ | ((initprot & 2) ? PROT_WRITE : 0);
			if (mprotect(m, span, prot) != 0)
				die("mprotect: %s", strerror(errno));
		} else if (cmd == 0x5) { /* LC_UNIXTHREAD */
			if (size != 16 + 40 * 4 || be32(f + off + 8) != 1 || be32(f + off + 12) != 40)
				die("LC_UNIXTHREAD is not a PPC_THREAD_STATE of 40 words");
			const uint8_t *st32 = f + off + 16;
			cpu->pc = be32(st32);
			for (int r = 0; r < 32; r++)
				cpu->gpr[r] = be32(st32 + 4 * (2 + r));
			have_pc = 1;
		}
	next:
		off += size;
	}
	if (!have_pc)
		die("no LC_UNIXTHREAD");
	free(f);

	void *stk = mmap(g_win + (GUEST_STACK_TOP - GUEST_STACK_SIZE), GUEST_STACK_SIZE,
			 PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
	if (stk == MAP_FAILED)
		die("mmap guest stack: %s", strerror(errno));
	if (cpu->gpr[1] == 0)
		cpu->gpr[1] = GUEST_STACK_TOP - 64;
}

static enum emu_ppc_next on_syscall(struct emu_ppc_cpu *cpu, uint32_t inst)
{
	(void)inst;
	uint32_t no = cpu->gpr[0];
	switch (no) {
	case SYS_exit:
		g_exit_status = (int)(cpu->gpr[3] & 0xFF);
		return EMU_PPC_STOP;
	case SYS_write: {
		if (cpu->gpr[3] != 1 && cpu->gpr[3] != 2) { /* the guest may only write to stdout and stderr */
			cpu->gpr[3] = EBADF;
			cpu->cr |= CR0_SO;
			return EMU_PPC_CONTINUE;
		}
		/* the range must stay inside the window; unmapped pages inside it give EFAULT from the host */
		ssize_t n = -1;
		if ((uint64_t)cpu->gpr[4] + cpu->gpr[5] > 0x100000000ull)
			errno = EFAULT;
		else
			n = write((int)cpu->gpr[3], g_win + cpu->gpr[4], cpu->gpr[5]);
		if (n < 0) {
			cpu->gpr[3] = (uint32_t)errno;
			cpu->cr |= CR0_SO;
		} else {
			cpu->gpr[3] = (uint32_t)n;
			cpu->cr &= ~CR0_SO;
			cpu->pc += 4; /* success skips the instruction after sc */
		}
		return EMU_PPC_CONTINUE;
	}
	case (uint32_t)-28: /* Prototype: mach_task_self_trap. Mach traps take a negative r0 and do not skip. */
		cpu->gpr[3] = mach_task_self();
		fprintf(stderr, "ppc_host: mach trap -28 -> 0x%x\n", cpu->gpr[3]);
		return EMU_PPC_CONTINUE;
	default:
		die("unsupported guest syscall %u at pc 0x%08x", no, cpu->pc - 4);
	}
}

static enum emu_ppc_next on_exception(struct emu_ppc_cpu *cpu, enum emu_ppc_exception kind, uint32_t cause,
				      uint32_t address)
{
	die("guest exception %d (cause 0x%x) at pc 0x%08x, address 0x%08x", (int)kind, cause, cpu->pc, address);
}

static uint64_t on_time_base(void)
{
	return mach_absolute_time();
}

static enum emu_ppc_next on_interrupt(struct emu_ppc_cpu *cpu)
{
	(void)cpu;
	return EMU_PPC_CONTINUE;
}

int main(int argc, char **argv)
{
	if (argc != 2)
		die("usage: ppc_host GUEST");
	int translated = 0;
	size_t sz = sizeof translated;
	if (sysctlbyname("sysctl.proc_translated", &translated, &sz, NULL, 0) != 0)
		translated = 0;
	const char *arch = HA_CPU_NAME;
	fprintf(stderr, "ppc_host: host arch=%s rosetta_translated=%d core=%s\n", arch, translated,
		getenv("DARLING_PPC_CORE") ? getenv("DARLING_PPC_CORE") : "default");
	// dolphin-ppc's JIT wants an inaccessible host page right after base + 2^32 (MMU.h in dolphin-ppc). This window
	// meets it without one: the segments end below 0xF0000000 and the stack at 0xF0000000, and the guest has no mmap, so
	// the window's top page stays PROT_NONE and a straddling access faults inside the window. If the harness ever maps
	// that top page, it must also reserve the page after the window.
	void *w = mmap(NULL, 1ull << 32, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
	if (w == MAP_FAILED)
		die("reserve guest window: %s", strerror(errno));
	g_win = w;

	struct emu_ppc_cpu cpu;
	memset(&cpu, 0, sizeof cpu);
	load_image(argv[1], &cpu);

	static const struct emu_ppc_host_ops ops = {on_syscall, on_exception, on_time_base, on_interrupt};
	darwin_ppc_run((uintptr_t)g_win, &cpu, &ops);
	fprintf(stderr, "ppc_host: translated_blocks=%zu\n", darwin_ppc_block_count());
	if (g_exit_status < 0)
		die("guest stopped without exit");
	fflush(stdout);
	return g_exit_status;
}
