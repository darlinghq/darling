// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#ifndef IIGS_EDIT_DATA_H
#define IIGS_EDIT_DATA_H

#include "iigs_edit_text.h"
#include "iigs_memory_manager.h"

enum {
	EDIT_ALREADY = 0x2201, EDIT_STOPPED, EDIT_HANDLE, EDIT_DESCRIPTOR, EDIT_FLAGS, EDIT_COUNT,
	EDIT_OVERFLOW = 0x2208, EDIT_LINE, EDIT_PARAMETER = 0x220b, EDIT_TEXTBOX, EDIT_NEEDS_TOOLS
};
enum {
	EDIT_PASCAL, EDIT_C_STRING, EDIT_INPUT_STRING, EDIT_OUTPUT_STRING, EDIT_TEXT_BOX, EDIT_BLOCK,
	EDIT_STYLE_RESOURCE = 0x8012, EDIT_RULER_RESOURCE = 0x8025
};
enum { EDIT_PARAM_SIZE = 0x56, EDIT_STYLE_SIZE = 12 };

struct iigs_edit_span {
	const uint8_t *bytes;
	uint32_t size;
};

uint16_t iigs_edit_guest_span(const struct iigs_memory *, struct iigs_mm *, uint32_t reference, bool handle, struct iigs_edit_span *);
uint16_t iigs_edit_param(struct iigs_edit_span, uint8_t bytes[EDIT_PARAM_SIZE]);
uint16_t iigs_edit_decode_text(struct iigs_edit_span, unsigned format, struct iigs_edit_span *);
uint16_t iigs_edit_encode_text(const struct iigs_edit_text *, uint32_t from, uint32_t to, unsigned format,
	uint8_t **bytes, uint32_t *size);
struct iigs_edit_style iigs_edit_decode_style(const uint8_t *);
void iigs_edit_encode_style(uint8_t *, struct iigs_edit_style);
uint16_t iigs_edit_decode_ruler(struct iigs_edit_span, struct iigs_edit_ruler *, uint32_t *used);
uint32_t iigs_edit_ruler_size(const struct iigs_edit_ruler *);
void iigs_edit_encode_ruler(uint8_t *, const struct iigs_edit_ruler *);
uint16_t iigs_edit_decode_format(struct iigs_edit_span, uint32_t length, struct iigs_edit_ruler *,
	struct iigs_edit_style **styles, struct iigs_edit_style *initial);
uint16_t iigs_edit_encode_format(const struct iigs_edit_text *, uint32_t from, uint32_t to, uint8_t **bytes, uint32_t *size,
	uint32_t *unique);
#endif
