// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#include "iigs_edit_data.h"

#include <stdlib.h>
#include <string.h>

uint16_t iigs_edit_guest_span(const struct iigs_memory *memory, struct iigs_mm *mm, uint32_t reference, bool handle, struct iigs_edit_span *span)
{
	*span = (struct iigs_edit_span){0};
	uint32_t size;
	if (reference > IIGS_EDIT_MAX || !reference)
		return handle ? EDIT_HANDLE : EDIT_PARAMETER;
	if (handle) {
		struct iigs_mm_block block;
		if (!iigs_mm_info(mm, reference, &block) || (block.size && !block.address))
			return EDIT_HANDLE;
		reference = block.address;
		size = block.size;
	} else {
		/* The readable pages after the pointer can end before the address space does. */
		size = 0;
		for (uint32_t address = reference; address < IIGS_RAM_SIZE;) {
			uint32_t next = (address | 0xffu) + 1;
			if (!iigs_guest_range(memory, address, next - address, false))
				break;
			size += next - address;
			address = next;
		}
		if (!size)
			return EDIT_PARAMETER;
	}
	if (!iigs_guest_range(memory, reference, size, false))
		return handle ? EDIT_HANDLE : EDIT_PARAMETER;
	*span = (struct iigs_edit_span){memory->ram + reference, size};
	return 0;
}

/* Toolbox Reference 3, chapter 49: the count enumerates fields, and the text fields form one group. */
uint16_t iigs_edit_param(struct iigs_edit_span span, uint8_t bytes[EDIT_PARAM_SIZE])
{
	static const uint8_t ends[] = {2, 6, 14, 18, 20, 22, 26, 30, 38, 42, 44, 48, 50, 54, 56, 60, 64, 68, 72, 74, 76, 80, 82, 86};
	if (span.size < 2)
		return EDIT_PARAMETER;
	uint32_t count = iigs_read(span.bytes, 2);
	if (count < 7 || count > 23 || count == 14 || count == 15)
		return EDIT_COUNT;
	if (ends[count] > span.size)
		return EDIT_PARAMETER;
	memset(bytes, 0, EDIT_PARAM_SIZE);
	memset(bytes + 0x1e, 0xff, 8);
	memcpy(bytes, span.bytes, ends[count]);
	uint32_t flags = iigs_read(bytes + 0x1a, 4), more = iigs_read(bytes + 0x14, 2);
	if (iigs_read(bytes + 0x0e, 4) != 0x85000000 || iigs_read(bytes + 0x12, 2) & ~0x80u ||
		(more & 0x83f0u) || (more & 0x7400u) != 0x7400u || !(flags & 0x40000000u) || (flags & 0x0047ffffu))
		return EDIT_FLAGS;
	if ((more & 3) == 3 || (more >> 2 & 3) == 3)
		return EDIT_DESCRIPTOR;
	if (iigs_read(bytes + 0x2c, 4) || iigs_read(bytes + 0x30, 2) || iigs_read(bytes + 0x44, 4) ||
		iigs_read(bytes + 0x48, 4))
		return EDIT_PARAMETER;
	return 0;
}

uint16_t iigs_edit_decode_text(struct iigs_edit_span input, unsigned format, struct iigs_edit_span *output)
{
	uint32_t prefix = 0, length = input.size;
	switch (format) {
	case EDIT_PASCAL: prefix = 1; break;
	case EDIT_INPUT_STRING: case EDIT_TEXT_BOX: prefix = 2; break;
	case EDIT_OUTPUT_STRING: prefix = 4; break;
	case EDIT_BLOCK: break;
	case EDIT_C_STRING: {
		const uint8_t *end = input.size ? memchr(input.bytes, 0, input.size) : NULL;
		if (!end)
			return EDIT_PARAMETER;
		length = (uint32_t)(end - input.bytes);
		break;
	}
	default: return EDIT_DESCRIPTOR;
	}
	if (prefix) {
		if (input.size < prefix)
			return EDIT_PARAMETER;
		length = iigs_read(input.bytes + (prefix == 4 ? 2 : 0), prefix == 1 ? 1 : 2);
		if (length > input.size - prefix || (prefix == 4 && length + 4 > iigs_read(input.bytes, 2)))
			return EDIT_PARAMETER;
	}
	*output = (struct iigs_edit_span){prefix ? input.bytes + prefix : input.bytes, length};
	return 0;
}

