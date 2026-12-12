/* SPDX-License-Identifier: GPL-3.0-only */
/* Unified Mach-O mapper for the macOS launcher (arm64 and x86_64 hosts; i386 and x86_64 guest rows for
 * an emulation engine, mapped through gmem). Raw syscalls only: nothing here
 * may call into the host libc. Input files are untrusted, so every size, offset and address is
 * validated before use. Fat parsing reads the same formats as src/startup/mldr/fat_slice.c
 * (universal magics in both byte orders, 32- and 64-bit rows) but is deliberately stricter: the
 * first row for our cputype is the only candidate, and a malformed one is fatal instead of being
 * skipped in favour of a later row. The code is written fresh. */
#include <stddef.h>
#include "macho_map.h"
#include "gmem.h"
#include "sys_host.h"

const struct macho_arch macho_arch_arm64 = {
	"arm64", 0x0100000cu, 6 /* ARM_THREAD_STATE64 */, 68, 32, 0x4000ull,
	0x10000000000ull, 0x11000000000ull, /* the kernel honours address hints from 1 TiB up on arm64 */
	0xfeedfacfu, 0, 0, 0,
};
const struct macho_arch macho_arch_x86_64 = {
	"x86_64", 0x01000007u, 4 /* x86_THREAD_STATE64 */, 42, 16, 0x1000ull,
	0x200000000ull, 0x7000000000ull, /* clear of the Rosetta runtime, the launcher at 0x7ff000000000 and the stack */
	0xfeedfacfu, 0, 0, 0,
};
/* i386: 32-bit Mach-O, i386_THREAD_STATE (16 words, eip is word 10), a 4 GiB window whose first page is
 * the null page. */
const struct macho_arch macho_arch_i386 = {
	"i386", 7u, 1 /* i386_THREAD_STATE */, 16, 10, 0x1000ull,
	0x1000ull, 0x100000000ull,
	0xfeedfaceu, 1, 0, 0,
};
/* x86_64 guest in an emulator window of 64 GiB: the usual 4 GiB __PAGEZERO, so segments start at 4 GiB. */
const struct macho_arch macho_arch_x86_64_fex = {
	"x86_64-fex", 0x01000007u, 4 /* x86_THREAD_STATE64 */, 42, 16, 0x1000ull,
	0x100000000ull, 0x1000000000ull,
	0xfeedfacfu, 1, 0, 0,
};
/* ppc: 32-bit big-endian, PPC_THREAD_STATE (40 words, srr0 first), 4 GiB window of 4K pages. QUIRK: cctools-port ld64 (ppc, 10.6)
 * writes rebase and bind streams without DONE (tier 2, dyldinfo -opcodes); test: tests/mldr-macos/ppcguest/run.sh. */
const struct macho_arch macho_arch_ppc = {
	"ppc", 18u, 1 /* PPC_THREAD_STATE */, 40, 0, 0x1000ull,
	0x1000ull, 0x100000000ull,
	0xfeedfaceu, 1, 1, 1,
};
#if defined(__aarch64__)
const struct macho_arch *const macho_arch_host = &macho_arch_arm64;
#else
const struct macho_arch *const macho_arch_host = &macho_arch_x86_64;
#endif

struct mh64 { uint32_t magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags, reserved; }; /* a 32-bit header ends before `reserved` */
struct lc { uint32_t cmd, cmdsize; };
struct seg64 {
	uint32_t cmd, cmdsize; char segname[16];
	uint64_t vmaddr, vmsize, fileoff, filesize; uint32_t maxprot, initprot, nsects, flags;
};

#define MH_MAGIC_64 0xfeedfacfu
#define LC_SEGMENT 0x1u
#define LC_SEGMENT_64 0x19u
#define LC_UNIXTHREAD 0x5u
#define LC_SYMTAB 0x2u
#define LC_DYSYMTAB 0xbu
#define LC_ID_DYLIB 0xdu
#define LC_DYLD_INFO 0x22u
#define LC_DYLD_INFO_ONLY 0x80000022u
#define LC_MAIN 0x80000028u
#define LC_DYLD_CHAINED_FIXUPS 0x80000034u
#define MH_EXECUTE 2u
#define MH_DYLIB 6u
#define MH_DYLINKER 7u
#define MH_PIE 0x200000u
#define LC_LOAD_DYLIB 0xcu
#define LC_LOAD_WEAK_DYLIB 0x80000018u
#define LC_REEXPORT_DYLIB 0x8000001fu
#define LC_LAZY_LOAD_DYLIB 0x20u
#define LC_LOAD_UPWARD_DYLIB 0x80000023u
#define HDR_BUF 4096
#define MAX_FAT_ARCHES 64 /* 8 + 64 * 32 fits in HDR_BUF */
#define MAX_RANGES 64

