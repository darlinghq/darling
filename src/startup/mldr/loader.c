#include <stdint.h>
#if __has_include(<mach-o/loader.h>)
#include <mach-o/loader.h>
#endif
#if __has_include(<mach-o/fat.h>)
#include <mach-o/fat.h>
#endif
#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>
#include <stdbool.h>
#include <sys/mman.h>
#include <errno.h>
#include <string.h>

#include "enrolled_bootstrap.h"
#include "loader.h"
#include "exec_policy.h"
#if defined(GEN_64BIT) && DARLING_EMU_GUEST_ARM64
#include "emu/arm64/emu_arm64.h"
#endif

// Keyed on GEN_64BIT, not __aarch64__. mldr.c includes this file twice, once per word
// size, and __aarch64__ is true in both passes, so a definition guarded only by the
// architecture is emitted twice and the second one is a redefinition error.
#if defined(GEN_64BIT)
#define MLDR_X86_THREAD_STATE64 4
struct mldr_x86_thread_state64 {
	uint64_t rax, rbx, rcx, rdx, rdi, rsi, rbp, rsp;
	uint64_t r8, r9, r10, r11, r12, r13, r14, r15;
	uint64_t rip, rflags;
	uint64_t cs, fs, gs;
};
#define MLDR_X86_THREAD_STATE64_COUNT (sizeof(struct mldr_x86_thread_state64) / sizeof(uint32_t))
#if defined(__aarch64__) || DARLING_EMU_GUEST_ARM64
#define MLDR_ARM_THREAD_STATE64 6
struct mldr_arm_thread_state64 {
	uint64_t x[29];
	uint64_t fp;
	uint64_t lr;
	uint64_t sp;
	uint64_t pc;
	uint32_t cpsr;
};
#define MLDR_ARM_THREAD_STATE64_COUNT (sizeof(struct mldr_arm_thread_state64) / sizeof(uint32_t))
#endif
#endif

// mldr.c includes this file once per word size, so the helper is defined once per translation unit.
#ifndef MLDR_LEGACY_PLATFORM_DEFINED
#define MLDR_LEGACY_PLATFORM_DEFINED
static uint32_t mldr_legacy_platform(uint32_t command, cpu_type_t cpu)
{
	const bool intel = cpu == CPU_TYPE_X86 || cpu == CPU_TYPE_X86_64;
	switch (command) {
		case LC_VERSION_MIN_MACOSX:
			return PLATFORM_MACOS;
		case LC_VERSION_MIN_IPHONEOS:
			return intel ? PLATFORM_IOSSIMULATOR : PLATFORM_IOS;
		case LC_VERSION_MIN_TVOS:
			return intel ? PLATFORM_TVOSSIMULATOR : PLATFORM_TVOS;
		case LC_VERSION_MIN_WATCHOS:
			return intel ? PLATFORM_WATCHOSSIMULATOR : PLATFORM_WATCHOS;
		default:
			return 0;
	}
}
#endif

static int native_prot(int prot);
static void load(const char* path, cpu_type_t cpu, bool expect_dylinker, char** argv, struct load_results* lr);
static void setup_space(struct load_results* lr, bool is_64_bit);
static void* compatible_mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset);

// What the loader maps for the image. An emulated 32-bit image (i386, PowerPC) is guest memory: its addresses must lie below
// 4 GiB and are the allocator's to hand out (and to know), which a 64-bit host's mmap(NULL) does not do.
// Everything else uses the host's calls as before.
#if defined(GEN_32BIT) && DARLING_EMU_GUEST32
#include "emu/emu_guest_alloc32.h"
#include "macho_swap.h"
#define LOADER_MMAP(...) emu_guest32_host_mmap(__VA_ARGS__)
#define LOADER_MUNMAP(...) emu_guest32_host_munmap(__VA_ARGS__)

#include <sys/stat.h>

// Checks of a 32-bit guest image that the guest-memory pass makes before it maps anything, so that a malformed file fails with a
// message instead of a fault in the loader: the load commands lie within the file, every command fits in the
// commands' size, a segment command is complete, and no segment reaches past 4 GiB or past the end of the file.
// Returns the size of the file from the start of the Mach-O slice.
static uint64_t mldr_check_extent32(int fd, off_t slice_offset, uint32_t sizeofcmds)
{
	struct stat st;
	if (fstat(fd, &st) != 0 || st.st_size < slice_offset ||
	    (uint64_t)(st.st_size - slice_offset) < sizeof(struct mach_header) + (uint64_t)sizeofcmds)
	{
		fprintf(stderr, "The load commands of the Mach-O image run past the end of the file.\n");
		exit(1);
	}
	return (uint64_t)(st.st_size - slice_offset);
}

static void mldr_check_commands32(const uint8_t* cmds, uint32_t ncmds, uint32_t sizeofcmds, uint64_t slice_size)
{
	uint64_t p = 0;
	for (uint32_t i = 0; i < ncmds; i++)
	{
		const struct load_command* lc = (const struct load_command*)&cmds[p];
		if (p + sizeof(*lc) > sizeofcmds || lc->cmdsize < sizeof(*lc) || (lc->cmdsize & 3) != 0 ||
		    p + lc->cmdsize > sizeofcmds)
		{
			fprintf(stderr, "Load command %u of the Mach-O image is malformed.\n", i);
			exit(1);
		}
		// the commands the loader reads fields of without a size check of its own
		if ((lc->cmd == LC_LOAD_DYLINKER && lc->cmdsize < sizeof(struct dylinker_command)) ||
		    (lc->cmd == LC_UUID && lc->cmdsize < sizeof(struct uuid_command)))
		{
			fprintf(stderr, "Load command %u of the Mach-O image is truncated.\n", i);
			exit(1);
		}
		if (lc->cmd == LC_LOAD_DYLINKER && (((const struct dylinker_command*)lc)->name.offset < sizeof(struct dylinker_command) ||
		    ((const struct dylinker_command*)lc)->name.offset > lc->cmdsize))
		{
			fprintf(stderr, "The dynamic linker name of the Mach-O image is not inside its command.\n");
			exit(1);
		}
		if (lc->cmd == LC_SEGMENT)
		{
			const struct segment_command* seg = (const struct segment_command*)lc;
			if (lc->cmdsize < sizeof(*seg))
			{
				fprintf(stderr, "Segment command %u of the Mach-O image is truncated.\n", i);
				exit(1);
			}
			if ((uint64_t)seg->vmaddr + seg->vmsize > EMU_GUEST32_TOP)
			{
				fprintf(stderr, "Segment %.16s of the Mach-O image reaches past 4 GiB.\n", seg->segname);
				exit(1);
			}
			if ((uint64_t)seg->fileoff + seg->filesize > slice_size)
			{
				fprintf(stderr, "The file part of segment %.16s of the Mach-O image is past the end of the file.\n",
					seg->segname);
				exit(1);
			}
		}
		p += lc->cmdsize;
	}
}
#else
#define LOADER_MMAP(...) compatible_mmap(__VA_ARGS__)
#define LOADER_MUNMAP(...) munmap(__VA_ARGS__)
#endif

#ifndef PAGE_ROUNDUP
#	define PAGE_ROUNDUP(x) (((x) + (PAGE_SIZE - 1)) & ~(PAGE_SIZE - 1))
#endif

#ifndef MLDR_PAGE_SIZE_HELPERS_DEFINED
#define MLDR_PAGE_SIZE_HELPERS_DEFINED

