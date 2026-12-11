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

/* Maps every segment of the image at `path` (thin, or the host slice of a fat file) and returns its
 * entry address. Any problem with the file is fatal: exit(1) with a message. */
uint64_t macho_map_file(const char *path);

#endif
