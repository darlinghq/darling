// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_omf.h"

#include <stdlib.h>
#include <string.h>

#define OMF_FILE_LIMIT 0x4000000u
#define OMF_PATCH_LIMIT 0x1000000u

struct literal {
	uint32_t offset, size, source;
};

struct relocation {
	uint32_t patch, target;
	uint16_t file, segment;
	uint8_t size, shift;
};

struct segment {
	struct iigs_omf_segment info;
	size_t offset;
	size_t literals, literal_capacity, patches, patch_capacity;
	struct literal *literal;
	struct relocation *patch;
};

struct iigs_omf {
	uint8_t *bytes;
	size_t count, capacity;
	struct segment *segments;
};

struct reader {
	const uint8_t *bytes;
	size_t position, end;
	struct iigs_omf_error *error;
};

static bool fail(struct iigs_omf_error *error, size_t offset, const char *message)
{
	if (error)
		*error = (struct iigs_omf_error){.offset = offset, .message = message};
	return false;
}

static bool room(const struct reader *r, size_t length)
{
	return length <= r->end - r->position;
}

static uint32_t take(struct reader *r, unsigned size)
{
	uint32_t value = iigs_read(r->bytes + r->position, size);
	r->position += size;
	return value;
}

/* GS/OS Reference, chapter 8, LoadSegNum: these three have errors of their own. */
static bool refuse(struct iigs_omf_error *error, size_t offset, const char *message, uint16_t code)
{
	if (error)
		*error = (struct iigs_omf_error){offset, message, code};
	return false;
}

static void *grow(void *old, size_t used, size_t *capacity, size_t element)
{
	if (used < *capacity)
		return old;
	size_t next = *capacity ? *capacity * 2 : 4;
	if (next > SIZE_MAX / element)
		return NULL;
	void *pointer = realloc(old, next * element);
	if (pointer)
		*capacity = next;
	return pointer;
}

static bool known_kind(unsigned kind)
{
	switch (kind) {
	case IIGS_OMF_CODE: case IIGS_OMF_DATA: case IIGS_OMF_JUMP_TABLE:
	case IIGS_OMF_PATHNAME: case IIGS_OMF_DICTIONARY: case IIGS_OMF_INIT:
	case IIGS_OMF_DP_STACK:
		return true;
	default:
		return false;
	}
}

