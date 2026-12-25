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
 * A fat file also needs dmac_check_slice() on the chosen slice's own bytes. */
int dmac_pick(const uint8_t *hdr, size_t len, uint64_t file_size, enum dmac_arch forced, struct dmac_choice *out);

/* The slice's own Mach-O header must be the one its fat row promised. Returns 0 or 66. */
int dmac_check_slice(struct dmac_choice *c, const uint8_t *slice_hdr, size_t len);

#endif