/*
 * Dynamic page size helper for Mach-O loading.
 *
 * On Apple Silicon (and any aarch64 macOS target) the standard ABI uses 16 KB
 * segment alignment. When running under a Linux kernel with 4 KB pages, using a
 * plain 4 KB host page size would leave gaps between adjacent Mach-O segments
 * unmapped (the file-backed mmap of segment N ends at filesize rounded to 4 KB,
 * but segment N+1 starts at vmaddr rounded to 16 KB — leaving 12 KB unmapped,
 * triggering an immediate SIGSEGV on any access).
 *
 * Conversely, on host kernels configured with 64 KB pages (e.g. some RHEL or
 * Asahi Linux kernels), the host page size is larger than 16 KB.
 *
 * We dynamically query the host kernel page size at runtime via
 * sysconf(_SC_PAGESIZE) and use max(host_page_size, abi_page_size) so that
 * the alignment is never smaller than either the kernel requires or the Mach-O
 * ABI expects.
 */
static inline size_t mldr_get_host_page_size(void) {
	static size_t hps = 0;
	size_t cached = __atomic_load_n(&hps, __ATOMIC_RELAXED);
	if (__builtin_expect(!cached, 0)) {
		long ps = sysconf(_SC_PAGESIZE);
		cached = (ps > 0) ? (size_t)ps : (size_t)PAGE_SIZE;
		__atomic_store_n(&hps, cached, __ATOMIC_RELAXED);
	}
	return cached;
}

static inline size_t mldr_get_macho_page_size(uint32_t cputype) {
	size_t host_ps = mldr_get_host_page_size();
	/* Standard macOS ARM64 Mach-O segment alignment is 16 KB.
	 * If the host kernel has larger pages (e.g. 64 KB), host_ps takes precedence. */
	size_t abi_ps = (cputype == CPU_TYPE_ARM64) ? 0x4000UL : host_ps;
	return (host_ps > abi_ps) ? host_ps : abi_ps;
}

static inline size_t mldr_page_roundup(size_t val, size_t ps) {
	return (val + ps - 1) & ~(ps - 1);
}

#endif /* MLDR_PAGE_SIZE_HELPERS_DEFINED */

#ifndef MLDR_SEGMENT_INFO_DEFINED
#define MLDR_SEGMENT_INFO_DEFINED

struct mldr_segment_info {
	char segname[16];
	uintptr_t seg_addr;
	uintptr_t seg_end;
	uintptr_t map_start;
	uintptr_t map_end;
	size_t filesize;
	size_t vmsize;
	int useprot;
	bool subpage_fallback;
};

static inline int mldr_page_union_prot(uintptr_t pg, size_t host_ps, const struct mldr_segment_info* segs, size_t num_segs) {
	int union_prot = 0;
	for (size_t j = 0; j < num_segs; j++) {
		uintptr_t int_start = segs[j].seg_addr > pg ? segs[j].seg_addr : pg;
		uintptr_t int_end = segs[j].seg_end < (pg + host_ps) ? segs[j].seg_end : (pg + host_ps);
		if (int_start < int_end) {
			union_prot |= segs[j].useprot;
		}
	}
	return union_prot;
}

#endif /* MLDR_SEGMENT_INFO_DEFINED */

#ifndef MLDR_MMAP_MIN_ADDR_HINT_DEFINED
#define MLDR_MMAP_MIN_ADDR_HINT_DEFINED

/*
 * A mapping at a fixed address fails with EPERM when the address is below the
 * kernel's vm.mmap_min_addr. Executables that are not position independent,
 * common among old i386 applications, are linked to load at 0x1000. Say what
 * is wrong and how to allow it, instead of only reporting EPERM.
 */
static void mldr_explain_mmap_failure(int err, uintptr_t addr)
{
	unsigned long min_addr;
	FILE* f;

	if (err != EPERM)
		return;

	f = fopen("/proc/sys/vm/mmap_min_addr", "r");
	if (f == NULL)
		return;
	if (fscanf(f, "%lu", &min_addr) != 1)
		min_addr = 0;
	fclose(f);

	if (addr >= min_addr)
		return;

	fprintf(stderr,
		"This executable is not position independent and must be loaded at %#lx,\n"
		"below the lowest address Linux allows to be mapped (vm.mmap_min_addr = %lu).\n"
		"To allow it, run: sudo sysctl -w vm.mmap_min_addr=%lu\n"
		"See https://docs.darlinghq.org/common-issues.html#cannot-mmap-segment-__text-at-0x1000-operation-not-permitted\n",
		(unsigned long) addr, min_addr, (unsigned long) addr);
}

#endif /* MLDR_MMAP_MIN_ADDR_HINT_DEFINED */

#if defined(GEN_64BIT) && defined(__aarch64__) && !defined(MLDR_TSD_REWRITE_DEFINED)
#define MLDR_TSD_REWRITE_DEFINED

#include "tsd_rewrite.h"

uintptr_t __darling_arm64_tsd_slot_offset(void);
bool __darling_arm64_rseq_cpu_offset(intptr_t* offset);

struct mldr_hit_collector
{
	struct mldr_thread_reg_hit stack_hits[64];
	struct mldr_thread_reg_hit* hits;
	size_t count;
	size_t cap;
	bool heap;
	bool overflow;
};

static bool mldr_collect_hit(size_t index, uint8_t kind, uint32_t reg, void* ctx)
{
	struct mldr_hit_collector* c = (struct mldr_hit_collector*) ctx;
	if (c->count == c->cap)
	{
		if (c->cap > SIZE_MAX / 2)
		{
			c->overflow = true;
			return false;
		}
		size_t new_cap = c->cap * 2;
		if (new_cap > SIZE_MAX / sizeof(struct mldr_thread_reg_hit))
		{
			c->overflow = true;
			return false;
		}
		size_t bytes = new_cap * sizeof(struct mldr_thread_reg_hit);
		struct mldr_thread_reg_hit* grown;
		if (c->heap)
			grown = (struct mldr_thread_reg_hit*) realloc(c->hits, bytes);
		else
		{
			grown = (struct mldr_thread_reg_hit*) malloc(bytes);
			if (grown != NULL)
				memcpy(grown, c->hits, c->count * sizeof(struct mldr_thread_reg_hit));
		}
		if (grown == NULL)
		{
			c->overflow = true;
			return false;
		}
		c->hits = grown;
		c->cap = new_cap;
		c->heap = true;
	}
	c->hits[c->count].index = index;
	c->hits[c->count].reg = reg;
	c->hits[c->count].kind = kind;
	c->count++;
	return true;
}

static void mldr_rewrite_section_full(uint32_t* insns, size_t count, bool subpage_fallback,
	uintptr_t mapped_end, int useprot, size_t host_ps, const char* segname, const char* sectname,
	bool rewrite_tsd, uintptr_t slot_offset, struct mldr_cpu_number_source cpu_source)
{
	uintptr_t first_page = ((uintptr_t) insns) & ~(host_ps - 1);
	uintptr_t end = mldr_page_roundup(((uintptr_t) insns) + count * sizeof(uint32_t), host_ps);
	if (end > mapped_end)
		end = mapped_end;

	if (!subpage_fallback && mprotect((void*) first_page, end - first_page, PROT_READ | PROT_WRITE) != 0)
	{
		fprintf(stderr, "mldr: cannot make %s,%s writable to rewrite thread register reads at %p: %s\n",
			segname, sectname, (void*) first_page, strerror(errno));
		exit(1);
	}

	if (rewrite_tsd)
		mldr_tsd_rewrite_reads(insns, count, slot_offset);
	mldr_cpu_rewrite_reads(insns, count, cpu_source);

	// Make the new instructions visible to instruction fetch before the
	// pages can execute again.
	__builtin___clear_cache((char*) insns, (char*) (insns + count));

	if (!subpage_fallback && mprotect((void*) first_page, end - first_page, useprot) != 0)
	{
		fprintf(stderr, "mldr: cannot restore the protection of %s,%s at %p: %s\n",
			segname, sectname, (void*) first_page, strerror(errno));
		exit(1);
	}
}