static bool header(struct reader *r, struct segment *segment, size_t number)
{
	size_t base = r->position;
	segment->offset = base;
	/* GS/OS Reference, Appendix F, Segment Header and Figure F-2. */
	if (!room(r, 44))
		return fail(r->error, base, "truncated segment header");
	const uint8_t *p = r->bytes + base;
	uint8_t version = p[15];
	if (version != 1 && version != 2)
		return refuse(r->error, base + 15, "unsupported OMF version", 0x1102);
	uint64_t length = iigs_read(p, 4);
	/* GUESS: the GS/OS Reference (appendix F) and the ProDOS 16 Reference (appendix D) leave out the header of version 1.
	 * Its first field is taken as a count of 512-byte blocks, and KIND as one byte at $0C, as version 1 files have them.
	 */
	if (version == 1)
		length *= 512;
	size_t available = r->end - base;
	if (length < 55 || (length > available &&
		(version == 2 || length - available >= 512)))
		return fail(r->error, base, "invalid segment file length");
	/* QUIRK: the last block of a version 1 file may be cut off after its END record, though the header counts whole blocks.
	 * Not documented. Evidence: load files of version 1 that end so (observation of files; the loader itself was not observed).
	 * Test: iigs_omf_compat, v1-short.omf.
	 */
	if (length > available)
		length = available;
	r->end = base + (size_t)length;
	struct iigs_omf_segment *s = &segment->info;
	s->version = version;
	/* GUESS: Figure F-2 does not identify a revision byte. Use the byte after NUMSEX. */
	s->revision = version == 2 ? p[33] : 0;
	s->size = iigs_read(p + 8, 4);
	s->bank_size = iigs_read(p + 16, 4);
	/* GS/OS Reference, Appendix F, Table F-2, puts v2 attributes in the high byte.
	 * QUIRK: bits 5 to 7 of KIND, where version 1 had its attributes, are ignored in a version 2 header instead of refused.
	 * Not documented. Evidence: load files of version 2 that have them (observation of files; the loader itself was not
	 * observed). Test: iigs_omf_compat, v2-flags.omf.
	 */
	s->kind = version == 2 ? (uint16_t)(iigs_read(p + 20, 2) & 0xff1f) :
		(uint16_t)((p[12] & 0x1f) | ((p[12] & 0xe0) << 8));
	s->origin = iigs_read(p + 24, 4);
	s->alignment = iigs_read(p + 28, 4);
	s->number = (uint16_t)iigs_read(p + 34, 2);
	s->entry = iigs_read(p + 36, 4);
	uint32_t reserved = iigs_read(p + 4, 4);
	uint32_t name_offset = iigs_read(p + 40, 2);
	uint32_t body_offset = iigs_read(p + 42, 2);

	if (p[14] != 4 || p[32] != 0)
		return refuse(r->error, base, "numbers of another machine", 0x110b);
	if (s->number != number)
		return refuse(r->error, base + 34, "segment number out of sequence", 0x1109);
	if ((version == 2 && p[33] > 1) || s->bank_size > 0x10000 || s->alignment > 0x10000 ||
		(version == 2 && (s->alignment & (s->alignment - 1)) != 0) ||
		(version == 1 && (s->alignment & 1)) ||
		!known_kind(s->kind & IIGS_OMF_TYPE) ||
		s->size > IIGS_RAM_SIZE || reserved > s->size ||
		(s->size ? s->entry >= s->size : s->entry != 0) ||
		(s->bank_size && s->size > s->bank_size) ||
		s->origin >= ((s->kind & IIGS_OMF_BANK_RELATIVE) ? 0x10000u : IIGS_RAM_SIZE) ||
		((s->kind & IIGS_OMF_ABSOLUTE_BANK) && (s->kind & IIGS_OMF_BANK_RELATIVE)))
		return fail(r->error, base, "invalid segment header fields");
	if (name_offset < 44 || body_offset >= length || body_offset < name_offset + 10)
		return fail(r->error, base + 40, "invalid segment displacements");
	uint32_t n = name_offset + 10;
	uint32_t name_size = p[13];
	if (!name_size) {
		if (n == body_offset)
			return fail(r->error, base + n, "missing segment name length");
		name_size = p[n++];
	}
	if (name_size > body_offset - n)
		return fail(r->error, base + n, "truncated segment name");
	memcpy(s->name, p + n, name_size);
	while (name_size && s->name[name_size - 1] == ' ')
		s->name[--name_size] = 0;
	/* IIgs Technical Note 66, ExpressLoad Philosophy. */
	s->express = number == 1 && (s->kind & (IIGS_OMF_DYNAMIC | IIGS_OMF_TYPE)) ==
		(IIGS_OMF_DYNAMIC | IIGS_OMF_DATA) &&
		((name_size == 11 && memcmp(s->name, "ExpressLoad", 11) == 0) ||
		 (name_size == 12 && memcmp(s->name, "~ExpressLoad", 12) == 0));
	r->position = base + body_offset;
	return true;
}

static uint8_t original_byte(const struct reader *r, const struct segment *s, uint32_t address)
{
	size_t lower = 0, upper = s->literals;
	while (lower < upper) {
		size_t middle = lower + (upper - lower) / 2;
		const struct literal *part = &s->literal[middle];
		if (address < part->offset)
			upper = middle;
		else if (address - part->offset >= part->size)
			lower = middle + 1;
		else
			return r->bytes[part->source + address - part->offset];
	}
	return 0;
}

static uint32_t original(const struct reader *r, const struct segment *s, uint32_t address, unsigned size)
{
	uint32_t value = 0;
	for (unsigned i = 0; i < size; ++i)
		value |= (uint32_t)original_byte(r, s, address + i) << (i * 8);
	return value;
}

static bool patch(struct reader *r, struct segment *s, struct relocation entry, size_t *budget)
{
	if (!entry.size || entry.size > 4 || entry.patch > s->info.size ||
		entry.size > s->info.size - entry.patch || !entry.file || !entry.segment)
		return fail(r->error, r->position, "invalid relocation");
	if (!*budget)
		return fail(r->error, r->position, "too many relocations");
	struct relocation *entries = grow(s->patch, s->patches, &s->patch_capacity, sizeof(*entries));
	if (!entries)
		return fail(r->error, r->position, "cannot allocate relocation list");
	s->patch = entries;
	s->patch[s->patches++] = entry;
	--*budget;
	return true;
}