static uint64_t range_lo[MAX_RANGES], range_hi[MAX_RANGES];
static int nranges;
static uint64_t reloc_next; /* next free load address for slid images */
static const struct macho_arch *used_arch; /* the one row this process maps */

int macho_die_status = 1;
void macho_say(const char *s) { long n = 0; while (s[n]) n++; sys_write(2, s, n); }
void macho_die(const char *s) { macho_say("launcher: "); macho_say(s); macho_say("\n"); sys_exit(macho_die_status); __builtin_unreachable(); }
static int g_be; /* byte order of the image being parsed */
static int is_err(long r) { return r < 0 && r > -4096; }
static void die_errno(const char *s, long r)
{
	char b[16]; int n = 0; long e = -r;
	do { b[n++] = (char)('0' + e % 10); e /= 10; } while (e);
	macho_say("launcher: "); macho_say(s); macho_say(" (errno ");
	for (int i = n - 1; i >= 0; i--) sys_write(2, &b[i], 1);
	macho_say(")\n"); sys_exit(macho_die_status);
}

/* Byte-wise reads: header fields may be unaligned and fat headers are big-endian. */
static uint32_t rd32(const uint8_t *p, int big)
{
	return big ? ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]
	           : ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | p[0];
}
static uint64_t rd64(const uint8_t *p, int big)
{
	return big ? ((uint64_t)rd32(p, 1) << 32) | rd32(p + 4, 1) : ((uint64_t)rd32(p + 4, 0) << 32) | rd32(p, 0);
}
static uint32_t f32(const uint8_t *p) { return rd32(p, g_be); }
static uint64_t f64(const uint8_t *p) { return rd64(p, g_be); }
static void copy(void *dst, const void *src, size_t n)
{
	for (size_t i = 0; i < n; i++) ((char *)dst)[i] = ((const char *)src)[i];
}

/* A dylib command's name must be a NUL-terminated string inside the command and fit the buffer. */
static void copy_name(char *dst, const uint8_t *cmd, uint32_t cmdsize)
{
	uint32_t off = f32(cmd + 8);
	if (off < 24 || off >= cmdsize) macho_die("bad dylib name offset");
	for (uint32_t i = 0; off + i < cmdsize; i++) {
		if (i >= MACHO_NAME_MAX) macho_die("dylib name too long");
		dst[i] = (char)cmd[off + i];
		if (!dst[i]) return;
	}
	macho_die("unterminated dylib name");
}

/* Reads a segment command of either width into the 64-bit layout; false if the command is too short. */
static int read_seg(const uint8_t *p, uint32_t cmdsize, int wide, struct seg64 *s)
{
	if (cmdsize < (wide ? 72u : 56u)) return 0;
	s->cmd = f32(p); s->cmdsize = cmdsize;
	copy(s->segname, p + 8, 16);
	if (wide) {
		s->vmaddr = f64(p + 24); s->vmsize = f64(p + 32); s->fileoff = f64(p + 40); s->filesize = f64(p + 48);
		s->maxprot = f32(p + 56); s->initprot = f32(p + 60); s->nsects = f32(p + 64); s->flags = f32(p + 68);
	} else {
		s->vmaddr = f32(p + 24); s->vmsize = f32(p + 28); s->fileoff = f32(p + 32); s->filesize = f32(p + 36);
		s->maxprot = f32(p + 40); s->initprot = f32(p + 44); s->nsects = f32(p + 48); s->flags = f32(p + 52);
	}
	return 1;
}

/* Slide for PIE executables, dylibs and dylinkers (0 for fixed images): lowest segment at the next free
 * upper-half address. A malformed command list is left for the main pass to reject. */