uint16_t iigs_edit_encode_text(const struct iigs_edit_text *text, uint32_t from, uint32_t to, unsigned format,
	uint8_t **bytes, uint32_t *size)
{
	uint32_t length = to - from, prefix = 0, suffix = 0;
	switch (format) {
	case EDIT_PASCAL:
		prefix = 1;
		if (length > 255)
			return EDIT_OVERFLOW;
		break;
	case EDIT_C_STRING: suffix = 1; break;
	case EDIT_INPUT_STRING: prefix = 2; break;
	case EDIT_OUTPUT_STRING: prefix = 4; break;
	case EDIT_BLOCK: break;
	default: return EDIT_DESCRIPTOR;
	}
	if ((prefix == 2 && length > 65535) || (prefix == 4 && length > 65531))
		return EDIT_OVERFLOW;
	*size = prefix + length + suffix;
	*bytes = malloc(*size ? *size : 1);
	if (!*bytes)
		return IIGS_MM_MEMORY;
	if (prefix)
		iigs_write(*bytes, prefix == 1 ? 1 : 2, length);
	if (prefix == 4) {
		iigs_write(*bytes, 2, *size);
		iigs_write(*bytes + 2, 2, length);
	}
	for (uint32_t i = 0; i < length; ++i)
		(*bytes)[prefix + i] = iigs_edit_cell_at(text, from + i).byte;
	if (suffix)
		(*bytes)[prefix + length] = 0;
	return 0;
}

struct iigs_edit_style iigs_edit_decode_style(const uint8_t *p)
{
	return (struct iigs_edit_style){iigs_read(p, 4), (uint16_t)iigs_read(p + 4, 2), (uint16_t)iigs_read(p + 6, 2), iigs_read(p + 8, 4)};
}

void iigs_edit_encode_style(uint8_t *p, struct iigs_edit_style style)
{
	iigs_write(p, 4, style.font);
	iigs_write(p + 4, 2, style.fore);
	iigs_write(p + 6, 2, style.back);
	iigs_write(p + 8, 4, style.data);
}

/* Toolbox Reference 3, chapter 49 and Appendix E; Technical Note 92 adds the padding for regular tabs. */
uint16_t iigs_edit_decode_ruler(struct iigs_edit_span input, struct iigs_edit_ruler *ruler, uint32_t *used)
{
	if (input.size < 18)
		return EDIT_PARAMETER;
	const uint8_t *p = input.bytes;
	*ruler = (struct iigs_edit_ruler){
		.left = (int16_t)iigs_read(p, 2), .indent = (int16_t)iigs_read(p + 2, 2), .right = (int16_t)iigs_read(p + 4, 2),
		.just = (int16_t)iigs_read(p + 6, 2), .leading = (int16_t)iigs_read(p + 8, 2), .flags = (uint16_t)iigs_read(p + 10, 2),
		.data = iigs_read(p + 12, 4), .tab_type = (uint16_t)iigs_read(p + 16, 2)
	};
	if (ruler->just < -1 || ruler->just > 2 || ruler->flags || ruler->tab_type > 2)
		return EDIT_PARAMETER;
	*used = 18;
	if (ruler->tab_type == 1) {
		if (input.size < 24 || !iigs_read(p + 18, 2) || iigs_read(p + 20, 4) != UINT32_MAX)
			return EDIT_PARAMETER;
		ruler->interval = (uint16_t)iigs_read(p + 18, 2);
		*used = 24;
	}
	if (ruler->tab_type == 2) {
		uint32_t count = 0, last = 0, at = 18;
		for (; at + 2 <= input.size && iigs_read(p + at, 2) != 0xffff; at += 4) {
			if (count == 65534 || at + 4 > input.size || iigs_read(p + at, 2))
				return EDIT_PARAMETER;
			uint32_t position = iigs_read(p + at + 2, 2);
			if (position <= last)
				return EDIT_PARAMETER;
			last = position;
			++count;
		}
		if (at + 2 > input.size)
			return EDIT_PARAMETER;
		if (count) {
			ruler->tabs = malloc(count * sizeof(*ruler->tabs));
			if (!ruler->tabs)
				return IIGS_MM_MEMORY;
			for (uint32_t i = 0; i < count; ++i)
				ruler->tabs[i] = (uint16_t)iigs_read(p + 20 + i * 4, 2);
		}
		ruler->tab_count = count;
		*used = at + 2;
	}
	return 0;
}

