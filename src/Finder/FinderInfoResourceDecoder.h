/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef FINDER_INFO_RESOURCE_DECODER_H
#define FINDER_INFO_RESOURCE_DECODER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct FinderInfoVersionResource {
	uint8_t majorRevision;
	uint8_t minorAndBugRevision;
	uint8_t developmentStage;
	uint8_t prereleaseRevision;
	uint16_t regionCode;
	const uint8_t *shortVersion;
	size_t shortVersionLength;
	const uint8_t *longVersion;
	size_t longVersionLength;
} FinderInfoVersionResource;

typedef struct FinderInfoSizeResource {
	uint16_t flags;
	uint32_t preferredSize;
	uint32_t minimumSize;
} FinderInfoSizeResource;

// The returned string pointers refer to data and remain valid only while data does.
bool FinderInfoDecodeVersionResource(const uint8_t *data, size_t length, FinderInfoVersionResource *version);
bool FinderInfoDecodeSizeResource(const uint8_t *data, size_t length, FinderInfoSizeResource *size);

// Formats the numeric fields of a version resource, such as 1.0.2b3.
bool FinderInfoFormatVersionNumber(const FinderInfoVersionResource *version, char *text, size_t capacity);

#endif