static uint64_t pick_slide(const struct macho_arch *arch, const struct mh64 *mh, const uint8_t *p, const uint8_t *end)
{
	if (!(mh->filetype == MH_DYLIB || mh->filetype == MH_DYLINKER || (mh->filetype == MH_EXECUTE && (mh->flags & MH_PIE)))) return 0;
	uint64_t lo = ~0ull, hi = 0;
	for (uint32_t i = 0; i < mh->ncmds && (uint64_t)(end - p) >= sizeof(struct lc); i++) {
		struct lc c;
		c.cmd = f32(p); c.cmdsize = f32(p + 4);
		if (c.cmdsize < sizeof(c) || c.cmdsize > (uint64_t)(end - p)) break;
		struct seg64 s;
		if (c.cmd == (arch->magic == MH_MAGIC_64 ? LC_SEGMENT_64 : LC_SEGMENT) && read_seg(p, c.cmdsize, arch->magic == MH_MAGIC_64, &s)) {
			if (!(s.initprot == 0 && s.filesize == 0) && s.vmaddr + s.vmsize >= s.vmaddr) {
				if (s.vmaddr < lo) lo = s.vmaddr;
				if (s.vmaddr + s.vmsize > hi) hi = s.vmaddr + s.vmsize;
			}
		}
		p += c.cmdsize;
	}
	if (lo == ~0ull) return 0;
	lo &= ~(arch->page - 1);
	uint64_t span = (hi - lo + 0x3fffffffull) & ~0x3fffffffull; /* 1 GiB steps */
	if (!reloc_next) reloc_next = (arch->guest_lo + (arch->guest_hi - arch->guest_lo) / 2) & ~0x3fffffffull;
	if (span == 0 || span > arch->guest_hi - reloc_next) macho_die("segment outside guest window");
	uint64_t slide = reloc_next - lo;
	reloc_next += span;
	return slide;
}

const uint8_t *macho_file_ptr(const struct macho_image *img, uint64_t off, uint64_t size)
{
	for (int i = 0; i < img->nsegs; i++) {
		const struct macho_seg *s = &img->segs[i];
		if (s->mapped && off >= s->fileoff && off - s->fileoff <= s->filesize && size <= s->filesize - (off - s->fileoff))
			return (const uint8_t *)(img->host_base + s->vmaddr + (off - s->fileoff));
	}
	return 0;
}

/* Claim [lo,hi) in the guest window. Host rows reserve it with PROT_NONE without MAP_FIXED, so an
 * existing mapping is never replaced; guest rows own the window through gmem and only record it. */
static void claim_range(const struct macho_arch *arch, uint64_t lo, uint64_t hi)
{
	if (lo < arch->guest_lo || hi > arch->guest_hi || hi <= lo) macho_die("segment outside guest window");
	for (int i = 0; i < nranges; i++)
		if (lo < range_hi[i] && hi > range_lo[i]) macho_die("segment overlaps another mapped segment");
	if (nranges == MAX_RANGES) macho_die("too many segments");
	if (!arch->guest_mem) {
		long r = sys_mmap((void *)lo, hi - lo, 0, MAP_PRIVATE | MAP_ANON, -1, 0);
		if (is_err(r)) die_errno("reserve failed", r);
		if ((uint64_t)r != lo) { sys_munmap((void *)r, hi - lo); macho_die("guest address already in use"); }
	}
	range_lo[nranges] = lo; range_hi[nranges] = hi; nranges++;
}

/* A universal file is recognised by its first 4 bytes: 0xcafebabe (32-bit rows) or 0xcafebabf
 * (64-bit rows), stored big-endian; the byte-swapped forms mean little-endian tables. */
static int fat_kind(const uint8_t *p, int *big, int *wide)
{
	switch (rd32(p, 1)) {
	case 0xcafebabeu: *big = 1; *wide = 0; return 1;
	case 0xbebafecau: *big = 0; *wide = 0; return 1;
	case 0xcafebabfu: *big = 1; *wide = 1; return 1;
	case 0xbfbafecau: *big = 0; *wide = 1; return 1;
	}
	return 0;
}

/* Finds the image for `arch` inside the file: the whole file when thin, else the first fat row for
 * our cputype, which must be well formed (stricter than fat_slice.c, which skips bad rows). */
