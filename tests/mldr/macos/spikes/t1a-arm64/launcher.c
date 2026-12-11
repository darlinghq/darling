/* SPDX-License-Identifier: GPL-3.0-only */
/* T1a-arm64 spike: arm64 launcher that file-maps two static Mach-O images and calls them.
 * It is a dynamic executable (the kernel rejects static arm64 ones) with its own entry point; its
 * code never calls into the host libSystem. Input files are untrusted. */
#include <stdint.h>
#include <stddef.h>
#include "sys_arm64.h"

struct mh64 { uint32_t magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags, reserved; };
struct lc { uint32_t cmd, cmdsize; };
struct seg64 {
	uint32_t cmd, cmdsize; char segname[16];
	uint64_t vmaddr, vmsize, fileoff, filesize; uint32_t maxprot, initprot, nsects, flags;
};
/* arm_thread_state64: x[29], fp, lr, sp, pc (regs[32]), cpsr+pad */
struct thr { uint32_t cmd, cmdsize, flavor, count; uint64_t regs[34]; };

#define MH_MAGIC_64 0xfeedfacfu
#define CPU_TYPE_ARM64 0x0100000cu
#define LC_SEGMENT_64 0x19u
#define LC_UNIXTHREAD 0x5u
#define ARM_THREAD_STATE64 6u
#define ARM_THREAD_STATE64_COUNT 68u
#define PAGE 0x4000ull /* Apple Silicon host page size */

/* Guest images must stay inside this window (checked against a region listing in run.sh). */
#define GUEST_LO 0x10000000000ull
#define GUEST_HI 0x11000000000ull
#define MAX_RANGES 64

static uint64_t range_lo[MAX_RANGES], range_hi[MAX_RANGES];
static int nranges;

static void say(const char *s) { long n = 0; while (s[n]) n++; sys_write(2, s, n); }
static void die(const char *s) { say("launcher: "); say(s); say("\n"); sys_exit(1); }
static int is_err(long r) { return r < 0 && r > -4096; }
static void die_errno(const char *s, long r)
{
	char b[16]; int n = 0; long e = -r;
	do { b[n++] = (char)('0' + e % 10); e /= 10; } while (e);
	say("launcher: "); say(s); say(" (errno ");
	for (int i = n - 1; i >= 0; i--) sys_write(2, &b[i], 1);
	say(")\n"); sys_exit(1);
}

/* Claim [lo,hi) in the guest window and reserve it with PROT_NONE without MAP_FIXED, so an
 * existing mapping is never replaced. */