static bool super_record(struct reader *r, struct segment *s, size_t *budget)
{
	/* GS/OS Reference, Appendix F, Segment Body, SUPER. */
	if (!room(r, 4))
		return fail(r->error, r->position, "truncated SUPER length");
	uint32_t length = take(r, 4);
	if (length < 3 || !room(r, length))
		return fail(r->error, r->position, "invalid SUPER length");
	struct reader sub = *r;
	sub.end = r->position + length;
	unsigned type = take(&sub, 1);
	if (type > 37)
		return fail(r->error, sub.position - 1, "invalid SUPER type");
	uint32_t page = 0;
	while (sub.position < sub.end) {
		unsigned count = take(&sub, 1);
		if (count & 0x80) {
			page += count & 0x7f;
			if ((count & 0x7f) == 0 || page > 255)
				return fail(r->error, sub.position - 1, "invalid SUPER page skip");
			continue;
		}
		++count;
		if (page > 255 || !room(&sub, count))
			return fail(r->error, sub.position - 1, "invalid SUPER patch list");
		for (unsigned i = 0; i < count; ++i) {
			struct relocation entry = {
				.patch = (page << 8) | take(&sub, 1), .file = 1,
				.segment = s->info.number, .size = 2,
			};
			if (type > 0 && type < 14)
				entry.size = 3;
			if (entry.patch > s->info.initialized ||
				entry.size > s->info.initialized - entry.patch)
				return fail(r->error, sub.position - 1, "SUPER patch lies outside initialized data");
			entry.target = original(r, s, entry.patch, 2);
			if (type >= 2 && type < 14) {
				entry.file = (uint16_t)(type - 1);
				entry.segment = original_byte(r, s, entry.patch + 2);
			} else if (type >= 14 && type < 26) {
				entry.segment = (uint16_t)(type - 13);
			} else if (type >= 26) {
				entry.segment = (uint16_t)(type - 25);
				entry.shift = 0xf0;
			}
			if (!patch(&sub, s, entry, budget))
				return false;
		}
		++page;
	}
	r->position = sub.end;
	return true;
}

static bool relocation(struct reader *r, struct segment *s, uint32_t opcode, size_t *budget)
{
	/* GS/OS Reference, Appendix F, RELOC, INTERSEG, cRELOC and cINTERSEG. */
	bool compressed = opcode >= 0xf5;
	bool inter = opcode == 0xe3 || opcode == 0xf6;
	unsigned width = compressed ? 2 : 4;
	unsigned extra = inter ? (compressed ? 1 : 4) : 0;
	if (!room(r, 2 + width * 2 + extra))
		return fail(r->error, r->position, "truncated relocation");
	struct relocation entry = { .file = 1, .segment = s->info.number };
	entry.size = (uint8_t)take(r, 1);
	entry.shift = (uint8_t)take(r, 1);
	entry.patch = take(r, width);
	if (inter) {
		if (!compressed)
			entry.file = (uint16_t)take(r, 2);
		entry.segment = (uint16_t)take(r, compressed ? 1 : 2);
	}
	entry.target = take(r, width);
	return patch(r, s, entry, budget);
}

static bool body(struct reader *r, struct segment *s, size_t *budget)
{
	uint32_t produced = 0;
	uint32_t expected = s->info.size - iigs_read(r->bytes + s->offset + 4, 4);
	bool dictionary = false;
	while (room(r, 1)) {
		uint32_t record = take(r, 1);
		if (!record) {
			if (produced != expected)
				return fail(r->error, r->position - 1, "segment data does not match LENGTH");
			/* GS/OS Reference, Appendix F, and ProDOS 16 Reference, Appendix D, Record Codes.
			 * END finishes records. The header count locates the next segment.
			 */
			r->position = r->end;
			return true;
		}
		if (record == 0xf1 || record == 0xf2) {
			if (dictionary || !room(r, 4))
				return fail(r->error, r->position - 1, "misplaced or truncated data record");
			uint32_t count = take(r, 4);
			if (count > expected - produced)
				return fail(r->error, r->position, "data record exceeds segment LENGTH");
			if (record == 0xf2) {
				if (!room(r, count))
					return fail(r->error, r->position, "truncated LCONST data");
				if (count) {
					struct literal *literals = grow(s->literal, s->literals,
						&s->literal_capacity, sizeof(*literals));
					if (!literals)
						return fail(r->error, r->position, "cannot allocate literal list");
					s->literal = literals;
					s->literal[s->literals++] = (struct literal){produced, count, (uint32_t)r->position};
					s->info.initialized = produced + count;
				}
				r->position += count;
			}
			produced += count;
		} else {
			dictionary = true;
			switch (record) {
			case 0xe2: case 0xe3: case 0xf5: case 0xf6:
				if (!relocation(r, s, record, budget))
					return false;
				break;
			case 0xf7:
				if (!super_record(r, s, budget))
					return false;
				break;
			case 0xf4: {
				/* GS/OS Reference, Appendix F, Run-Time Library Files and ENTRY. */
				if ((s->info.kind & IIGS_OMF_TYPE) != IIGS_OMF_DICTIONARY || !room(r, 6))
					return fail(r->error, r->position - 1, "invalid library ENTRY record");
				struct relocation entry = { .file = 1 };
				entry.segment = (uint16_t)take(r, 2);
				entry.target = take(r, 4);
				unsigned label = r->bytes[s->offset + 13];
				if (!label && room(r, 1))
					label = take(r, 1);
				if (!label || !room(r, label))
					return fail(r->error, r->position, "truncated library ENTRY label");
				r->position += label;
				/* Retain the target for cross-segment validation, without creating a patch. */
				entry.size = 0;
				if (!*budget || !entry.segment)
					return fail(r->error, r->position, "invalid library ENTRY target");
				struct relocation *entries = grow(s->patch, s->patches, &s->patch_capacity, sizeof(*entries));
				if (!entries)
					return fail(r->error, r->position, "cannot allocate library entry list");
				s->patch = entries;
				s->patch[s->patches++] = entry;
				--*budget;
				break;
			}
			default:
				return fail(r->error, r->position - 1, "unsupported load record");
			}
		}
	}
	return fail(r->error, r->position, "missing END record");
}