// Changes the Darwin TSD base reads in the instruction sections of one mapped
// segment so that they read the native TLS slot, and the Darwin CPU number
// reads so that they yield the CPU number (see tsd_rewrite.h). Only sections
// the Mach-O marks as holding instructions are scanned, so data words that
// happen to look like a pair are never touched. Scans large file-backed sections
// with pread() in one pass so clean images incur zero __TEXT page faults or
// PTE churn, and mprotects/flushes only the pages that contain matched pairs.
static void mldr_rewrite_tsd_reads(int fd, off_t file_offset, bool subpage_fallback,
	struct segment_command_64* seg, uintptr_t seg_addr, int useprot, size_t host_ps)
{
	const uintptr_t slot_offset = __darling_arm64_tsd_slot_offset();
	const bool rewrite_tsd = mldr_tsd_slot_offset_valid(slot_offset);
	intptr_t rseq_offset = 0;
	const bool rseq_known = __darling_arm64_rseq_cpu_offset(&rseq_offset);
	const struct mldr_cpu_number_source cpu_source = mldr_cpu_number_source_for(rseq_known, rseq_offset);

	// the section headers follow the segment command, inside its cmdsize
	if (seg->cmdsize < sizeof(*seg) || (seg->cmdsize - sizeof(*seg)) / sizeof(struct section_64) < seg->nsects)
		return;

	enum { MLDR_TSD_PREAD_WORDS = 65536 }; // 256 KiB scratch buffer
	uint32_t* read_buf = NULL;
	struct section_64* sect = (struct section_64*) (seg + 1);
	// the file-backed pages of the segment mapping
	const uintptr_t mapped_end = seg_addr + mldr_page_roundup(seg->filesize, host_ps);

	for (uint32_t i = 0; i < seg->nsects; i++, sect++)
	{
		if (!(sect->flags & (S_ATTR_PURE_INSTRUCTIONS | S_ATTR_SOME_INSTRUCTIONS)))
			continue;
		if (sect->addr < seg->vmaddr || sect->addr - seg->vmaddr >= seg->filesize)
			continue;

		uint64_t offset = sect->addr - seg->vmaddr;
		uint64_t size = sect->size;
		if (size > seg->filesize - offset)
			size = seg->filesize - offset;
		// instructions are 4-byte aligned in the file and in memory
		if ((offset & 3) != 0)
			continue;

		uint32_t* insns = (uint32_t*) (seg_addr + offset);
		size_t count = size / sizeof(uint32_t);
		if (count < 2)
			continue;

		struct mldr_hit_collector coll;
		coll.hits = coll.stack_hits;
		coll.count = 0;
		coll.cap = sizeof(coll.stack_hits) / sizeof(coll.stack_hits[0]);
		coll.heap = false;
		coll.overflow = false;

		bool scanned_pread = false;
		if (!subpage_fallback && fd >= 0 && file_offset >= 0 &&
		    size >= MLDR_TSD_PREAD_WORDS * sizeof(uint32_t) &&
		    offset <= (uint64_t) INT64_MAX - (uint64_t) file_offset &&
		    size <= (uint64_t) INT64_MAX - (uint64_t) file_offset - offset)
		{
			if (read_buf == NULL)
				read_buf = (uint32_t*) malloc(MLDR_TSD_PREAD_WORDS * sizeof(uint32_t));
			if (read_buf != NULL)
			{
				bool pread_ok = true;
				bool has_prev = false;
				uint32_t prev_insn = 0;
				size_t pos = 0;
				while (pos < count)
				{
					size_t chunk_words = count - pos;
					if (chunk_words > MLDR_TSD_PREAD_WORDS)
						chunk_words = MLDR_TSD_PREAD_WORDS;
					size_t chunk_bytes = chunk_words * sizeof(uint32_t);
					off_t file_pos = file_offset + (off_t) offset + (off_t) (pos * sizeof(uint32_t));
					size_t filled = 0;
					while (filled < chunk_bytes)
					{
						ssize_t n = pread(fd, (char*) read_buf + filled, chunk_bytes - filled,
							file_pos + (off_t) filled);
						if (n < 0)
						{
							if (errno == EINTR)
								continue;
							pread_ok = false;
							break;
						}
						if (n == 0)
						{
							pread_ok = false;
							break;
						}
						filled += (size_t) n;
					}
					if (!pread_ok)
						break;

					mldr_thread_reg_scan_chunk(read_buf, chunk_words, pos,
						has_prev, prev_insn, rewrite_tsd, mldr_collect_hit, &coll);
					if (coll.overflow)
						break;
					prev_insn = read_buf[chunk_words - 1];
					has_prev = true;
					pos += chunk_words;
				}
				if (pread_ok && !coll.overflow)
					scanned_pread = true;
				else
				{
					coll.count = 0;
					coll.overflow = false;
				}
			}
		}

		if (!scanned_pread)
		{
			mldr_thread_reg_scan_chunk(insns, count, 0, false, 0,
				rewrite_tsd, mldr_collect_hit, &coll);
		}

		if (coll.overflow)
		{
			if (coll.heap)
				free(coll.hits);
			mldr_rewrite_section_full(insns, count, subpage_fallback, mapped_end, useprot, host_ps,
				seg->segname, sect->sectname, rewrite_tsd, slot_offset, cpu_source);
			continue;
		}

		if (coll.count == 0)
		{
			if (coll.heap)
				free(coll.hits);
			continue;
		}

		size_t k = 0;
		while (k < coll.count)
		{
			size_t first_idx = coll.hits[k].index;
			uintptr_t batch_start = ((uintptr_t) (insns + first_idx)) & ~(host_ps - 1);
			uintptr_t batch_end = mldr_page_roundup((uintptr_t) (insns + first_idx + 2), host_ps);
			if (batch_end > mapped_end)
				batch_end = mapped_end;

			size_t end = k + 1;
			while (end < coll.count)
			{
				size_t next_idx = coll.hits[end].index;
				uintptr_t next_start = ((uintptr_t) (insns + next_idx)) & ~(host_ps - 1);
				if (next_start > batch_end)
					break;
				uintptr_t next_end = mldr_page_roundup((uintptr_t) (insns + next_idx + 2), host_ps);
				if (next_end > mapped_end)
					next_end = mapped_end;
				if (next_end > batch_end)
					batch_end = next_end;
				end++;
			}

			if (!subpage_fallback && mprotect((void*) batch_start, batch_end - batch_start, PROT_READ | PROT_WRITE) != 0)
			{
				fprintf(stderr, "mldr: cannot make %s,%s writable to rewrite thread register reads at %p: %s\n",
					seg->segname, sect->sectname, (void*) batch_start, strerror(errno));
				exit(1);
			}

			for (size_t h = k; h < end; h++)
			{
				size_t idx = coll.hits[h].index;
				if (idx + 1 >= count)
					continue;
				uint32_t live_reg = 0;
				bool valid = (coll.hits[h].kind == MLDR_THREAD_REG_TSD)
					? (rewrite_tsd && mldr_tsd_read_pair(insns[idx], insns[idx + 1], &live_reg))
					: mldr_cpu_read_pair(insns[idx], insns[idx + 1], &live_reg);
				if (valid && live_reg == coll.hits[h].reg)
				{
					mldr_thread_reg_patch_pair(insns + idx, coll.hits[h].kind, live_reg,
						slot_offset, cpu_source);
				}
			}

			size_t last_idx = coll.hits[end - 1].index;
			__builtin___clear_cache((char*) (insns + first_idx), (char*) (insns + last_idx + 2));

			if (!subpage_fallback && mprotect((void*) batch_start, batch_end - batch_start, useprot) != 0)
			{
				fprintf(stderr, "mldr: cannot restore the protection of %s,%s at %p: %s\n",
					seg->segname, sect->sectname, (void*) batch_start, strerror(errno));
				exit(1);
			}

			k = end;
		}

		if (coll.heap)
			free(coll.hits);
	}

