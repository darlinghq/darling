/* SPDX-License-Identifier: GPL-3.0-only */
/* T1a spike: libSystem-free x86_64 launcher that file-maps two static Mach-O images and calls them.
 * Input files are untrusted: every size, offset and address is validated before use. */
#include <stdint.h>
#include <stddef.h>
#include "sys.h"

struct mh64 { uint32_t magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags, reserved; };
struct lc { uint32_t cmd, cmdsize; };
struct seg64 {
	uint32_t cmd, cmdsize; char segname[16];
	uint64_t vmaddr, vmsize, fileoff, filesize; uint32_t maxprot, initprot, nsects, flags;
};
struct thr { uint32_t cmd, cmdsize, flavor, count; uint64_t regs[21]; }; /* x86_THREAD_STATE64: rip is regs[16] */

#define MH_MAGIC_64 0xfeedfacfu
#define CPU_TYPE_X86_64 0x01000007u
#define LC_SEGMENT_64 0x19u
#define LC_UNIXTHREAD 0x5u
#define X86_THREAD_STATE64 4u
#define X86_THREAD_STATE64_COUNT 42u
#define PAGE 0x1000ull

/* Guest images must stay inside this window: it excludes the Rosetta runtime (below), the launcher
 * (0x7ff000000000) and the stack (above). Window taken from the region baseline in run.sh. */
#define GUEST_LO 0x200000000ull
#define GUEST_HI 0x7000000000ull
#define MAX_RANGES 64

static uint64_t range_lo[MAX_RANGES], range_hi[MAX_RANGES];
static int nranges;

static void say(const char *s) { long n = 0; while (s[n]) n++; sys_write(2, s, n); }
static void die(const char *s) { say("launcher: "); say(s); say("\n"); sys_exit(1); }

static int is_err(long r) { return r < 0 && r > -4096; }

static void claim_range(uint64_t lo, uint64_t hi)
{
	if (lo < GUEST_LO || hi > GUEST_HI || hi <= lo) die("segment outside guest window or overlaps launcher");
	for (int i = 0; i < nranges; i++)
		if (lo < range_hi[i] && hi > range_lo[i]) die("segment overlaps another mapped segment");
	if (nranges == MAX_RANGES) die("too many segments");
	range_lo[nranges] = lo; range_hi[nranges] = hi; nranges++;
}

/* Maps all segments of a static thin x86_64 image from the file; returns the entry address. */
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
	if (mh->magic != MH_MAGIC_64 || mh->cputype != CPU_TYPE_X86_64) die("not x86_64 Mach-O");
	if (mh->sizeofcmds > (uint64_t)got - sizeof(*mh)) die("load commands exceed header buffer");
	char *p = hdr + sizeof(*mh), *end = p + mh->sizeofcmds;
	uint64_t entry = 0;
	int entry_exec = 0;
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
			uint64_t vm_end = (s->vmaddr + s->vmsize + PAGE - 1) & ~(PAGE - 1);
			claim_range(s->vmaddr, vm_end);
			int prot = (int)(s->initprot & 7);
			if (s->filesize) {
				uint64_t map_len = (s->filesize + PAGE - 1) & ~(PAGE - 1);
				if (map_len > vm_end - s->vmaddr) map_len = vm_end - s->vmaddr;
				long r = sys_mmap((void *)s->vmaddr, map_len, prot | 2 /* write, to zero the bss tail */,
					MAP_PRIVATE | MAP_FIXED, fd, s->fileoff);
				if (is_err(r)) die("mmap file segment failed");
				/* zero the part of the last file page that lies beyond filesize */
				if (s->vmsize > s->filesize && (s->filesize & (PAGE - 1))) {
					char *z = (char *)(s->vmaddr + s->filesize);
					uint64_t zn = PAGE - (s->filesize & (PAGE - 1));
					for (uint64_t k = 0; k < zn; k++) z[k] = 0;
				}
				if (!(prot & 2)) {
					if (is_err(sys_mprotect((void *)s->vmaddr, map_len, prot))) die("mprotect failed");
				}
			}
			uint64_t bss_lo = (s->vmaddr + s->filesize + PAGE - 1) & ~(PAGE - 1);
			if (vm_end > bss_lo) {
				long r = sys_mmap((void *)bss_lo, vm_end - bss_lo, prot, MAP_PRIVATE | MAP_FIXED | MAP_ANON, -1, 0);
				if (is_err(r)) die("mmap bss failed");
			}
			if (prot & 4) { exec_lo[nexec] = s->vmaddr; exec_hi[nexec] = vm_end; nexec++; }
		} else if (c->cmd == LC_UNIXTHREAD) {
			struct thr *t = (struct thr *)c;
			if (c->cmdsize < sizeof(struct thr) || t->flavor != X86_THREAD_STATE64 || t->count != X86_THREAD_STATE64_COUNT)
				die("bad LC_UNIXTHREAD");
			entry = t->regs[16];
		}
		p += c->cmdsize;
	}
	sys_close(fd);
	for (int i = 0; i < nexec; i++) if (entry >= exec_lo[i] && entry < exec_hi[i]) entry_exec = 1;
	if (!entry || !entry_exec) die("entry not inside an executable segment");
	return entry;
}

long launcher_main(long *sp)
{
	long argc = sp[0];
	char **argv = (char **)(sp + 1);
	if (argc < 3) die("usage: launcher A B [sleep-seconds]");
	void (*b)(const char *, long) = (void (*)(const char *, long))map_image(argv[2]);
	void (*a)(void (*)(const char *, long)) = (void (*)(void (*)(const char *, long)))map_image(argv[1]);
	a(b);
	say("launcher: done\n");
	if (argc > 3) { /* pause so lldb can inspect us */
		long secs = 0; for (const char *q = argv[3]; *q; q++) secs = secs * 10 + (*q - '0');
		sys_sleep(secs);
	}
	sys_exit(0);
	return 0;
}

__asm__(".globl _start\n_start:\n  mov %rsp, %rdi\n  and $-16, %rsp\n  call _launcher_main\n  ud2\n");