static bool excluded(const struct segment *s)
{
	return s->info.express || (s->info.kind & IIGS_OMF_SKIP) != 0;
}

static bool valid_target(const struct iigs_omf *file, uint16_t number, uint32_t offset, bool one_past)
{
	if (number == 0 || number > file->count)
		return false;
	const struct segment *target = &file->segments[number - 1];
	return !excluded(target) && target->info.size &&
		(offset < target->info.size || (one_past && offset == target->info.size));
}

static bool dynamic(const struct segment *s)
{
	unsigned type = s->info.kind & IIGS_OMF_TYPE;
	return (s->info.kind & IIGS_OMF_DYNAMIC) &&
		(type == IIGS_OMF_CODE || type == IIGS_OMF_DATA);
}

static bool validate_pathnames(struct reader *r, const struct segment *s)
{
	/* GS/OS Reference, Appendix F, Pathname Segment. */
	uint32_t offset = 0;
	uint64_t seen[1024] = {0};
	while (s->info.size - offset >= 2) {
		uint32_t file_number = original(r, s, offset, 2);
		if (!file_number)
			return true;
		uint64_t bit = UINT64_C(1) << (file_number & 63);
		if (seen[file_number >> 6] & bit)
			return fail(r->error, s->offset, "duplicate pathname file number");
		seen[file_number >> 6] |= bit;
		if (s->info.size - offset < 11)
			break;
		uint32_t length = original_byte(r, s, offset + 10);
		if (length > s->info.size - offset - 11)
			break;
		offset += 11 + length;
	}
	return fail(r->error, s->offset, "truncated pathname table");
}

static bool validate(struct reader *r, struct iigs_omf *file)
{
	for (size_t i = 0; i < file->count; ++i) {
		struct segment *s = &file->segments[i];
		if (excluded(s))
			continue;
		for (size_t j = 0; j < s->patches; ++j) {
			const struct relocation *entry = &s->patch[j];
			if (entry->file != 1)
				continue;
			if (!valid_target(file, entry->segment, entry->target, true))
				return fail(r->error, s->offset, "relocation target outside load segments");
			/* GS/OS Reference, Loading Program Files, References to Dynamic Segments. */
			if (entry->size && entry->segment != s->info.number &&
				dynamic(&file->segments[entry->segment - 1]))
				return fail(r->error, s->offset, "direct relocation to a dynamic segment");
			if ((s->info.kind & IIGS_OMF_TYPE) == IIGS_OMF_INIT && entry->segment > s->info.number)
				return fail(r->error, s->offset, "initialization segment references a later segment");
		}
		if ((s->info.kind & IIGS_OMF_TYPE) == IIGS_OMF_PATHNAME && !validate_pathnames(r, s))
			return false;
		if ((s->info.kind & IIGS_OMF_TYPE) != IIGS_OMF_JUMP_TABLE)
			continue;
		/* GS/OS Reference, Appendix F, Jump-Table Segment. */
		bool prefix = s->info.size >= 12 && !original(r, s, 0, 4) && !original(r, s, 4, 4);
		if (!prefix && s->info.revision == 0)
			return fail(r->error, s->offset, "missing jump-table prefix");
		s->info.jump_offset = prefix ? 8u : 0u;
		uint32_t offset = s->info.jump_offset;
		while (offset <= s->info.size && s->info.size - offset >= 4) {
			uint32_t file_number = original(r, s, offset + 2, 2);
			if (!file_number)
				break;
			if (s->info.size - offset < 14)
				return fail(r->error, s->offset, "truncated jump-table entry");
			uint16_t number = (uint16_t)original(r, s, offset + 4, 2);
			uint32_t target = original(r, s, offset + 6, 4);
			if (!number || (file_number == 1 && !valid_target(file, number, target, false)))
				return fail(r->error, s->offset, "invalid jump-table target");
			offset += 14;
		}
		if (offset > s->info.size || s->info.size - offset < 4)
			return fail(r->error, s->offset, "missing jump-table terminator");
	}
	return true;
}

