// LaunchServices re-exports NSUserActivity from Foundation, so images linked against CoreServices bind the class
// there: the export trie of each slice holds a re-export entry for the class symbol (_OBJC_CLASS_$_NSUserActivity,
// or .objc_class_name_NSUserActivity in the 32-bit Objective-C ABI).
#include <fcntl.h>
#include <mach-o/loader.h>
#include <mach-o/fat.h>
#include <mach-o/nlist.h>
#include <libkern/OSByteOrder.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#if defined(__i386__)
#define CPU_TYPE_CURRENT CPU_TYPE_I386
#define SYMBOL ".objc_class_name_NSUserActivity"
#else
#define CPU_TYPE_CURRENT CPU_TYPE_X86_64
#define SYMBOL "_OBJC_CLASS_$_NSUserActivity"
#endif
#define LS "/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/LaunchServices.framework/Versions/A/LaunchServices"

static uint64_t uleb(const uint8_t **p, const uint8_t *end)
{
	uint64_t r = 0; int shift = 0;
	while (*p < end) { uint8_t b = *(*p)++; r |= (uint64_t) (b & 0x7f) << shift; if (!(b & 0x80)) break; shift += 7; }
	return r;
}

// returns the flags of the terminal entry for `symbol`, or -1
static long trie_flags(const uint8_t *trie, size_t size, const char *symbol)
{
	const uint8_t *end = trie + size, *node = trie;
	const char *rest = symbol;
	for (;;) {
		const uint8_t *p = node;
		uint64_t terminal = uleb(&p, end);
		if (*rest == '\0')
			return terminal ? (long) uleb(&p, end) : -1;
		p += terminal;
		if (p >= end) return -1;
		unsigned children = *p++;
		const uint8_t *next = NULL;
		for (unsigned i = 0; i < children && p < end; i++) {
			const char *edge = (const char *) p;
			size_t len = strlen(edge);
			p += len + 1;
			uint64_t offset = uleb(&p, end);
			if (strncmp(rest, edge, len) == 0) { next = trie + offset; rest += len; break; }
		}
		if (!next) return -1;
		node = next;
	}
}

static int check(void)
{
	int fd = open(LS, O_RDONLY);
	struct stat st;
	if (fd < 0 || fstat(fd, &st) != 0) { printf("FAIL: cannot open LaunchServices\n"); return 1; }
	const uint8_t *base = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
	if (base == MAP_FAILED) { printf("FAIL: mmap\n"); return 1; }
	const uint8_t *image = base;
	if (OSSwapBigToHostInt32(*(const uint32_t *) base) == FAT_MAGIC) {
		const struct fat_header *fh = (const struct fat_header *) base;
		const struct fat_arch *fa = (const struct fat_arch *) (fh + 1);
		image = NULL;
		for (uint32_t i = 0; i < OSSwapBigToHostInt32(fh->nfat_arch); i++)
			if (OSSwapBigToHostInt32(fa[i].cputype) == CPU_TYPE_CURRENT) image = base + OSSwapBigToHostInt32(fa[i].offset);
		if (!image) { printf("FAIL: no i386 slice\n"); return 1; }
	}
	const struct mach_header *mh = (const struct mach_header *) image;
	const uint8_t *lc = image + (mh->magic == MH_MAGIC_64 ? sizeof(struct mach_header_64) : sizeof(struct mach_header));
	for (uint32_t i = 0; i < mh->ncmds; i++, lc += ((const struct load_command *) lc)->cmdsize) {
		uint32_t cmd = ((const struct load_command *) lc)->cmd;
		if (cmd == LC_DYLD_INFO || cmd == LC_DYLD_INFO_ONLY || cmd == LC_DYLD_EXPORTS_TRIE) {
			uint32_t off, size;
			if (cmd == LC_DYLD_EXPORTS_TRIE) { off = ((const struct linkedit_data_command *) lc)->dataoff; size = ((const struct linkedit_data_command *) lc)->datasize; }
			else { off = ((const struct dyld_info_command *) lc)->export_off; size = ((const struct dyld_info_command *) lc)->export_size; }
			long flags = trie_flags(image + off, size, SYMBOL);
			if (flags < 0) { printf("FAIL: %s is not exported by LaunchServices\n", SYMBOL); return 1; }
			if (!(flags & EXPORT_SYMBOL_FLAGS_REEXPORT)) { printf("FAIL: it is exported but not as a re-export (flags %lx)\n", flags); return 1; }
			printf("PASS\n");
			return 0;
		}
	}
	printf("FAIL: no export information\n");
	return 1;
}

int main(void)
{
	return check();
}
