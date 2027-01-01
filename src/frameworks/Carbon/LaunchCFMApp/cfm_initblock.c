/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_initblock.h"

#include <string.h>

static void put32(uint8_t *b, size_t offset, uint32_t v)
{
	b += offset;
	b[0] = (uint8_t)(v >> 24); b[1] = (uint8_t)(v >> 16); b[2] = (uint8_t)(v >> 8); b[3] = (uint8_t)v;
}

void cfm_init_block_fill(uint8_t *b, uint32_t at, uint32_t container, uint32_t container_length, const char *name)
{
	size_t n = strlen(name);

	if (n > CFM_INIT_NAME_MAX)
		n = CFM_INIT_NAME_MAX;
	memset(b, 0, CFM_INIT_BLOCK_AREA);
	put32(b, offsetof(struct cfm_init_block, context_id), 1);
	put32(b, offsetof(struct cfm_init_block, closure_id), 1);
	put32(b, offsetof(struct cfm_init_block, connection_id), 1);
	put32(b, offsetof(struct cfm_init_block, where), CFM_WHERE_IN_MEMORY);
	put32(b, offsetof(struct cfm_init_block, location.memory.address), container);
	put32(b, offsetof(struct cfm_init_block, location.memory.length), container_length);
	/* in_place is a byte that stays 0: the container is not the fragment's own memory */
	put32(b, offsetof(struct cfm_init_block, lib_name), at + CFM_INIT_BLOCK_SIZE);
	b[CFM_INIT_BLOCK_SIZE] = (uint8_t)n;
	memcpy(b + CFM_INIT_BLOCK_SIZE + 1, name, n);
}

/* Inside Macintosh: PowerPC System Software, chapter 3, Disk Location Record. */
void cfm_init_block_disk(uint8_t *b, uint32_t file_spec, uint32_t offset, uint32_t length)
{
	put32(b, offsetof(struct cfm_init_block, where), CFM_WHERE_ON_DISK_FLAT);
	put32(b, offsetof(struct cfm_init_block, location.disk.file_spec), file_spec);
	put32(b, offsetof(struct cfm_init_block, location.disk.offset), offset);
	put32(b, offsetof(struct cfm_init_block, location.disk.length), length);
}