uint32_t iigs_edit_ruler_size(const struct iigs_edit_ruler *ruler)
{
	if (ruler->tab_type == 1)
		return 24;
	return ruler->tab_type == 2 ? 20 + ruler->tab_count * 4 : 18;
}

void iigs_edit_encode_ruler(uint8_t *p, const struct iigs_edit_ruler *ruler)
{
	iigs_write(p, 2, (uint16_t)ruler->left);
	iigs_write(p + 2, 2, (uint16_t)ruler->indent);
	iigs_write(p + 4, 2, (uint16_t)ruler->right);
	iigs_write(p + 6, 2, (uint16_t)ruler->just);
	iigs_write(p + 8, 2, (uint16_t)ruler->leading);
	iigs_write(p + 10, 2, ruler->flags);
	iigs_write(p + 12, 4, ruler->data);
	iigs_write(p + 16, 2, ruler->tab_type);
	if (ruler->tab_type == 1) {
		iigs_write(p + 18, 2, ruler->interval);
		iigs_write(p + 20, 4, UINT32_MAX);
	}
	if (ruler->tab_type == 2) {
		for (uint32_t i = 0; i < ruler->tab_count; ++i) {
			iigs_write(p + 18 + i * 4, 2, 0);
			iigs_write(p + 20 + i * 4, 2, ruler->tabs[i]);
		}
		iigs_write(p + 18 + ruler->tab_count * 4, 2, 0xffff);
	}
}

uint16_t iigs_edit_decode_format(struct iigs_edit_span input, uint32_t length, struct iigs_edit_ruler *ruler,
	struct iigs_edit_style **styles, struct iigs_edit_style *initial)
{
	*styles = NULL;
	if (input.size < 14 || iigs_read(input.bytes, 2) || length > IIGS_EDIT_MAX)
		return EDIT_PARAMETER;
	const uint8_t *p = input.bytes;
	uint32_t rulers = iigs_read(p + 2, 4);
	if (rulers > input.size - 14)
		return EDIT_PARAMETER;
	uint32_t style_bytes = iigs_read(p + 6 + rulers, 4);
	if (style_bytes > input.size - rulers - 14 || style_bytes % EDIT_STYLE_SIZE)
		return EDIT_PARAMETER;
	const uint8_t *table = p + 10 + rulers, *runs = table + style_bytes + 4;
	uint32_t run_count = iigs_read(runs - 4, 4), at = 0;
	if (run_count > (input.size - rulers - style_bytes - 14) / 8)
		return EDIT_PARAMETER;
	for (uint32_t i = 0; i < run_count; ++i) {
		uint32_t count = iigs_read(runs + i * 8, 4), offset = iigs_read(runs + i * 8 + 4, 4);
		if (count == UINT32_MAX)
			continue;
		if (offset >= style_bytes || offset % EDIT_STYLE_SIZE || count > length - at)
			return EDIT_PARAMETER;
		at += count;
	}
	if (run_count && at != length)
		return EDIT_PARAMETER;
	if (rulers) {
		uint32_t used;
		uint16_t error = iigs_edit_decode_ruler((struct iigs_edit_span){p + 6, rulers}, ruler, &used);
		if (error)
			return error;
		if (used != rulers) {
			free(ruler->tabs);
			ruler->tabs = NULL;
			return EDIT_PARAMETER;
		}
	}
	if (style_bytes)
		*initial = iigs_edit_decode_style(table);
	if (at) {
		*styles = malloc(at * sizeof(**styles));
		if (!*styles) {
			free(ruler->tabs);
			ruler->tabs = NULL;
			return IIGS_MM_MEMORY;
		}
		at = 0;
		for (uint32_t i = 0; i < run_count; ++i) {
			uint32_t count = iigs_read(runs + i * 8, 4);
			if (count == UINT32_MAX)
				continue;
			struct iigs_edit_style style = iigs_edit_decode_style(table + iigs_read(runs + i * 8 + 4, 4));
			for (uint32_t j = 0; j < count; ++j)
				(*styles)[at++] = style;
		}
	}
	return 0;
}

