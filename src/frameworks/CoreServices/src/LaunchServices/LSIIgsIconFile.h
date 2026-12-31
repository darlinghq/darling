/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef LS_IIGS_ICON_FILE_H
#define LS_IIGS_ICON_FILE_H

#include <stddef.h>
#include <stdint.h>

enum { kIIgsIconFileType = 0xca, kIIgsIconFileLimit = 4 * 1024 * 1024 };
enum { kAppleDoubleHeader = 26, kAppleDoubleEntry = 12, kMaxAppleDoubleEntries = 256, kProDOSInfoSize = 8 };

struct IIgsIconRecord {
	const uint8_t *pattern;
	size_t patternLength;
	uint16_t type, aux;
	const uint8_t *big, *small;
};

struct IIgsIconFile {
	struct IIgsIconRecord *records;
	size_t count;
};

__attribute__((visibility("hidden")))
int LSIIgsMapFileType(uint32_t type, uint32_t creator, uint16_t *proType, uint16_t *aux);
__attribute__((visibility("hidden")))
size_t LSIIgsSuffixLength(const char *name, size_t length, uint16_t *type, uint16_t *aux);
__attribute__((visibility("hidden")))
int LSIIgsNameOrder(const char *a, const char *b);
__attribute__((visibility("hidden")))
uint32_t LSIIgsReadBE32(const uint8_t *bytes);
__attribute__((visibility("hidden")))
size_t LSIIgsAppleDoubleTableSize(const uint8_t header[kAppleDoubleHeader], uint64_t fileSize);
__attribute__((visibility("hidden")))
uint32_t LSIIgsProDOSInfoOffset(const uint8_t *table, size_t length, uint64_t fileSize);

// The file buffer must outlive the record index. Zero means invalid, negative means allocation failed.
__attribute__((visibility("hidden")))
int LSIIgsParseIconFile(const uint8_t *bytes, size_t length, struct IIgsIconFile *file);
__attribute__((visibility("hidden")))
const struct IIgsIconRecord *LSIIgsMatchIcon(const struct IIgsIconFile *file, const char *name,
	uint16_t type, uint16_t aux, const struct IIgsIconRecord **fallback);
__attribute__((visibility("hidden")))
uint8_t *LSIIgsMakeIconFamily(const struct IIgsIconRecord *record, size_t *length);
__attribute__((visibility("hidden")))
uint8_t *_LSCopyIIgsIconData(const char *path, uint32_t type, uint32_t creator, size_t *length);

#endif
