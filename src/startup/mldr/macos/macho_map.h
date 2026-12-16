/* SPDX-License-Identifier: GPL-3.0-only */
/* Maps a Mach-O image of the host architecture into a reserved guest window. Raw syscalls only. */
#ifndef MACMLDR_MACHO_MAP_H
#define MACMLDR_MACHO_MAP_H

#include <stdint.h>

/* Per-architecture constants. The launcher maps images of its own architecture; the host rows (arm64,
 * x86_64) map at their own addresses. The guest rows (i386, x86_64-fex) are for an emulation engine: the
 * guest window sits at a host base, memory goes through gmem (4K pages) and X never reaches the host. */
struct macho_arch {
	const char *name;
	uint32_t cputype;
	uint32_t thread_flavor;   /* LC_UNIXTHREAD flavor */
	uint32_t thread_count;    /* LC_UNIXTHREAD state size in 32-bit words */
	uint32_t pc_index;        /* index of the pc register among the state words (8 bytes each if 64-bit, else 4) */
	uint64_t page;            /* segment alignment */
	uint64_t guest_lo, guest_hi; /* guest window: every segment must lie inside */
	uint32_t magic;           /* MH_MAGIC (0xfeedface) or MH_MAGIC_64 (0xfeedfacf) */
	int guest_mem;            /* 1: guest rows, map with gmem at host_base + guest address */
	int big_endian;           /* 1: the image's own fields and pointers are big-endian (ppc) */
	int end_is_done;          /* 1: the end of a rebase or bind stream ends it like DONE (see the ppc row) */
};

extern const struct macho_arch macho_arch_arm64, macho_arch_x86_64, macho_arch_i386, macho_arch_x86_64_fex, macho_arch_ppc;
extern const struct macho_arch *const macho_arch_host;

/* Write a message to stderr, or print "launcher: <msg>" and exit with macho_die_status (default 1). */
extern int macho_die_status;
void macho_say(const char *msg);
void macho_die(const char *msg) __attribute__((noreturn));

#define MACHO_MAX_SEGS 16
#define MACHO_MAX_DEPS 8
#define MACHO_MAX_PTR_SECTS 16
#define MACHO_NAME_MAX 128
#define SG_READ_ONLY 0x10u /* segment flag: read-only once binding is done */
#define MACHO_S_NON_LAZY_PTRS 0x6u
#define MACHO_S_LAZY_PTRS 0x7u
#define MACHO_S_SYMBOL_STUBS 0x8u

struct macho_ptr_sect {
	uint32_t seg_idx, type, reserved1, reserved2;
	uint64_t vmaddr, size; /* unslid vmaddr; add img->slide for loaded address */
};

struct macho_seg {
	char name[16];
	uint64_t vmaddr, vmsize, fileoff, filesize; /* vmaddr is the loaded (slid) address */
	uint32_t prot, flags;
	int mapped; /* 0 for __PAGEZERO: indexed by bind/rebase opcodes but never mapped */
};

/* What the binder needs from a mapped image; offsets are relative to the image start. */
struct macho_image {
	uint64_t entry, slide;
	const struct macho_arch *arch; /* the row it was mapped as */
	uint64_t host_base; /* host address of guest address 0 (0 for host rows); vmaddr and entry are guest addresses */
	int nsegs; struct macho_seg segs[MACHO_MAX_SEGS];
	int ndeps; char deps[MACHO_MAX_DEPS][MACHO_NAME_MAX]; /* bind ordinal n is deps[n-1] */
	char id[MACHO_NAME_MAX];                              /* install name, empty for executables */
	uint32_t rebase_off, rebase_size, bind_off, bind_size, weak_bind_size, lazy_bind_size;
	uint32_t symoff, nsyms, stroff, strsize, iextdefsym, nextdefsym;
	int chained_fixups;
	uint32_t mh_flags;
	int has_dyld_info, have_reloc_base;
	uint64_t reloc_base;
	uint32_t indirectsymoff, nindirectsyms, extreloff, nextrel, locreloff, nlocrel;
	int nptr_sects;
	struct macho_ptr_sect ptr_sects[MACHO_MAX_PTR_SECTS];
};

/* Maps the image at `path` (thin or host fat slice) and fills `img`. PIE executables and dylibs
 * are slid into the window's upper half, fixed-address images belong in the lower. Fatal on error. */
void macho_map_image(const char *path, struct macho_image *img);

/* Host address of file bytes [off, off+size), or 0 if not inside one segment's file-backed bytes. */
const uint8_t *macho_file_ptr(const struct macho_image *img, uint64_t off, uint64_t size);

/* Like macho_map_image for any row. Guest rows need gmem_init() over [host_base, host_base + guest_hi)
 * first; one process maps one row only. */
void macho_map_image_as(const struct macho_arch *arch, uint64_t host_base, const char *path, struct macho_image *img);

/* Maps the image like macho_map_image and returns its entry address. */
uint64_t macho_map_file(const char *path);

#endif