struct style_run {
	struct iigs_edit_style style;
	uint32_t index, length;
};

static int compare_style(const void *a, const void *b)
{
	const struct iigs_edit_style *left = &((const struct style_run *)a)->style, *right = &((const struct style_run *)b)->style;
	if (left->font != right->font)
		return left->font < right->font ? -1 : 1;
	if (left->fore != right->fore)
		return left->fore < right->fore ? -1 : 1;
	if (left->back != right->back)
		return left->back < right->back ? -1 : 1;
	return left->data < right->data ? -1 : left->data > right->data;
}

/* Toolbox Reference 3, chapter 49: style items are in text order, with byte offsets into a deduplicated style table. */
uint16_t iigs_edit_encode_format(const struct iigs_edit_text *text, uint32_t from, uint32_t to, uint8_t **bytes, uint32_t *size,
	uint32_t *unique)
{
	uint32_t count = 0;
	struct iigs_edit_style last = {0};
	for (uint32_t i = from; i < to; ++i) {
		struct iigs_edit_style style = iigs_edit_cell_at(text, i).style;
		if (i == from || !iigs_edit_style_equal(style, last)) {
			++count;
			last = style;
		}
	}
	uint32_t ruler = iigs_edit_ruler_size(&text->ruler);
	if (count > (IIGS_EDIT_MAX - ruler - 14) / 8)
		return EDIT_OVERFLOW;
	struct style_run *runs = malloc((count ? count : 1) * sizeof(*runs));
	if (!runs)
		return IIGS_MM_MEMORY;
	uint32_t index = 0;
	for (uint32_t i = from; i < to; ++i) {
		struct iigs_edit_style style = iigs_edit_cell_at(text, i).style;
		if (!index || !iigs_edit_style_equal(style, runs[index - 1].style)) {
			runs[index] = (struct style_run){style, index, 0};
			++index;
		}
		++runs[index - 1].length;
	}
	if (count)
		qsort(runs, count, sizeof(*runs), compare_style);
	*unique = 1;
	for (uint32_t i = 1; i < count; ++i)
		*unique += !iigs_edit_style_equal(runs[i - 1].style, runs[i].style);
	*size = 14 + ruler + *unique * EDIT_STYLE_SIZE + count * 8;
	if (*size > IIGS_EDIT_MAX) {
		free(runs);
		return EDIT_OVERFLOW;
	}
	*bytes = malloc(*size);
	if (!*bytes) {
		free(runs);
		return IIGS_MM_MEMORY;
	}
	iigs_write(*bytes, 2, 0);
	iigs_write(*bytes + 2, 4, ruler);
	iigs_edit_encode_ruler(*bytes + 6, &text->ruler);
	iigs_write(*bytes + 6 + ruler, 4, *unique * EDIT_STYLE_SIZE);
	uint8_t *table = *bytes + 10 + ruler, *items = table + *unique * EDIT_STYLE_SIZE + 4;
	iigs_write(items - 4, 4, count);
	uint32_t offset = 0;
	if (!count)
		iigs_edit_encode_style(table, iigs_edit_typing_style(text));
	for (uint32_t i = 0; i < count; ++i) {
		if (i && !iigs_edit_style_equal(runs[i - 1].style, runs[i].style))
			offset += EDIT_STYLE_SIZE;
		iigs_edit_encode_style(table + offset, runs[i].style);
		iigs_write(items + runs[i].index * 8, 4, runs[i].length);
		iigs_write(items + runs[i].index * 8 + 4, 4, offset);
	}
	free(runs);
	return 0;
}