struct iigs_omf *iigs_omf_parse(const uint8_t *bytes, size_t length, struct iigs_omf_error *error)
{
	if (error)
		*error = (struct iigs_omf_error){0};
	if (!bytes || !length || length > OMF_FILE_LIMIT) {
		fail(error, 0, "invalid load file size");
		return NULL;
	}
	struct iigs_omf *file = calloc(1, sizeof(*file));
	if (file)
		file->bytes = malloc(length);
	if (!file || !file->bytes) {
		iigs_omf_free(file);
		fail(error, 0, "cannot allocate load file");
		return NULL;
	}
	memcpy(file->bytes, bytes, length);
	struct reader r = { .bytes = file->bytes, .end = length, .error = error };
	size_t budget = OMF_PATCH_LIMIT;
	while (r.position < length) {
		if (file->count == UINT16_MAX) {
			fail(error, r.position, "too many segments");
			goto invalid;
		}
		struct segment *segments = grow(file->segments, file->count, &file->capacity, sizeof(*segments));
		if (!segments) {
			fail(error, r.position, "cannot allocate segment list");
			goto invalid;
		}
		file->segments = segments;
		struct segment *s = &segments[file->count++];
		*s = (struct segment){0};
		r.end = length;
		if (!header(&r, s, file->count) || !body(&r, s, &budget))
			goto invalid;
	}
	if (validate(&r, file))
		return file;
invalid:
	iigs_omf_free(file);
	return NULL;
}

void iigs_omf_free(struct iigs_omf *file)
{
	if (!file)
		return;
	for (size_t i = 0; i < file->count; ++i) {
		free(file->segments[i].literal);
		free(file->segments[i].patch);
	}
	free(file->segments);
	free(file->bytes);
	free(file);
}

size_t iigs_omf_count(const struct iigs_omf *file)
{
	return file->count;
}

const struct iigs_omf_segment *iigs_omf_segment(const struct iigs_omf *file, size_t index)
{
	return index < file->count ? &file->segments[index].info : NULL;
}

uint32_t iigs_omf_literal_size(const struct iigs_omf *file, size_t index, uint32_t offset)
{
	if (index >= file->count)
		return 0;
	const struct segment *s = &file->segments[index];
	size_t lower = 0, upper = s->literals;
	while (lower < upper) {
		size_t middle = lower + (upper - lower) / 2;
		const struct literal *part = &s->literal[middle];
		if (offset < part->offset)
			upper = middle;
		else if (offset - part->offset >= part->size)
			lower = middle + 1;
		else
			return part->size - (offset - part->offset);
	}
	return 0;
}

static uint16_t place(struct iigs_mm *mm, const struct iigs_omf_segment *s, uint16_t owner, uint16_t attributes, uint32_t *handle)
{
	uint16_t attrs = IIGS_MM_LOCKED | attributes;
	struct iigs_mm_placement limits = { .upper = IIGS_RAM_SIZE, .bank_size = s->bank_size };
	uint32_t origin = s->origin;
	/* GS/OS Reference, Appendix F, Segment Types and Segment Header. */
	if (!(s->kind & IIGS_OMF_POSITION_INDEPENDENT))
		attrs |= IIGS_MM_FIXED;
	if (s->kind & IIGS_OMF_NO_SPECIAL)
		attrs |= IIGS_MM_NO_SPECIAL;
	if (s->kind & IIGS_OMF_DYNAMIC)
		attrs |= IIGS_MM_PURGE;
	if (s->alignment)
		limits.alignment = s->alignment <= 256 ? 256u : 0x10000u;
	if (s->version == 1 && s->bank_size && s->bank_size != 0x10000) {
		/* ProDOS 16 Reference, Appendix D, Page-Aligned and Bank-Aligned Segments. */
		uint32_t alignment = s->bank_size <= 256 ? 256u : 0x10000u;
		if (alignment > limits.alignment)
			limits.alignment = alignment;
		limits.bank_size = 0x10000;
	}
	if ((s->kind & IIGS_OMF_TYPE) == IIGS_OMF_DP_STACK) {
		limits.upper = 0xc000;
		/* ProDOS 16 Reference, Introduction to the System Loader, Table 14-1. */
		attrs |= IIGS_MM_BANK | IIGS_MM_PAGE;
		if (origin)
			attrs |= IIGS_MM_ADDRESS;
	} else if (s->kind & IIGS_OMF_ABSOLUTE_BANK) {
		attrs |= IIGS_MM_BANK;
		/* GUESS: accept both an unshifted bank and a bank-byte address. */
		if (origin < 256)
			origin <<= 16;
	} else if (s->kind & IIGS_OMF_BANK_RELATIVE) {
		limits.bank_relative = true;
	} else if (origin) {
		attrs |= IIGS_MM_ADDRESS;
	}
	return iigs_mm_place(mm, s->size, owner, attrs, origin, limits, handle);
}