	free(read_buf);
}

#endif /* GEN_64BIT && __aarch64__ */

// Definitions:
// FUNCTION_NAME (load32/load64)
// SEGMENT_STRUCT (segment_command/SEGMENT_STRUCT)
// SEGMENT_COMMAND (LC_SEGMENT/SEGMENT_COMMAND)
// MACH_HEADER_STRUCT (mach_header/MACH_HEADER_STRUCT)
// SECTION_STRUCT (section/SECTION_STRUCT)

#if defined(GEN_64BIT)
#   define FUNCTION_NAME load64
#   define SEGMENT_STRUCT segment_command_64
#   define SEGMENT_COMMAND LC_SEGMENT_64
#   define MACH_HEADER_STRUCT mach_header_64
#   define SECTION_STRUCT section_64
#	define MAP_EXTRA 0
#elif defined(GEN_32BIT)
#   define FUNCTION_NAME load32
#   define SEGMENT_STRUCT segment_command
#   define SEGMENT_COMMAND LC_SEGMENT
#   define MACH_HEADER_STRUCT mach_header
#   define SECTION_STRUCT section
#	ifdef MAP_32BIT
#		define MAP_EXTRA MAP_32BIT
#	else
#		define MAP_EXTRA 0
#	endif
#else
#   error See above
#endif

