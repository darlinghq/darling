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

#include "FinderInfoResourceDecoder.h"
#include <stdio.h>

static bool FinderInfoReadPascalString(const uint8_t *data, size_t length, size_t *offset,
	const uint8_t **text, size_t *textLength)
{
	if (*offset >= length)
		return false;
	size_t count = data[(*offset)++];
	if (count > length - *offset)
		return false;
	*text = data + *offset;
	*textLength = count;
	*offset += count;
	return true;
}

bool FinderInfoDecodeVersionResource(const uint8_t *data, size_t length, FinderInfoVersionResource *version)
{
	if (data == NULL || version == NULL || length < 6)
		return false;

	FinderInfoVersionResource decoded = {
		.majorRevision = data[0],
		.minorAndBugRevision = data[1],
		.developmentStage = data[2],
		.prereleaseRevision = data[3],
		.regionCode = ((uint16_t) data[4] << 8) | data[5],
	};
	size_t offset = 6;
	if (!FinderInfoReadPascalString(data, length, &offset, &decoded.shortVersion, &decoded.shortVersionLength)
		|| !FinderInfoReadPascalString(data, length, &offset, &decoded.longVersion, &decoded.longVersionLength))
		return false;
	*version = decoded;
	return true;
}

bool FinderInfoDecodeSizeResource(const uint8_t *data, size_t length, FinderInfoSizeResource *size)
{
	if (data == NULL || size == NULL || length < 10)
		return false;
	size->flags = ((uint16_t) data[0] << 8) | data[1];
	size->preferredSize = ((uint32_t) data[2] << 24) | ((uint32_t) data[3] << 16)
		| ((uint32_t) data[4] << 8) | data[5];
	size->minimumSize = ((uint32_t) data[6] << 24) | ((uint32_t) data[7] << 16)
		| ((uint32_t) data[8] << 8) | data[9];
	return true;
}

bool FinderInfoFormatVersionNumber(const FinderInfoVersionResource *version, char *text, size_t capacity)
{
	if (version == NULL || text == NULL || capacity == 0)
		return false;
	unsigned major = (version->majorRevision >> 4) * 10 + (version->majorRevision & 0x0f);
	unsigned minor = version->minorAndBugRevision >> 4;
	unsigned bug = version->minorAndBugRevision & 0x0f;
	char stage = '\0';
	switch (version->developmentStage) {
		case 0x20: stage = 'd'; break;
		case 0x40: stage = 'a'; break;
		case 0x60: stage = 'b'; break;
		case 0x80: break;
		default: return false;
	}

	int written;
	if (stage != '\0') {
		if (bug == 0)
			written = snprintf(text, capacity, "%u.%u%c%u", major, minor, stage, version->prereleaseRevision);
		else
			written = snprintf(text, capacity, "%u.%u.%u%c%u", major, minor, bug, stage, version->prereleaseRevision);
	} else {
		if (bug == 0)
			written = snprintf(text, capacity, "%u.%u", major, minor);
		else
			written = snprintf(text, capacity, "%u.%u.%u", major, minor, bug);
	}
	return written >= 0 && (size_t) written < capacity;
}
