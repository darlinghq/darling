/* SPDX-License-Identifier: GPL-3.0-only */
/* Maps a Mach-O image of the host architecture into a reserved guest window. Raw syscalls only. */
#ifndef MACMLDR_MACHO_MAP_H
#define MACMLDR_MACHO_MAP_H

#include <stdint.h>

/* Per-architecture constants. The launcher maps images of its own architecture; both rows exist so
 * the table documents what differs and fat slice selection names the row it matched. */
struct macho_arch {
	const char *name;
	uint32_t cputype;
	uint32_t thread_flavor;   /* LC_UNIXTHREAD flavor */
	uint32_t thread_count;    /* LC_UNIXTHREAD state size in 32-bit words */
	uint32_t pc_index;        /* index of the pc register among the 64-bit state words */
	uint64_t page;            /* segment alignment */
	uint64_t guest_lo, guest_hi; /* guest window: every segment must lie inside */
};

extern const struct macho_arch macho_arch_arm64, macho_arch_x86_64;
extern const struct macho_arch *const macho_arch_host;

/* Write a message to stderr, or print "launcher: <msg>" and exit(1). */
void macho_say(const char *msg);
void macho_die(const char *msg) __attribute__((noreturn));

#define MACHO_MAX_SEGS 16
#define MACHO_MAX_DEPS 8
#define MACHO_NAME_MAX 128
#define SG_READ_ONLY 0x10u /* segment flag: read-only once binding is done */

struct macho_seg {
	char name[16];
	uint64_t vmaddr, vmsize, fileoff, filesize; /* vmaddr is the loaded (slid) address */
	uint32_t prot, flags;
	int mapped; /* 0 for __PAGEZERO: indexed by bind/rebase opcodes but never mapped */
};

/* What the binder needs from a mapped image; offsets are relative to the image start. */
struct macho_image {
	uint64_t entry, slide;
	int nsegs; struct macho_seg segs[MACHO_MAX_SEGS];
	int ndeps; char deps[MACHO_MAX_DEPS][MACHO_NAME_MAX]; /* bind ordinal n is deps[n-1] */
	char id[MACHO_NAME_MAX];                              /* install name, empty for executables */
	uint32_t rebase_off, rebase_size, bind_off, bind_size, weak_bind_size, lazy_bind_size;
	uint32_t symoff, nsyms, stroff, strsize, iextdefsym, nextdefsym;
	int chained_fixups;
};

/* Maps the image at `path` (thin or host fat slice) and fills `img`. PIE executables and dylibs
 * are slid into the window's upper half, fixed-address images belong in the lower. Fatal on error. */
void macho_map_image(const char *path, struct macho_image *img);

/* Mapped address of file bytes [off, off+size), or 0 if not inside one segment's file-backed bytes. */
const uint8_t *macho_file_ptr(const struct macho_image *img, uint64_t off, uint64_t size);

/* Maps the image like macho_map_image and returns its entry address. */
uint64_t macho_map_file(const char *path);

#endif