static uint32_t shift_address(uint32_t value, uint8_t shift)
{
	if (shift < 32)
		return value << shift;
	if (shift > 224)
		return value >> (256u - shift);
	return 0;
}

static bool resolve_library(const struct iigs_omf_image *image, uint16_t file,
	uint16_t segment, uint32_t offset, uint32_t *target)
{
	return image->libraries.resolve &&
		image->libraries.resolve(image->libraries.context, file, segment, offset, target) &&
		iigs_range(*target, 1);
}

static bool materialize(struct iigs_mm *mm, const struct iigs_omf_image *image, size_t i,
	struct iigs_omf_error *error)
{
	const struct iigs_omf *file = image->file;
	const struct segment *s = &file->segments[i];
	const struct iigs_loaded_segment *loaded = &image->segments[i];
	uint8_t *dest = iigs_mm_ram(mm) + loaded->address;
	memset(dest, 0, s->info.size);
	for (size_t j = 0; j < s->literals; ++j) {
		const struct literal *part = &s->literal[j];
		memcpy(dest + part->offset, file->bytes + part->source, part->size);
	}
	for (size_t j = 0; j < s->patches; ++j) {
		const struct relocation *entry = &s->patch[j];
		uint32_t target;
		if (entry->file == 1) {
			uint32_t base = image->segments[entry->segment - 1].address;
			if (!base)
				return fail(error, s->offset, "relocation references an unloaded segment");
			target = base + entry->target;
		} else if (!resolve_library(image, entry->file, entry->segment, entry->target, &target)) {
			return fail(error, s->offset, "relocation requires a run-time library");
		}
		iigs_write(dest + entry->patch, entry->size, shift_address(target, entry->shift));
	}
	return true;
}

static void patch_jumps(struct iigs_mm *mm, const struct iigs_omf_image *image, uint16_t only)
{
	struct reader r = { .bytes = image->file->bytes };
	for (size_t i = 0; i < image->count; ++i) {
		const struct segment *s = &image->file->segments[i];
		uint32_t address = image->segments[i].address;
		if (!address || !image->segments[i].materialized ||
			(s->info.kind & IIGS_OMF_TYPE) != IIGS_OMF_JUMP_TABLE)
			continue;
		uint8_t *dest = iigs_mm_ram(mm) + address;
		for (uint32_t offset = s->info.jump_offset; original(&r, s, offset + 2, 2); offset += 14) {
			uint32_t file_number = original(&r, s, offset + 2, 2);
			uint16_t number = (uint16_t)original(&r, s, offset + 4, 2);
			if (only && (file_number != 1 || number != only))
				continue;
			uint32_t base = file_number == 1 ? image->segments[number - 1].address : 0;
			iigs_write(dest + offset, 2, image->owner);
			dest[offset + 10] = base ? 0x5c : 0x22;
			uint32_t target = base ? base + original(&r, s, offset + 6, 4) : IIGS_JUMP_LOAD_VECTOR;
			iigs_write(dest + offset + 11, 3, target);
		}
	}
}

bool iigs_omf_load_segment(struct iigs_mm *mm, struct iigs_omf_image *image, size_t index,
	struct iigs_omf_error *error)
{
	if (error)
		*error = (struct iigs_omf_error){0};
	if (!image->file || index >= image->count)
		return fail(error, 0, "invalid load-segment index");
	const struct segment *s = &image->file->segments[index];
	struct iigs_loaded_segment *loaded = &image->segments[index];
	struct iigs_mm_block block;
	if (loaded->materialized && loaded->handle &&
		iigs_mm_info(mm, loaded->handle, &block) && block.address)
		return true;
	if (excluded(s) || !s->info.size || !dynamic(s))
		return fail(error, s->offset, "segment cannot be dynamically loaded");
	if (loaded->handle)
		(void)iigs_mm_dispose(mm, loaded->handle);
	*loaded = (struct iigs_loaded_segment){0};
	if (place(mm, &s->info, image->owner, 0, &loaded->handle) ||
		!iigs_mm_info(mm, loaded->handle, &block))
		return fail(error, s->offset, "cannot place dynamic segment");
	loaded->address = block.address;
	if (!materialize(mm, image, index, error)) {
		(void)iigs_omf_unload_segment(mm, image, index);
		return false;
	}
	loaded->materialized = true;
	patch_jumps(mm, image, s->info.number);
	return true;
}