static void claim_range(uint64_t lo, uint64_t hi)
{
	if (lo < GUEST_LO || hi > GUEST_HI || hi <= lo) die("segment outside guest window");
	for (int i = 0; i < nranges; i++)
		if (lo < range_hi[i] && hi > range_lo[i]) die("segment overlaps another mapped segment");
	if (nranges == MAX_RANGES) die("too many segments");
	long r = sys_mmap((void *)lo, hi - lo, 0, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (is_err(r)) die_errno("reserve failed", r);
	if ((uint64_t)r != lo) { sys_munmap((void *)r, hi - lo); die("guest address already in use"); }
	range_lo[nranges] = lo; range_hi[nranges] = hi; nranges++;
}

static uint64_t map_image(const char *path)
{
	long fd = sys_open(path, 0 /* O_RDONLY */);
	if (is_err(fd)) die("open failed");
	long fsize = sys_lseek(fd, 0, 2 /* SEEK_END */);
	if (is_err(fsize)) die("lseek failed");
	static char hdr[4096] __attribute__((aligned(16)));
	long got = sys_pread(fd, hdr, sizeof(hdr), 0);
	if (is_err(got) || got < (long)sizeof(struct mh64)) die("short read");
	struct mh64 *mh = (struct mh64 *)hdr;
	if (mh->magic != MH_MAGIC_64 || mh->cputype != CPU_TYPE_ARM64) die("not arm64 Mach-O");
	if (mh->sizeofcmds > (uint64_t)got - sizeof(*mh)) die("load commands exceed header buffer");
	char *p = hdr + sizeof(*mh), *end = p + mh->sizeofcmds;
	uint64_t entry = 0;
	uint64_t exec_lo[MAX_RANGES], exec_hi[MAX_RANGES];
	int nexec = 0;
	for (uint32_t i = 0; i < mh->ncmds; i++) {
		if ((uint64_t)(end - p) < sizeof(struct lc)) die("truncated load command");
		struct lc *c = (struct lc *)p;
		if (c->cmdsize < sizeof(struct lc) || c->cmdsize > (uint64_t)(end - p)) die("bad cmdsize");
		if (c->cmd == LC_SEGMENT_64) {
			if (c->cmdsize < sizeof(struct seg64)) die("short segment command");
			struct seg64 *s = (struct seg64 *)c;
			if (s->initprot == 0 && s->filesize == 0) { p += c->cmdsize; continue; } /* __PAGEZERO */
			if ((s->vmaddr | s->fileoff) & (PAGE - 1)) die("unaligned segment");
			if (s->filesize > s->vmsize || s->vmsize == 0) die("bad segment sizes");
			if (s->vmaddr + s->vmsize < s->vmaddr || s->fileoff + s->filesize < s->fileoff) die("segment overflow");
			if (s->fileoff + s->filesize > (uint64_t)fsize) die("segment beyond end of file");
			int prot = (int)(s->initprot & 7);
			if ((prot & PROT_WRITE) && (prot & PROT_EXEC)) die("writable+executable segment refused");
			uint64_t vm_end = (s->vmaddr + s->vmsize + PAGE - 1) & ~(PAGE - 1);
			claim_range(s->vmaddr, vm_end);
			uint64_t file_pages_end = s->vmaddr + ((s->filesize + PAGE - 1) & ~(PAGE - 1));
			if (s->filesize) {
				/* QUIRK: a file mmap that asks for PROT_EXEC directly fails with EPERM, while the same
				 * map without PROT_EXEC followed by mprotect(PROT_EXEC) succeeds. Not documented.
				 * Evidence: black-box probe, macOS 26.1 arm64 (tier 2), independent of file signature.
				 * Test: quirk_exec_mmap in run.sh. */
				long len = file_pages_end - s->vmaddr;
				int tail = s->vmsize > s->filesize && (s->filesize & (PAGE - 1));
				long r = sys_mmap((void *)s->vmaddr, len, (prot | (tail ? PROT_WRITE : 0)) & ~PROT_EXEC, MAP_PRIVATE | MAP_FIXED, fd, s->fileoff);
				if (is_err(r)) die_errno("mmap file segment failed", r);
				/* bytes of the last file page past filesize must read as zero (bss), even in read-only segments */
				if (tail) {
					char *z = (char *)(s->vmaddr + s->filesize);
					for (uint64_t k = 0, zn = PAGE - (s->filesize & (PAGE - 1)); k < zn; k++) z[k] = 0;
				}
				if (((prot & PROT_EXEC) || (tail && !(prot & PROT_WRITE))) && is_err(sys_mprotect((void *)s->vmaddr, len, prot)))
					die("mprotect failed");
			}
			if (vm_end > file_pages_end) {
				long r = sys_mmap((void *)file_pages_end, vm_end - file_pages_end, prot, MAP_PRIVATE | MAP_FIXED | MAP_ANON, -1, 0);
				if (is_err(r)) die_errno("mmap bss failed", r);
			}
			if (prot & PROT_EXEC) { exec_lo[nexec] = s->vmaddr; exec_hi[nexec] = vm_end; nexec++; }
		} else if (c->cmd == LC_UNIXTHREAD) {
			struct thr *t = (struct thr *)c;
			if (c->cmdsize < sizeof(struct thr) ||t->flavor != ARM_THREAD_STATE64 || t->count != ARM_THREAD_STATE64_COUNT)
				die("bad LC_UNIXTHREAD");
			entry = t->regs[32];
		}
		p += c->cmdsize;
	}
	sys_close(fd);
	int entry_exec = 0;
	for (int i = 0; i < nexec; i++) if (entry >= exec_lo[i] && entry < exec_hi[i]) entry_exec = 1;
	if (!entry || !entry_exec) die("entry not inside an executable segment");
	return entry;
}

/* Entry point (-e _start): dyld calls it like main(). */
long start(long argc, char **argv)
{
	if (argc < 3) die("usage: launcher A B [sleep-seconds]");
	void (*b)(const char *, long) = (void (*)(const char *, long))map_image(argv[2]);
	void (*a)(void (*)(const char *, long)) = (void (*)(void (*)(const char *, long)))map_image(argv[1]);
	a(b);
	say("launcher: done\n");
	if (argc > 3) {
		long secs = 0; for (const char *q = argv[3]; *q; q++) secs = secs * 10 + (*q - '0');
		sys_sleep(secs);
	}
	sys_exit(0);
	return 0;
}
