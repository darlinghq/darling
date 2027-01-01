// SPDX-License-Identifier: GPL-3.0-only
#ifndef DMAC_PICK_H
#define DMAC_PICK_H

#include <stddef.h>
#include <stdint.h>

enum dmac_arch { DMAC_AUTO = 0, DMAC_ARM64, DMAC_X86_64, DMAC_I386, DMAC_PPC };

struct dmac_choice {
	enum dmac_arch arch;
	uint64_t offset, size; // the slice inside the file (0 and file size when thin)
	char msg[192];         // set on failure, without the file name
};

const char *dmac_arch_name(enum dmac_arch a);
enum dmac_arch dmac_arch_from_name(const char *s);

/* Picks the slice from the first bytes of the file. Returns 0, 65 (unrunnable) or 66 (malformed).
 * Without a forced arch a fat file is tried native arch first. It also needs dmac_check_slice() on the chosen
 * slice's own bytes. */
int dmac_pick(const uint8_t *hdr, size_t len, uint64_t file_size, enum dmac_arch native, enum dmac_arch forced, struct dmac_choice *out);

/* The engine that runs `guest` on a host whose native guest arch is `native`: the in-process launcher when they are
 * equal, an emulator host otherwise, NULL when none exists yet. */
struct dmac_engine {
	const char *path;  // under the engines dir
	const char *dyld;  // launcher only: the guest dyld it starts, under the engines dir; NULL for an emulator host
	const char *mode;  // fex_host's --mode, or NULL
	const char *build; // the command that builds it, NULL when no script does on this host yet
};
const struct dmac_engine *dmac_engine_for(enum dmac_arch native, enum dmac_arch guest);

/* The slice's own Mach-O header must be the one its fat row promised. Returns 0 or 66. */
int dmac_check_slice(struct dmac_choice *c, const uint8_t *slice_hdr, size_t len);

/* Whether an engine file, by its first bytes, is what will run: a Mach-O file (thin or fat) must hold a slice of `want`.
 * Anything else is refused, except a `#!` script when not `macho_only` (the host tool the kernel runs; the guest dyld
 * is mapped by the launcher and must be Mach-O). Returns 0 or 67, with a message saying what the file contains, or why its
 * slice of `want` is unusable. */
int dmac_engine_check(const uint8_t *hdr, size_t len, uint64_t file_size, enum dmac_arch want, int macho_only, struct dmac_choice *c);

#endif