void FUNCTION_NAME(int fd, bool expect_dylinker, struct load_results* lr)
{
	struct MACH_HEADER_STRUCT header;
	uint8_t* cmds;
	uintptr_t entryPoint = 0, entryPointDylinker = 0;
	struct MACH_HEADER_STRUCT* mappedHeader = NULL;
	uintptr_t slide = 0;
	uintptr_t mmapSize = 0;
	bool pie = false;
	off_t fat_offset;
	void* tmp_map_base = NULL;
	const int source_fd = fd;

	fat_offset = lseek(fd, 0, SEEK_CUR);

	if (!expect_dylinker)
	{
		if (pread(fd, &header, sizeof(header), fat_offset) != sizeof(header))
		{
			fprintf(stderr, "Cannot read the mach header.\n");
			exit(1);
		}
#if defined(GEN_64BIT)
		if (header.cputype != MLDR_NATIVE_CPU_TYPE64 && !mldr_emulated_cputype64(header.cputype))
		{
			fprintf(stderr, "Unsupported 64-bit Mach-O cputype: 0x%x\n", header.cputype);
			exit(1);
		}
		lr->emulated_x86_64 = header.cputype == CPU_TYPE_X86_64 && mldr_emulated_cputype64(header.cputype);
		lr->emulated_arm64 = header.cputype == CPU_TYPE_ARM64 && mldr_emulated_cputype64(header.cputype);
		if (lr->cputype != 0 && header.cputype != lr->cputype)
		{
			fprintf(stderr, "Mach-O architecture mismatch: expected 0x%x, got 0x%x\n", lr->cputype, header.cputype);
			exit(1);
		}
		lr->cputype = header.cputype;
#if DARLING_EMU_GUEST_ARM64
		if (lr->emulated_arm64 && (header.cpusubtype & ~CPU_SUBTYPE_MASK) == CPU_SUBTYPE_ARM64E) {
			fputs("mldr: the ARM64 backend does not yet support arm64e guests\n", stderr);
			exit(1);
		}
#endif
		setup_space(lr, true);
#elif defined(GEN_32BIT)
#if DARLING_EMU_GUEST32
		if (header.magic == MH_CIGAM)
			mldr_macho_swap_header32(&header);
#endif
		lr->_32on64 = true;
		lr->cputype = header.cputype;
#if DARLING_EMU_GUEST32
		// a 32-bit image in this (64-bit) mldr is always an emulated guest
		if (!mldr_emulated_cputype32(header.cputype))
		{
			fprintf(stderr, "Unsupported 32-bit Mach-O cputype: 0x%x\n", header.cputype);
			exit(1);
		}
		lr->emulated_i386 = header.cputype == CPU_TYPE_X86;
		lr->emulated_ppc = header.cputype == CPU_TYPE_POWERPC;
#endif
		setup_space(lr, false);
#else
		#error Unsupported architecture
#endif
		fd = code_signing_gate(fd, fat_offset, lr);
	}

	if (read(fd, &header, sizeof(header)) != sizeof(header))
	{
		fprintf(stderr, "Cannot read the mach header.\n");
		exit(1);
	}
#if defined(GEN_32BIT) && DARLING_EMU_GUEST32
	// a PowerPC image is big-endian
	const bool swapped = header.magic == MH_CIGAM;
	if (swapped)
		mldr_macho_swap_header32(&header);
#endif

#if defined(GEN_64BIT)
	if (header.cputype != MLDR_NATIVE_CPU_TYPE64 && !mldr_emulated_cputype64(header.cputype))
	{
		fprintf(stderr, "Unsupported 64-bit Mach-O cputype: 0x%x\n", header.cputype);
		exit(1);
	}
	if (lr->cputype != 0 && header.cputype != lr->cputype)
	{
		fprintf(stderr, "Mach-O architecture mismatch: expected 0x%x, got 0x%x\n", lr->cputype, header.cputype);
		exit(1);
	}
#endif
#if defined(GEN_32BIT) && DARLING_EMU_GUEST32
	// the dynamic linker too: it must be of the executable's architecture
	if (header.cputype != lr->cputype)
	{
		fprintf(stderr, "Unsupported 32-bit Mach-O cputype: 0x%x\n", header.cputype);
		exit(1);
	}
	const uint64_t slice_size = mldr_check_extent32(fd, fat_offset, header.sizeofcmds);
#endif

	if (header.filetype != (expect_dylinker ? MH_DYLINKER : MH_EXECUTE))
	{
		fprintf(stderr, "Found unexpected Mach-O file type: %u\n", header.filetype);
		exit(1);
	}

	// before any segment is mapped, so that they get the executable-data mode
	if (header.filetype == MH_EXECUTE)
	{
		mldr_apply_exec_policy(lr, header.cputype == CPU_TYPE_X86, header.flags);
		lr->arm64e = header.cputype == CPU_TYPE_ARM64 &&
			(header.cpusubtype & ~CPU_SUBTYPE_MASK) == CPU_SUBTYPE_ARM64E;
	}

	const size_t tmp_host_ps = mldr_get_host_page_size();
	const off_t tmp_off_aligned = (off_t)((uintptr_t)fat_offset & ~(tmp_host_ps - 1));
	const size_t tmp_off_delta = (size_t)((uintptr_t)fat_offset - (uintptr_t)tmp_off_aligned);
	const size_t tmp_map_len = mldr_page_roundup(tmp_off_delta + sizeof(header) + header.sizeofcmds, tmp_host_ps);

#if defined(GEN_32BIT) && DARLING_EMU_GUEST32
	// the commands of a big-endian image are converted in this private copy
	tmp_map_base = mmap(NULL, tmp_map_len, swapped ? PROT_READ | PROT_WRITE : PROT_READ, MAP_PRIVATE, fd,
		tmp_off_aligned);
#else
	tmp_map_base = mmap(NULL, tmp_map_len, PROT_READ, MAP_PRIVATE, fd, tmp_off_aligned);
#endif
	if (tmp_map_base == MAP_FAILED) {
		fprintf(stderr, "Failed to mmap header + commands\n");
		exit(1);
	}

	cmds = (void*)((char*)tmp_map_base + tmp_off_delta + sizeof(header));
#if defined(GEN_32BIT) && DARLING_EMU_GUEST32
	if (swapped && !mldr_macho_swap_commands32(cmds, header.ncmds, header.sizeofcmds))
	{
		fprintf(stderr, "The load commands of the big-endian Mach-O image are malformed.\n");
		exit(1);
	}
	mldr_check_commands32(cmds, header.ncmds, header.sizeofcmds, slice_size);
#endif

	if ((header.filetype == MH_EXECUTE && header.flags & MH_PIE) || header.filetype == MH_DYLINKER)
	{
		uintptr_t base = -1;

		// Go through all SEGMENT_COMMAND commands to get the total continuous range required.
		for (uint32_t i = 0, p = 0; i < header.ncmds; i++)
		{
			struct SEGMENT_STRUCT* seg = (struct SEGMENT_STRUCT*) &cmds[p];

			// Load commands are always sorted, so this will get us the maximum address.
			if (seg->cmd == SEGMENT_COMMAND && strcmp(seg->segname, "__PAGEZERO") != 0 && seg->vmsize != 0)
			{
				if (base == -1)
				{
					base = seg->vmaddr;
					//if (base != 0 && header.filetype == MH_DYLINKER)
					//	goto no_slide;
				}
				// the anonymous part of the last segment extends to its Mach-O page
				mmapSize = mldr_page_roundup(seg->vmaddr + seg->vmsize - base, mldr_get_macho_page_size(header.cputype));
			}

			p += seg->cmdsize;
		}

		void* mmap_hint = (void*) base;
		size_t reservation_size = mmapSize;
#if defined(GEN_64BIT) && DARLING_EMU_GUEST_ARM64
		const size_t slide_alignment = lr->emulated_arm64 ? mldr_get_macho_page_size(header.cputype) : 1;
		if (slide_alignment > 1) {
			const size_t padding = slide_alignment - mldr_get_host_page_size();
			if (mmapSize > SIZE_MAX - padding) {
				fputs("ARM64 Mach-O reservation size overflow\n", stderr);
				exit(1);
			}
			reservation_size += padding;
		}
#endif
#if (defined(__aarch64__) || defined(__arm64__)) && defined(GEN_64BIT)
		/* Set when we allocate the slot ourselves rather than honouring a
		 * preferred address the binary asked for. */
		int managed_slot = 0;
		/* macOS ObjC FAST_DATA_MASK is 0x00007ffffffffff8 — only 47 bits of
		 * data pointer. On Linux ARM64 the kernel happily returns 48-bit VAs
		 * (e.g. 0xfe..) which then get truncated by the mask to a bogus
		 * address, crashing readClass() with SIGSEGV. Force the mapping into
		 * a low-VA window we control. We hand out distinct slots so dyld and
		 * subsequently-loaded dylibs don't collide with the main executable
		 * (which typically wants 0x100000000). */
		/* Leave the modern ARM64 shared cache's preferred range (6 GiB and
         * above) available. dyld reserves its actual cache span before mapping
         * files, so an incompatible future layout fails without overwriting us. */
		static uintptr_t next_low_addr = 0x1000000000ULL; /* 64 GiB; below the ObjC 47-bit ceiling */
		if (base == 0) {
			mmap_hint = (void*)next_low_addr;
			managed_slot = 1;
		}
#endif
		/* When the slot is ours, reserve exactly where we asked. A bare hint lets
		 * the kernel return a different address, which leaves the slot allocator
		 * bookkeeping describing a range it no longer holds. */
#if (defined(__aarch64__) || defined(__arm64__)) && defined(GEN_64BIT)
		if (managed_slot) {
			while (1) {
				slide = (uintptr_t) mmap(mmap_hint, mmapSize, PROT_NONE,
					MAP_ANONYMOUS | MAP_PRIVATE | MAP_EXTRA | MAP_FIXED_NOREPLACE, -1, 0);
				if (slide != (uintptr_t)MAP_FAILED || errno != EEXIST)
					break;
				/* Slot occupied; advance to next 16 MiB boundary and retry */
				uintptr_t bump = ((uintptr_t)mmap_hint + mmapSize + 0xffffff) & ~0xffffffULL;
				if (bump >= 0x800000000000ULL)
					break;
				next_low_addr = bump;
				mmap_hint = (void*)bump;
			}
		} else
#endif
		{
			slide = (uintptr_t) LOADER_MMAP(mmap_hint, reservation_size, PROT_NONE,
				MAP_ANONYMOUS | MAP_PRIVATE | MAP_EXTRA, -1, 0);
		}
		if (slide == (uintptr_t)MAP_FAILED)
		{
			fprintf(stderr, "Cannot mmap anonymous memory range: %s\n", strerror(errno));
			exit(1);
		}
#if (defined(__aarch64__) || defined(__arm64__)) && defined(GEN_64BIT)
		/* If we ended up above 2^47 anyway, retry with MAP_FIXED_NOREPLACE in the low
		 * range so the slid address stays reachable through FAST_DATA_MASK. */
		if (slide >= 0x800000000000ULL) {
			munmap((void*)slide, mmapSize);
			slide = (uintptr_t)mmap((void*)next_low_addr, mmapSize, PROT_NONE,
			                         MAP_ANONYMOUS | MAP_PRIVATE | MAP_EXTRA | MAP_FIXED_NOREPLACE,
			                         -1, 0);
			if (slide == (uintptr_t)MAP_FAILED) {
				fprintf(stderr, "Cannot mmap low-VA range: %s\n", strerror(errno));
				exit(1);
			}
		}
		/* Bump the slot for the next allocation, leaving headroom.
		 * Derive it from the slot we requested, not from wherever the kernel
		 * placed the mapping: had that landed below the current slot, comparing
		 * against it made this whole update a no-op and handed the next load the
		 * same range, with the reservation unmapped immediately below. */
		if (base == 0)
			next_low_addr = ((uintptr_t)mmap_hint + mmapSize + 0xffffff) & ~0xffffffULL;
#endif

		// unmap it so we can map the actual segments later using MAP_FIXED_NOREPLACE;
		// we're the only thread running, so there's no chance this memory range will become occupied from now until then
		LOADER_MUNMAP((void*)slide, reservation_size);
#if defined(GEN_64BIT) && DARLING_EMU_GUEST_ARM64
		// A 4 KiB host can return a base that is not aligned to the guest's
		// 16 KiB Mach-O pages. Keep the slide aligned so rounding each
		// segment's end cannot extend it into the next guest segment.
		slide += (base - slide) & (slide_alignment - 1);
#endif

		if (slide + mmapSize > lr->vm_addr_max)
			lr->vm_addr_max = lr->base = slide + mmapSize;
		slide -= base;

		pie = true;
	}
no_slide:;

	struct mldr_segment_info segs[64];
	size_t num_segs = 0;

	for (uint32_t i = 0, p = 0; i < header.ncmds && p < header.sizeofcmds; i++)
	{
		struct load_command* lc;

		lc = (struct load_command*) &cmds[p];

		switch (lc->cmd)
		{
			case SEGMENT_COMMAND:
			{
				struct SEGMENT_STRUCT* seg = (struct SEGMENT_STRUCT*) lc;
				void* rv;

				// This logic is wrong and made up. But it's the only combination where
				// some apps stop crashing (TBD why) and LLDB recognized the memory layout
				// of processes started as suspended.
				int maxprot = native_prot(seg->maxprot);
				int initprot = native_prot(seg->initprot);
				int useprot = (initprot & PROT_EXEC) ? maxprot : initprot;
#if defined(GEN_64BIT) && DARLING_EMU_GUEST_ARM64
				// Dynarmic fetches instructions as host data. The guest
				// still sees the initial permissions, including X-only.
				if (lr->emulated_arm64 && (useprot & PROT_EXEC))
					useprot |= PROT_READ;
#endif

				// Skip zero-vmsize segments (e.g. __DWARF), __PAGEZERO or any unmapped zero-address segment
				if (seg->vmsize == 0 || strcmp(seg->segname, "__PAGEZERO") == 0 || (seg->vmaddr == 0 && useprot == 0))
				{
					if (seg->vmaddr + slide + seg->vmsize > lr->vm_addr_max)
						lr->vm_addr_max = seg->vmaddr + slide + seg->vmsize;
					break;
				}

				/* Zero-based dylinker __TEXT also needs its slide; PAGEZERO was skipped above. */
				uintptr_t seg_addr = seg->vmaddr + slide;

				const size_t host_ps = mldr_get_host_page_size();
				const size_t page_sz = mldr_get_macho_page_size(header.cputype);
				const off_t file_offset = (off_t)(seg->fileoff + fat_offset);
				const uintptr_t seg_end = (header.cputype == CPU_TYPE_ARM64)
					? mldr_page_roundup(seg_addr + seg->vmsize, page_sz)
					: (seg_addr + seg->vmsize);
				const uintptr_t map_start = seg_addr & ~(host_ps - 1);
				const uintptr_t map_end = mldr_page_roundup(seg_end, host_ps);
				const bool subpage_fallback = ((seg_addr & (host_ps - 1)) != 0) ||
					((seg->filesize > 0) && (((uintptr_t)file_offset & (host_ps - 1)) != 0));

#if defined(GEN_64BIT) && DARLING_EMU_GUEST_ARM64
				if (lr->emulated_arm64)
					emu_arm64_register_memory(seg_addr, seg_end - seg_addr, initprot);
#endif
				if (num_segs < sizeof(segs) / sizeof(segs[0]))
				{
					strncpy(segs[num_segs].segname, seg->segname, sizeof(segs[num_segs].segname) - 1);
					segs[num_segs].segname[sizeof(segs[num_segs].segname) - 1] = '\0';
					segs[num_segs].seg_addr = seg_addr;
					segs[num_segs].seg_end = seg_end;
					segs[num_segs].map_start = map_start;
					segs[num_segs].map_end = map_end;
					segs[num_segs].filesize = seg->filesize;
					segs[num_segs].vmsize = seg->vmsize;
					segs[num_segs].useprot = useprot;
					segs[num_segs].subpage_fallback = subpage_fallback;
					num_segs++;
				}
				else
				{
					fprintf(stderr, "Too many segments in Mach-O binary\n");
					exit(1);
				}

				if (!subpage_fallback)
				{
					// 1. Map the file-backed portion of the segment
					if (seg->filesize > 0)
					{
						rv = LOADER_MMAP((void*)seg_addr, seg->filesize, useprot,
								MAP_FIXED_NOREPLACE | MAP_PRIVATE, fd, file_offset);
						if (rv == (void*)MAP_FAILED)
						{
							int err = errno;
							fprintf(stderr, "Cannot mmap segment %s at %p: %s\n", seg->segname, (void*)seg_addr, strerror(err));
							mldr_explain_mmap_failure(err, seg_addr);
							exit(1);
						}

						// The file mapping covers its whole last page: past filesize that page
						// holds whatever follows in the file, where the segment must read as
						// zeros (start of __bss/__thread_bss), as the XNU loader guarantees.
						if (seg->filesize < seg->vmsize)
						{
							uintptr_t tail = seg_addr + seg->filesize;
							uintptr_t tail_end = mldr_page_roundup(tail, host_ps);
							if (tail_end > seg_end)
								tail_end = seg_end;
							if (tail_end > tail)
							{
								uintptr_t tail_pg = tail & ~(host_ps - 1);
								if (!(useprot & PROT_WRITE))
									mprotect((void*)tail_pg, host_ps, useprot | PROT_WRITE);
								memset((void*)tail, 0, tail_end - tail);
								if (!(useprot & PROT_WRITE))
									mprotect((void*)tail_pg, host_ps, useprot);
							}
						}
					}

					// 2. Map the remaining BSS/anonymous pages (if any) beyond the file-backed pages.
					size_t file_pages = seg->filesize > 0 ? mldr_page_roundup(seg->filesize, host_ps) : 0;
					if (seg_end > seg_addr + file_pages)
					{
						uintptr_t bss_addr = seg_addr + file_pages;
						size_t bss_size = mldr_page_roundup(seg_end - (seg_addr + file_pages), host_ps);

						rv = LOADER_MMAP((void*)bss_addr, bss_size, useprot,
								MAP_ANONYMOUS | MAP_PRIVATE | MAP_FIXED_NOREPLACE, -1, 0);
						if (rv == (void*)MAP_FAILED)
						{
							int err = errno;
							fprintf(stderr, "Cannot mmap bss for segment %s at %p: %s\n", seg->segname, (void*)bss_addr, strerror(err));
							mldr_explain_mmap_failure(err, bss_addr);
							exit(1);
						}
					}
				}
				else
				{
					// Sub-host-page aligned segment (e.g. a 4 KB-aligned slice on a host with 16 KB or 64 KB pages):
					// map host pages anonymously for the full segment extent and pread the file portion.
					for (uintptr_t pg = map_start; pg < map_end; pg += host_ps)
					{
						rv = LOADER_MMAP((void*)pg, host_ps, PROT_READ | PROT_WRITE,
								MAP_ANONYMOUS | MAP_PRIVATE | MAP_FIXED_NOREPLACE, -1, 0);
						if (rv == (void*)MAP_FAILED && errno == EEXIST)
						{
							bool covered_by_prior_segment = false;
							for (size_t prev = 0; prev < num_segs - 1; prev++)
							{
								if (pg >= segs[prev].map_start && pg < segs[prev].map_end)
								{
									covered_by_prior_segment = true;
									break;
								}
							}
							if (!covered_by_prior_segment)
							{
								int err = errno;
								fprintf(stderr, "Cannot mmap anonymous page for %s at %p: %s\n",
									seg->segname, (void*)pg, strerror(err));
								mldr_explain_mmap_failure(err, pg);
								exit(1);
							}
							if (mprotect((void*)pg, host_ps, PROT_READ | PROT_WRITE) != 0)
							{
								fprintf(stderr, "Cannot mprotect shared page for %s at %p: %s\n",
									seg->segname, (void*)pg, strerror(errno));
								exit(1);
							}
						}
						else if (rv == (void*)MAP_FAILED)
						{
							int err = errno;
							fprintf(stderr, "Cannot mmap anonymous page for %s at %p: %s\n",
								seg->segname, (void*)pg, strerror(err));
							mldr_explain_mmap_failure(err, pg);
							exit(1);
						}
					}

					if (seg->filesize > 0)
					{
						size_t remaining = (size_t)seg->filesize;
						size_t copied = 0;
						while (remaining > 0)
						{
							ssize_t n = pread(fd, (char*)seg_addr + copied, remaining, file_offset + (off_t)copied);
							if (n <= 0)
							{
								if (n < 0 && errno == EINTR)
									continue;
								fprintf(stderr, "Cannot pread segment %s: %s\n", seg->segname,
									n < 0 ? strerror(errno) : "unexpected EOF");
								exit(1);
							}
							copied += (size_t)n;
							remaining -= (size_t)n;
						}
					}

					if (seg->filesize < seg->vmsize)
					{
						uintptr_t tail = seg_addr + seg->filesize;
						uintptr_t tail_end = seg_end;
						if (tail_end > tail)
						{
							memset((void*)tail, 0, tail_end - tail);
						}
					}
				}

#if defined(GEN_64BIT) && defined(__aarch64__)
				// Native arm64 code only (not an emulated guest's), before the segment is sealed: sealing makes it unchangeable.
				if ((useprot & PROT_EXEC) && header.cputype == CPU_TYPE_ARM64)
					mldr_rewrite_tsd_reads(fd, file_offset, subpage_fallback, seg, seg_addr, useprot, host_ps);
#endif

				// Zero-fill-only segments also have fileoff == 0.
				if (mappedHeader == NULL && seg->fileoff == 0 &&
						(uint64_t)seg->filesize >= sizeof(header) + (uint64_t)header.sizeofcmds)
					mappedHeader = (struct MACH_HEADER_STRUCT*) seg_addr;

				if (seg->vmaddr + slide + seg->vmsize > lr->vm_addr_max)
					lr->vm_addr_max = seg->vmaddr + slide + seg->vmsize;

				if (strcmp(SEG_DATA, seg->segname) == 0)
				{
					// Look for section named __all_image_info for GDB integration
					struct SECTION_STRUCT* sect = (struct SECTION_STRUCT*) (seg+1);
					struct SECTION_STRUCT* end = (struct SECTION_STRUCT*) (&cmds[p + lc->cmdsize]);

					while (sect < end)
					{
						if (strncmp(sect->sectname, "__all_image_info", 16) == 0)
						{
							lr->dyld_all_image_location = slide + sect->addr;
							lr->dyld_all_image_size = sect->size;
							break;
						}
						sect++;
					}
				}
				break;
			}
			case LC_UNIXTHREAD:
			{
#ifdef GEN_64BIT
				uint32_t* thread_command_data = (uint32_t*)(lc + 1);
				if (header.cputype == CPU_TYPE_X86_64) {
					if (lc->cmdsize < sizeof(*lc) + 2 * sizeof(uint32_t) + sizeof(struct mldr_x86_thread_state64)) {
						fprintf(stderr, "Truncated x86_64 LC_UNIXTHREAD command\n");
						exit(1);
					}
					if (thread_command_data[0] != MLDR_X86_THREAD_STATE64 ||
							thread_command_data[1] < MLDR_X86_THREAD_STATE64_COUNT ||
							thread_command_data[1] > (lc->cmdsize - sizeof(*lc) - 2 * sizeof(uint32_t)) / sizeof(uint32_t)) {
						fprintf(stderr, "Invalid x86_64 LC_UNIXTHREAD state\n");
						exit(1);
					}
					struct mldr_x86_thread_state64 state;
					memcpy(&state, &thread_command_data[2], sizeof(state));
					entryPoint = state.rip;
				}
#if defined(__aarch64__) || DARLING_EMU_GUEST_ARM64
				else if (header.cputype == CPU_TYPE_ARM64) {
					if (lc->cmdsize < sizeof(*lc) + 2 * sizeof(uint32_t) + sizeof(struct mldr_arm_thread_state64)) {
						fprintf(stderr, "Truncated ARM64 LC_UNIXTHREAD command\n");
						exit(1);
					}
					if (thread_command_data[0] != MLDR_ARM_THREAD_STATE64 ||
							thread_command_data[1] < MLDR_ARM_THREAD_STATE64_COUNT ||
							thread_command_data[1] > (lc->cmdsize - sizeof(*lc) - 2 * sizeof(uint32_t)) / sizeof(uint32_t)) {
						fprintf(stderr, "Invalid ARM64 LC_UNIXTHREAD state\n");
						exit(1);
					}
					struct mldr_arm_thread_state64 state;
					memcpy(&state, &thread_command_data[2], sizeof(state));
					entryPoint = state.pc;
				}
#endif
				else {
					fprintf(stderr, "Unsupported cputype 0x%x for LC_UNIXTHREAD\n", header.cputype);
					exit(1);
				}
#endif
#if defined(GEN_32BIT) && DARLING_EMU_GUEST_PPC
				// PPC_THREAD_STATE (flavor 1): srr0, srr1, r0 to r31, cr, xer, lr, ctr, mq and vrsave; srr0 is the pc
				if (header.cputype == CPU_TYPE_POWERPC)
				{
					const uint32_t* thread_command_data = (const uint32_t*)(lc + 1);
					if (lc->cmdsize < sizeof(*lc) + 3 * sizeof(uint32_t))
					{
						fprintf(stderr, "Truncated PowerPC LC_UNIXTHREAD command\n");
						exit(1);
					}
					if (thread_command_data[0] != 1 || thread_command_data[1] < 1 ||
							thread_command_data[1] > (lc->cmdsize - sizeof(*lc) - 2 * sizeof(uint32_t)) / sizeof(uint32_t))
					{
						fprintf(stderr, "Invalid PowerPC LC_UNIXTHREAD state\n");
						exit(1);
					}
					entryPoint = thread_command_data[2];
				}
				else
#endif
#if defined(GEN_32BIT) && DARLING_EMU_GUEST32
				// i386_THREAD_STATE (flavor 1): 16 registers, eip is the eleventh
				{
					const uint32_t* thread_command_data = (const uint32_t*)(lc + 1);
					if (lc->cmdsize < sizeof(*lc) + 2 * sizeof(uint32_t) + 16 * sizeof(uint32_t))
					{
						fprintf(stderr, "Truncated i386 LC_UNIXTHREAD command\n");
						exit(1);
					}
					if (thread_command_data[0] != 1 || thread_command_data[1] < 16 ||
							thread_command_data[1] > (lc->cmdsize - sizeof(*lc) - 2 * sizeof(uint32_t)) / sizeof(uint32_t))
					{
						fprintf(stderr, "Invalid i386 LC_UNIXTHREAD state\n");
						exit(1);
					}
					entryPoint = thread_command_data[2 + 10];
				}
#elif defined(GEN_32BIT)
				entryPoint = ((uint32_t*) lc)[14];
#endif
				entryPoint += slide;
				break;
			}
			case LC_LOAD_DYLINKER:
			{
				if (header.filetype != MH_EXECUTE)
				{
					// dylinker can't reference another dylinker
					fprintf(stderr, "Dynamic linker can't reference another dynamic linker\n");
					exit(1);
				}

				struct dylinker_command* dy = (struct dylinker_command*) lc;
				if (lr->enrolled_bootstrap && strcmp(((char*) dy) + dy->name.offset, MLDR_ENROLLED_DYLD) != 0) {
					fputs("mldr: isolated startup requires the installed guest dyld\n", stderr);
					exit(1);
				}
				char* path = NULL;
				size_t length;
				static char path_buffer[4096];

				if (lr->root_path != NULL)
				{
					const size_t root_len = strlen(lr->root_path);
					const size_t linker_len = dy->cmdsize - dy->name.offset;

					length = linker_len + root_len;
					if (length > sizeof(path_buffer) - 1) {
						fprintf(stderr, "Dynamic loader path too long");
						exit(1);
					}
					path = path_buffer;

					// Concat root path and linker path
					memcpy(path, lr->root_path, root_len);
					memcpy(path + root_len, ((char*) dy) + dy->name.offset, linker_len);
					path[length] = '\0';
				}

				if (path == NULL)
				{
					length = dy->cmdsize - dy->name.offset;
					if (length > sizeof(path_buffer) - 1) {
						fprintf(stderr, "Dynamic loader path too long");
						exit(1);
					}
					path = path_buffer;

					memcpy(path, ((char*) dy) + dy->name.offset, length);
					path[length] = '\0';
				}

				if (path == NULL)
				{
					fprintf(stderr, "Failed to load dynamic linker for executable\n");
					exit(1);
				}

				lr->has_dylinker = true;
				load(path, header.cputype, true, NULL, lr);

				break;
			}
			case LC_MAIN:
			{
				struct entry_point_command* ee = (struct entry_point_command*) lc;
				if (ee->stacksize > lr->stack_size)
					lr->stack_size = ee->stacksize;
				break;
			}
			case LC_UUID:
			{
				if (header.filetype == MH_EXECUTE)
				{
					struct uuid_command* ue = (struct uuid_command*) lc;
					memcpy(lr->uuid, ue->uuid, sizeof(ue->uuid));
				}
				break;
			}
			case LC_BUILD_VERSION:
				if (header.filetype == MH_EXECUTE && lc->cmdsize >= sizeof(struct build_version_command) &&
				    p <= header.sizeofcmds &&
				    sizeof(struct build_version_command) <= header.sizeofcmds - p)
					lr->platform = ((struct build_version_command*)lc)->platform;
				break;
			case LC_VERSION_MIN_MACOSX:
			case LC_VERSION_MIN_IPHONEOS:
			case LC_VERSION_MIN_TVOS:
			case LC_VERSION_MIN_WATCHOS:
				if (header.filetype == MH_EXECUTE && lr->platform == 0 &&
				    lc->cmdsize >= sizeof(struct version_min_command) &&
				    p <= header.sizeofcmds &&
				    sizeof(struct version_min_command) <= header.sizeofcmds - p)
					lr->platform = mldr_legacy_platform(lc->cmd, header.cputype);
				break;
		}

		p += lc->cmdsize;
	}

	// Pass 2: Apply exact union protections on all pages touched by subpage_fallback
	const size_t host_ps = mldr_get_host_page_size();
	for (size_t i = 0; i < num_segs; i++)
	{
		if (!segs[i].subpage_fallback)
			continue;

		for (uintptr_t pg = segs[i].map_start; pg < segs[i].map_end; pg += host_ps)
		{
			bool already_processed = false;
			for (size_t prev = 0; prev < i; prev++)
			{
				if (segs[prev].subpage_fallback &&
					pg >= segs[prev].map_start && pg < segs[prev].map_end)
				{
					already_processed = true;
					break;
				}
			}
			if (already_processed)
				continue;

			int union_prot = mldr_page_union_prot(pg, host_ps, segs, num_segs);
			if (mprotect((void*)pg, host_ps, union_prot) != 0)
			{
				fprintf(stderr, "Cannot mprotect subpage at %p to 0x%x: %s\n",
					(void*)pg, union_prot, strerror(errno));
				exit(1);
			}
		}
	}

	// Pass 3: Seal read-only segments if requested (code_signing_gate())
	if (lr->seal_images)
	{
		for (size_t i = 0; i < num_segs; i++)
		{
			if (segs[i].filesize == 0)
				continue;
			if (strncmp(segs[i].segname, SEG_TEXT, sizeof(segs[i].segname)) != 0 &&
			    strncmp(segs[i].segname, SEG_LINKEDIT, sizeof(segs[i].segname)) != 0)
				continue;

			uintptr_t file_end = segs[i].seg_addr + segs[i].filesize;
			uintptr_t start_pg = segs[i].map_start;
			uintptr_t end_pg = mldr_page_roundup(file_end, host_ps);

			uintptr_t run_start = 0;
			size_t run_len = 0;
			int run_prot = 0;

			for (uintptr_t pg = start_pg; pg < end_pg; pg += host_ps)
			{
				int prot = mldr_page_union_prot(pg, host_ps, segs, num_segs);
				bool already_sealed = false;
				for (size_t prev = 0; prev < i; prev++)
				{
					if (segs[prev].filesize == 0)
						continue;
					if (strncmp(segs[prev].segname, SEG_TEXT, sizeof(segs[prev].segname)) != 0 &&
					    strncmp(segs[prev].segname, SEG_LINKEDIT, sizeof(segs[prev].segname)) != 0)
						continue;
					uintptr_t prev_end_pg = mldr_page_roundup(segs[prev].seg_addr + segs[prev].filesize, host_ps);
					if (pg >= segs[prev].map_start && pg < prev_end_pg)
					{
						int prev_prot = mldr_page_union_prot(pg, host_ps, segs, num_segs);
						if ((prev_prot & PROT_READ) && !(prev_prot & PROT_WRITE))
						{
							already_sealed = true;
							break;
						}
					}
				}

				if ((prot & PROT_READ) && !(prot & PROT_WRITE) && !already_sealed)
				{
					if (run_len == 0)
					{
						run_start = pg;
						run_len = host_ps;
						run_prot = prot;
					}
					else if (prot == run_prot)
					{
						run_len += host_ps;
					}
					else
					{
						seal_segment(segs[i].segname, run_start, run_len, run_prot);
						run_start = pg;
						run_len = host_ps;
						run_prot = prot;
					}
				}
				else
				{
					if (run_len > 0)
					{
						seal_segment(segs[i].segname, run_start, run_len, run_prot);
						run_len = 0;
						run_prot = 0;
					}
				}
			}
			if (run_len > 0)
			{
				seal_segment(segs[i].segname, run_start, run_len, run_prot);
			}
		}
	}

	if (header.filetype == MH_EXECUTE)
		lr->mh = (uintptr_t) mappedHeader;
	if (entryPoint && !lr->entry_point)
		lr->entry_point = entryPoint;

	if (tmp_map_base)
		munmap(tmp_map_base, tmp_map_len);

	// the image was mapped from a snapshot (code_signing_gate()); the mappings keep it alive
	if (fd != source_fd)
		close(fd);
}


#undef FUNCTION_NAME
#undef SEGMENT_STRUCT
#undef SEGMENT_COMMAND
#undef MACH_HEADER_STRUCT
#undef SECTION_STRUCT
#undef MAP_EXTRA
#undef LOADER_MMAP
#undef LOADER_MUNMAP
