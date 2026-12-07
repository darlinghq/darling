// libgcc_s.1.dylib re-exports the unwinder (libunwind), as the system's libgcc_s does: images linked for old systems
// import _Unwind_* from it. Checked on the image's load commands: each slice has an LC_REEXPORT_DYLIB for libunwind.
#include <mach-o/loader.h>
#include <mach-o/fat.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <libkern/OSByteOrder.h>
#include <unistd.h>

static int slice_reexports(const unsigned char *base, size_t len, const char *what)
{
	uint32_t magic = *(const uint32_t *) base;
	uint32_t ncmds, off;
	if (magic == MH_MAGIC_64) { ncmds = ((const struct mach_header_64 *) base)->ncmds; off = sizeof(struct mach_header_64); }
	else if (magic == MH_MAGIC) { ncmds = ((const struct mach_header *) base)->ncmds; off = sizeof(struct mach_header); }
	else { printf("FAIL: %s: unexpected magic %x\n", what, magic); return 0; }
	for (uint32_t i = 0; i < ncmds && off + sizeof(struct load_command) <= len; i++) {
		const struct load_command *lc = (const struct load_command *) (base + off);
		if (lc->cmd == LC_REEXPORT_DYLIB) {
			const struct dylib_command *dc = (const struct dylib_command *) lc;
			const char *name = (const char *) lc + dc->dylib.name.offset;
			size_t n = strlen(name);
			if (n >= 16 && strcmp(name + n - 16, "/libunwind.dylib") == 0)
				return 1;
		}
		off += lc->cmdsize;
	}
	printf("FAIL: %s: no LC_REEXPORT_DYLIB for libunwind\n", what);
	return 0;
}

int main(void)
{
	int fd = open("/usr/lib/libgcc_s.1.dylib", O_RDONLY);
	struct stat st;
	if (fd < 0 || fstat(fd, &st) != 0) { printf("FAIL: cannot open libgcc_s\n"); return 1; }
	const unsigned char *base = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
	if (base == MAP_FAILED) { printf("FAIL: mmap\n"); return 1; }
	int ok = 1;
	if (OSSwapBigToHostInt32(*(const uint32_t *) base) == FAT_MAGIC) {
		const struct fat_header *fh = (const struct fat_header *) base;
		const struct fat_arch *fa = (const struct fat_arch *) (fh + 1);
		uint32_t n = OSSwapBigToHostInt32(fh->nfat_arch);
		for (uint32_t i = 0; i < n; i++)
			ok &= slice_reexports(base + OSSwapBigToHostInt32(fa[i].offset), OSSwapBigToHostInt32(fa[i].size), "fat slice");
	} else {
		ok = slice_reexports(base, st.st_size, "thin image");
	}
	if (ok) printf("PASS\n");
	return !ok;
}