static void find_slice(const struct macho_arch *arch, const uint8_t *hdr, long got, uint64_t file_size,
		uint64_t *off, uint64_t *size)
{
	int big, wide;
	*off = 0; *size = file_size;
	if (got < 4 || !fat_kind(hdr, &big, &wide)) return;
	if (got < 8) macho_die("bad fat header");
	uint32_t count = rd32(hdr + 4, big);
	uint64_t width = wide ? 32 : 20, table_end = 8 + (uint64_t)count * width;
	if (count == 0 || count > MAX_FAT_ARCHES || table_end > file_size || table_end > (uint64_t)got)
		macho_die("bad fat header");
	for (uint32_t i = 0; i < count; i++) {
		const uint8_t *row = hdr + 8 + (size_t)i * width;
		if (rd32(row, big) != arch->cputype) continue;
		uint64_t o = wide ? rd64(row + 8, big) : rd32(row + 8, big);
		uint64_t s = wide ? rd64(row + 16, big) : rd32(row + 12, big);
		if (s == 0) macho_die("fat slice empty");
		if (o < table_end) macho_die("fat slice offset inside table");
		if (o > file_size) macho_die("fat slice offset beyond end of file");
		if (s > file_size - o) macho_die("fat slice size beyond end of file");
		if (o & (arch->page - 1)) macho_die("unaligned fat slice");
		*off = o; *size = s;
		return;
	}
	macho_die("no matching fat slice");
}

/* Guest rows: file bytes through gmem (private copy), the zero tail of the last file page cleared, then
 * bss. PROT_EXEC is dropped: the engine reads guest code as data and never runs it on the host. */