bool iigs_omf_unload_segment(struct iigs_mm *mm, struct iigs_omf_image *image, size_t index)
{
	if (!image->file || index >= image->count || !dynamic(&image->file->segments[index]))
		return false;
	struct iigs_loaded_segment *loaded = &image->segments[index];
	if (loaded->handle)
		(void)iigs_mm_dispose(mm, loaded->handle);
	*loaded = (struct iigs_loaded_segment){0};
	patch_jumps(mm, image, (uint16_t)(index + 1));
	return true;
}

void iigs_omf_release_segment(struct iigs_mm *mm, struct iigs_omf_image *image, size_t index)
{
	struct iigs_loaded_segment *loaded = &image->segments[index];
	const uint32_t purge[] = {3, loaded->handle};
	uint32_t unused;
	(void)iigs_mm_call(mm, 0x22, 0, &loaded->handle, &unused); /* HUnlock */
	(void)iigs_mm_call(mm, 0x24, 0, purge, &unused);           /* SetPurge */
	loaded->materialized = false;
	if (dynamic(&image->file->segments[index])) {
		loaded->address = 0;
		patch_jumps(mm, image, (uint16_t)(index + 1));
	}
}

bool iigs_omf_jump(struct iigs_mm *mm, struct iigs_omf_image *image,
	uint32_t instruction, uint32_t *target, struct iigs_omf_error *error)
{
	if (!image || !image->file)
		return fail(error, 0, "no load image is attached");
	struct reader r = { .bytes = image->file->bytes };
	for (size_t i = 0; i < image->count; ++i) {
		const struct segment *s = &image->file->segments[i];
		uint32_t base = image->segments[i].address;
		if (!base || !image->segments[i].materialized || instruction < base ||
			instruction - base >= s->info.size ||
			(s->info.kind & IIGS_OMF_TYPE) != IIGS_OMF_JUMP_TABLE)
			continue;
		uint32_t offset = instruction - base;
		uint32_t start = s->info.jump_offset + 10;
		if (offset < start || (offset - start) % 14 != 0 || s->info.size - offset < 4)
			break;
		/* Match the guest return address against a parsed jump-table entry. */
		for (uint32_t prior = s->info.jump_offset; prior + 10 <= offset; prior += 14) {
			if (!original(&r, s, prior + 2, 2))
				return fail(error, s->offset, "instruction is after the jump-table terminator");
		}
		uint16_t referenced = (uint16_t)original(&r, s, offset - 8, 2);
		uint16_t number = (uint16_t)original(&r, s, offset - 6, 2);
		uint32_t addend = original(&r, s, offset - 4, 4);
		if (referenced == 1) {
			if (!iigs_omf_load_segment(mm, image, number - 1, error))
				return false;
			*target = image->segments[number - 1].address + addend;
		} else {
			if (!resolve_library(image, referenced, number, addend, target))
				return fail(error, s->offset, "jump table requires a run-time library");
			uint8_t *jump = iigs_mm_ram(mm) + instruction;
			jump[0] = 0x5c;
			iigs_write(jump + 1, 3, *target);
		}
		return true;
	}
	return fail(error, 0, "caller is not a jump-table entry");
}

