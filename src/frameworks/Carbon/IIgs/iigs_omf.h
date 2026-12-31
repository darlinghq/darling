// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Load files of the Apple IIgs in the object module format (GS/OS Reference, appendix F), and the work of the System Loader that
// needs no other part of the system: placing, relocating and unloading segments.
#ifndef IIGS_OMF_H
#define IIGS_OMF_H

#include "iigs_memory_manager.h"

/* GUESS: where the jump-table entry of a segment that is not in memory goes to. The address is ours, in the page of the system's
 * vectors that native code answers; Apple's manuals name no address for it.
 */
#define IIGS_JUMP_LOAD_VECTOR 0xe101f8u

enum iigs_omf_kind {
	IIGS_OMF_CODE = 0, IIGS_OMF_DATA = 1, IIGS_OMF_JUMP_TABLE = 2,
	IIGS_OMF_PATHNAME = 4, IIGS_OMF_DICTIONARY = 8, IIGS_OMF_INIT = 0x10,
	IIGS_OMF_DP_STACK = 0x12, IIGS_OMF_TYPE = 0x1f,
	IIGS_OMF_BANK_RELATIVE = 0x0100, IIGS_OMF_SKIP = 0x0200, IIGS_OMF_RELOAD = 0x0400,
	IIGS_OMF_ABSOLUTE_BANK = 0x0800, IIGS_OMF_NO_SPECIAL = 0x1000,
	IIGS_OMF_POSITION_INDEPENDENT = 0x2000, IIGS_OMF_PRIVATE = 0x4000, IIGS_OMF_DYNAMIC = 0x8000
};

struct iigs_omf;
struct iigs_omf_segment {
	uint32_t size, origin, bank_size, alignment, entry, initialized, jump_offset;
	uint16_t number, kind;
	uint8_t version, revision;
	char name[256];
	bool express;
};
struct iigs_omf_error {
	size_t offset;
	const char *message;
	uint16_t code; /* the error of the System Loader for a file that it does not take, or 0 */
};
struct iigs_omf *iigs_omf_parse(const uint8_t *bytes, size_t length, struct iigs_omf_error *error);
void iigs_omf_free(struct iigs_omf *file);
size_t iigs_omf_count(const struct iigs_omf *file);
const struct iigs_omf_segment *iigs_omf_segment(const struct iigs_omf *file, size_t index);
uint32_t iigs_omf_literal_size(const struct iigs_omf *file, size_t index, uint32_t offset);

struct iigs_loaded_segment {
	uint32_t address, handle;
	bool materialized;
};
/* The host supplies authorized libraries and keeps resolved addresses resident. */
struct iigs_omf_libraries {
	void *context;
	bool (*resolve)(void *context, uint16_t file, uint16_t segment, uint32_t offset, uint32_t *target);
};

struct iigs_omf_image {
	struct iigs_loaded_segment *segments;
	size_t count;
	uint32_t entry, stack_handle;
	uint16_t direct_page, stack, owner;
	const struct iigs_omf *file;
	struct iigs_omf_libraries libraries;
};
bool iigs_omf_load(const struct iigs_omf *file, struct iigs_mm *mm, uint16_t owner,
	struct iigs_omf_image *image, struct iigs_omf_error *error);
bool iigs_omf_load_resolved(const struct iigs_omf *file, struct iigs_mm *mm, uint16_t owner,
	struct iigs_omf_libraries libraries, struct iigs_omf_image *image, struct iigs_omf_error *error);
/* The parsed file must outlive the image. Segment indices are zero-based. */
bool iigs_omf_load_segment(struct iigs_mm *mm, struct iigs_omf_image *image, size_t index,
	struct iigs_omf_error *error);
bool iigs_omf_unload_segment(struct iigs_mm *mm, struct iigs_omf_image *image, size_t index);
/* Make the block of a segment purgeable. The segment has to be loaded again, also if the block is still there. */
void iigs_omf_release_segment(struct iigs_mm *mm, struct iigs_omf_image *image, size_t index);
void iigs_omf_unload(struct iigs_mm *mm, struct iigs_omf_image *image);

/* The steps of iigs_omf_load_resolved, for a launch that runs initialization segments between them */
/* attributes are more attributes for the blocks of the segments, except the direct page. */
bool iigs_omf_prepare(const struct iigs_omf *file, struct iigs_mm *mm, uint16_t owner, uint16_t attributes,
	struct iigs_omf_image *image, struct iigs_omf_error *error);
/* A program without a direct-page/stack segment gets 4 KB for it when it starts. */
bool iigs_omf_default_stack(struct iigs_mm *mm, struct iigs_omf_image *image, struct iigs_omf_error *error);
bool iigs_omf_materialize_static(struct iigs_mm *mm, struct iigs_omf_image *image, size_t index,
	struct iigs_omf_error *error);
bool iigs_omf_jump(struct iigs_mm *mm, struct iigs_omf_image *image,
	uint32_t instruction, uint32_t *target, struct iigs_omf_error *error);

#endif