static void map_guest_segment(uint64_t base, const struct seg64 *s, uint64_t vmaddr, uint64_t vm_end, uint64_t slice_off,
		long fd, uint64_t page, int prot)
{
	unsigned hp = ((unsigned)prot & ~(unsigned)PROT_EXEC) | (prot & PROT_EXEC ? GMEM_PROT_READ : 0); /* the JIT reads code */
	uint64_t file_end = vmaddr + ((s->filesize + page - 1) & ~(page - 1));
	if (s->filesize) {
		int tail = s->filesize & (page - 1); /* the rest of the last file page is bss or beyond vmsize: zero it */
		long r = gmem_map(base + vmaddr, file_end - vmaddr, hp | (tail ? GMEM_PROT_WRITE : 0), GMEM_MAP_PRIVATE, fd,
			(long)(slice_off + s->fileoff));
		if (r < 0) die_errno("guest segment mmap failed", r);
		if (tail) {
			uint8_t *z = (uint8_t *)(base + vmaddr + s->filesize);
			for (uint64_t k = 0, zn = page - (s->filesize & (page - 1)); k < zn; k++) z[k] = 0;
			if (!(hp & GMEM_PROT_WRITE) && gmem_protect(base + vmaddr, file_end - vmaddr, hp) < 0) macho_die("mprotect failed");
		}
	}
	if (vm_end > file_end) {
		long r = gmem_map(base + file_end, vm_end - file_end, hp, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
		if (r < 0) die_errno("guest bss mmap failed", r);
	}
}

void macho_map_image(const char *path, struct macho_image *img)
{
	macho_map_image_as(macho_arch_host, 0, path, img);
}

void macho_map_image_as(const struct macho_arch *arch, uint64_t host_base, const char *path, struct macho_image *img)
{
	const uint64_t PAGE = arch->page;
	const int wide = arch->magic == MH_MAGIC_64;
	const uint32_t hsize = wide ? 32 : 28;
	if (used_arch && used_arch != arch) macho_die("one process maps one architecture only");
	if (!arch->guest_mem && host_base) macho_die("host rows map at their own addresses");
	used_arch = arch;
	g_be = arch->big_endian;
	long fd = sys_open(path, 0 /* O_RDONLY */);
	if (is_err(fd)) macho_die("open failed");
	long fsize = sys_lseek(fd, 0, 2 /* SEEK_END */);
	if (is_err(fsize)) macho_die("lseek failed");
	static uint8_t hdr[HDR_BUF] __attribute__((aligned(16)));
	long got = sys_pread(fd, hdr, sizeof(hdr), 0);
	if (is_err(got) || got < (long)hsize) macho_die("short read");

	uint64_t base, isize; /* the image is [base, base+isize) of the file; fileoffs are relative to base */
	find_slice(arch, hdr, got, (uint64_t)fsize, &base, &isize);
	if (base) {
		got = sys_pread(fd, hdr, sizeof(hdr), (long)base);
		if (is_err(got) || got < (long)hsize) macho_die("short read");
	}
	if ((uint64_t)got > isize) got = (long)isize;
	if (got < (long)hsize) macho_die("short read");
	struct mh64 mh = {0};
	mh.magic = f32(hdr); mh.cputype = f32(hdr + 4); mh.filetype = f32(hdr + 12);
	mh.ncmds = f32(hdr + 16); mh.sizeofcmds = f32(hdr + 20); mh.flags = f32(hdr + 24);
	if (mh.magic != arch->magic || mh.cputype != arch->cputype) macho_die("not a Mach-O for this architecture");
	if (mh.sizeofcmds > (uint64_t)got - hsize) macho_die("load commands exceed header buffer");

	uint8_t *p = hdr + hsize, *end = p + mh.sizeofcmds;
	uint64_t entry = 0, main_off = 0;
	int have_main = 0;
	for (size_t i = 0; i < sizeof(*img); i++) ((char *)img)[i] = 0;
	img->host_base = host_base;
	img->arch = arch;
	img->slide = pick_slide(arch, &mh, p, end);
	uint64_t exec_lo[MAX_RANGES], exec_hi[MAX_RANGES];
	int nexec = 0;
	for (uint32_t i = 0; i < mh.ncmds; i++) {
		if ((uint64_t)(end - p) < sizeof(struct lc)) macho_die("truncated load command");
		struct lc c;
		c.cmd = f32(p); c.cmdsize = f32(p + 4);
		if (c.cmdsize < sizeof(c) || c.cmdsize > (uint64_t)(end - p)) macho_die("bad cmdsize");
		if (c.cmd == (wide ? LC_SEGMENT_64 : LC_SEGMENT)) {
			struct seg64 s;
			if (!read_seg(p, c.cmdsize, wide, &s)) macho_die("short segment command");
			if (img->nsegs == MACHO_MAX_SEGS) macho_die("too many segments in one image");
			struct macho_seg *rec = &img->segs[img->nsegs++];
			copy(rec->name, s.segname, sizeof(rec->name));
			rec->fileoff = s.fileoff; rec->filesize = s.filesize; rec->vmsize = s.vmsize;
			rec->prot = s.initprot & 7; rec->flags = s.flags; rec->vmaddr = s.vmaddr + img->slide;
			if (s.initprot == 0 && s.filesize == 0) { p += c.cmdsize; continue; } /* __PAGEZERO */
			rec->mapped = 1;
			if ((s.vmaddr | s.fileoff) & (PAGE - 1)) macho_die("unaligned segment");
			if (s.filesize > s.vmsize || s.vmsize == 0) macho_die("bad segment sizes");
			if (s.vmaddr + s.vmsize < s.vmaddr || s.fileoff + s.filesize < s.fileoff) macho_die("segment overflow");
			if (s.fileoff + s.filesize > isize) macho_die("segment beyond end of image");
			s.vmaddr += img->slide;
			int prot = (int)(s.initprot & 7);
			if ((prot & PROT_WRITE) && (prot & PROT_EXEC)) macho_die("writable+executable segment refused");
			uint64_t vm_end = (s.vmaddr + s.vmsize + PAGE - 1) & ~(PAGE - 1);
			claim_range(arch, s.vmaddr, vm_end);
			uint64_t file_pages_end = s.vmaddr + ((s.filesize + PAGE - 1) & ~(PAGE - 1));
			if (arch->guest_mem) {
				map_guest_segment(host_base, &s, s.vmaddr, vm_end, base, fd, PAGE, prot);
			} else if (s.filesize) {
				/* QUIRK: a file mmap that asks for PROT_EXEC directly fails with EPERM, while the same
				 * map without PROT_EXEC followed by mprotect(PROT_EXEC) succeeds. Not documented.
				 * Evidence: black-box probe, macOS 26.1 arm64 (tier 2), independent of file signature.
				 * Test: quirk_exec_mmap in run.sh. */
				long len = (long)(file_pages_end - s.vmaddr);
				int tail = s.filesize & (PAGE - 1);
				long r = sys_mmap((void *)s.vmaddr, len, (prot | (tail ? PROT_WRITE : 0)) & ~PROT_EXEC,
					MAP_PRIVATE | MAP_FIXED, fd, (long)(base + s.fileoff));
				if (is_err(r)) die_errno("mmap file segment failed", r);
				/* bytes of the last file page past filesize must read as zero (bss), even in read-only segments */
				if (tail) {
					char *z = (char *)(s.vmaddr + s.filesize);
					for (uint64_t k = 0, zn = PAGE - (s.filesize & (PAGE - 1)); k < zn; k++) z[k] = 0;
				}
				if (((prot & PROT_EXEC) || (tail && !(prot & PROT_WRITE))) && is_err(sys_mprotect((void *)s.vmaddr, len, prot)))
					macho_die("mprotect failed");
			}
			if (!arch->guest_mem && vm_end > file_pages_end) {
				long r = sys_mmap((void *)file_pages_end, (long)(vm_end - file_pages_end), prot,
					MAP_PRIVATE | MAP_FIXED | MAP_ANON, -1, 0);
				if (is_err(r)) die_errno("mmap bss failed", r);
			}
			if (prot & PROT_EXEC) { exec_lo[nexec] = s.vmaddr; exec_hi[nexec] = vm_end; nexec++; }
		} else if (c.cmd == LC_DYLD_INFO || c.cmd == LC_DYLD_INFO_ONLY) {
			if (c.cmdsize < 48) macho_die("short LC_DYLD_INFO");
			img->rebase_off = f32(p + 8); img->rebase_size = f32(p + 12);
			img->bind_off = f32(p + 16); img->bind_size = f32(p + 20);
			img->weak_bind_size = f32(p + 28); img->lazy_bind_size = f32(p + 36);
		} else if (c.cmd == LC_SYMTAB) {
			if (c.cmdsize < 24) macho_die("short LC_SYMTAB");
			img->symoff = f32(p + 8); img->nsyms = f32(p + 12);
			img->stroff = f32(p + 16); img->strsize = f32(p + 20);
		} else if (c.cmd == LC_DYSYMTAB) {
			if (c.cmdsize < 80) macho_die("short LC_DYSYMTAB");
			img->iextdefsym = f32(p + 16); img->nextdefsym = f32(p + 20);
		} else if (c.cmd == LC_ID_DYLIB) {
			copy_name(img->id, p, c.cmdsize);
		} else if (c.cmd == LC_LOAD_DYLIB || c.cmd == LC_LOAD_WEAK_DYLIB || c.cmd == LC_REEXPORT_DYLIB ||
			   c.cmd == LC_LAZY_LOAD_DYLIB || c.cmd == LC_LOAD_UPWARD_DYLIB) {
			/* every kind of dylib dependency takes a bind ordinal */
			if (img->ndeps == MACHO_MAX_DEPS) macho_die("too many dylib dependencies");
			copy_name(img->deps[img->ndeps++], p, c.cmdsize);
		} else if (c.cmd == LC_DYLD_CHAINED_FIXUPS) {
			img->chained_fixups = 1;
		} else if (c.cmd == LC_MAIN) {
			if (c.cmdsize < 24) macho_die("short LC_MAIN");
			main_off = f64(p + 8); have_main = 1;
		} else if (c.cmd == LC_UNIXTHREAD) {
			if (c.cmdsize < 16 + 4 * arch->thread_count || f32(p + 8) != arch->thread_flavor ||
			    f32(p + 12) != arch->thread_count)
				macho_die("bad LC_UNIXTHREAD");
			entry = (wide ? f64(p + 16 + 8 * arch->pc_index) : f32(p + 16 + 4 * arch->pc_index)) + img->slide;
		}
		p += c.cmdsize;
	}
	sys_close(fd);
	if (have_main) { /* entry offset is from the image start: the file-backed segment at file offset 0 */
		for (int i = 0; i < img->nsegs; i++)
			if (img->segs[i].mapped && img->segs[i].fileoff == 0 && img->segs[i].filesize) { entry = img->segs[i].vmaddr + main_off; break; }
	}
	img->entry = entry;
	if (mh.filetype == MH_DYLIB) return; /* libraries have no entry point */
	int entry_exec = 0;
	for (int i = 0; i < nexec; i++) if (entry >= exec_lo[i] && entry < exec_hi[i]) entry_exec = 1;
	if (!entry || !entry_exec) macho_die("entry not inside an executable segment");
}

uint64_t macho_map_file(const char *path)
{
	static struct macho_image img;
	macho_map_image(path, &img);
	return img.entry;
}