bool iigs_omf_prepare(const struct iigs_omf *file, struct iigs_mm *mm, uint16_t owner, uint16_t attributes,
	struct iigs_omf_image *image, struct iigs_omf_error *error)
{
	if (error)
		*error = (struct iigs_omf_error){0};
	*image = (struct iigs_omf_image){ .file = file, .owner = owner };
	image->segments = calloc(file->count, sizeof(*image->segments));
	if (!image->segments) {
		*image = (struct iigs_omf_image){0};
		return fail(error, 0, "cannot allocate segment locations");
	}
	image->count = file->count;
	/* Place constrained segments first so unrestricted segments cannot claim their addresses. */
	for (unsigned pass = 0; pass < 3; ++pass) {
		for (size_t i = 0; i < file->count; ++i) {
			const struct segment *s = &file->segments[i];
			unsigned kind = s->info.kind & IIGS_OMF_TYPE;
			bool exact = s->info.origin && !(s->info.kind &
				(IIGS_OMF_BANK_RELATIVE | IIGS_OMF_ABSOLUTE_BANK));
			bool constrained = kind == IIGS_OMF_DP_STACK || (s->info.kind &
				(IIGS_OMF_BANK_RELATIVE | IIGS_OMF_ABSOLUTE_BANK));
			if (excluded(s) || kind == IIGS_OMF_DICTIONARY || !s->info.size || dynamic(s) || pass != (exact ? 0u : (constrained ? 1u : 2u)))
				continue;
			struct iigs_loaded_segment *loaded = &image->segments[i];
			struct iigs_mm_block block;
			if (place(mm, &s->info, owner, kind == IIGS_OMF_DP_STACK ? 0 : attributes, &loaded->handle) ||
				!iigs_mm_info(mm, loaded->handle, &block)) {
				fail(error, s->offset, "cannot place segment");
				goto invalid;
			}
			loaded->address = block.address;
		}
	}
	/* QUIRK: a file may have several direct-page/stack segments; the first one that is placed gives D and S.
	 * Not documented. Evidence: load files that have more than one (observation of files; which one the loader takes is a GUESS).
	 * Test: iigs_omf_compat, multiple-dp.omf.
	 */
	for (size_t i = 0; i < file->count; ++i) {
		const struct iigs_omf_segment *s = &file->segments[i].info;
		uint32_t address = image->segments[i].address;
		if ((s->kind & IIGS_OMF_TYPE) == IIGS_OMF_DP_STACK && address) {
			image->direct_page = (uint16_t)address;
			image->stack = (uint16_t)(address + s->size - 1);
			break;
		}
	}
	for (size_t i = 0; i < file->count; ++i) {
		const struct segment *s = &file->segments[i];
		unsigned kind = s->info.kind & IIGS_OMF_TYPE;
		if ((kind == IIGS_OMF_CODE || kind == IIGS_OMF_DATA) &&
			!(s->info.kind & IIGS_OMF_DYNAMIC) && image->segments[i].address) {
			image->entry = image->segments[i].address + s->info.entry;
			break;
		}
	}
	return true;
invalid:
	iigs_omf_unload(mm, image);
	return false;
}

bool iigs_omf_default_stack(struct iigs_mm *mm, struct iigs_omf_image *image, struct iigs_omf_error *error)
{
	if (!image->entry || image->direct_page)
		return true;
	/* GS/OS Reference, chapter 2: the loader returns zeros, and it is GS/OS that allocates the block. */
	struct iigs_omf_segment defaults = { .kind = IIGS_OMF_DP_STACK, .size = 4096 };
	struct iigs_mm_block stack;
	if (place(mm, &defaults, image->owner, 0, &image->stack_handle) || !iigs_mm_info(mm, image->stack_handle, &stack))
		return fail(error, 0, "cannot allocate default direct-page/stack");
	image->direct_page = (uint16_t)stack.address;
	image->stack = (uint16_t)(stack.address + stack.size - 1);
	return true;
}

bool iigs_omf_materialize_static(struct iigs_mm *mm, struct iigs_omf_image *image, size_t index,
	struct iigs_omf_error *error)
{
	if (!image->segments[index].address)
		return true;
	if (!materialize(mm, image, index, error))
		return false;
	image->segments[index].materialized = true;
	if ((image->file->segments[index].info.kind & IIGS_OMF_TYPE) == IIGS_OMF_JUMP_TABLE)
		patch_jumps(mm, image, 0);
	return true;
}

bool iigs_omf_load(const struct iigs_omf *file, struct iigs_mm *mm, uint16_t owner,
	struct iigs_omf_image *image, struct iigs_omf_error *error)
{
	return iigs_omf_load_resolved(file, mm, owner, (struct iigs_omf_libraries){0}, image, error);
}

bool iigs_omf_load_resolved(const struct iigs_omf *file, struct iigs_mm *mm, uint16_t owner,
	struct iigs_omf_libraries libraries, struct iigs_omf_image *image, struct iigs_omf_error *error)
{
	if (!iigs_omf_prepare(file, mm, owner, 0, image, error))
		return false;
	if (!iigs_omf_default_stack(mm, image, error)) {
		iigs_omf_unload(mm, image);
		return false;
	}
	image->libraries = libraries;
	for (size_t i = 0; i < file->count; ++i) {
		if (!iigs_omf_materialize_static(mm, image, i, error)) {
			iigs_omf_unload(mm, image);
			return false;
		}
	}
	return true;
}

void iigs_omf_unload(struct iigs_mm *mm, struct iigs_omf_image *image)
{
	for (size_t i = 0; i < image->count; ++i) {
		if (image->segments[i].handle)
			(void)iigs_mm_dispose(mm, image->segments[i].handle);
	}
	if (image->stack_handle)
		(void)iigs_mm_dispose(mm, image->stack_handle);
	free(image->segments);
	*image = (struct iigs_omf_image){0};
}
