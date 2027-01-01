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

#include "LSIIgsIconFile.h"
#include <stdlib.h>
#include <string.h>

enum {
	kFileHeader = 26, kRecordHeader = 86, kImageHeader = 8, kMaxRecords = 4096,
	kLargestElement = 128
};

static uint16_t readLE16(const uint8_t *bytes)
{
	return (uint16_t) (bytes[0] | ((unsigned) bytes[1] << 8));
}

static uint16_t readBE16(const uint8_t *bytes)
{
	return (uint16_t) (((unsigned) bytes[0] << 8) | bytes[1]);
}

uint32_t LSIIgsReadBE32(const uint8_t *bytes)
{
	return ((uint32_t) readBE16(bytes) << 16) | readBE16(bytes + 2);
}

static int hexDigit(uint8_t c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

int LSIIgsMapFileType(uint32_t type, uint32_t creator, uint16_t *proType, uint16_t *aux)
{
	// GS/OS Reference, Table 15-2. Only files marked 'pdos' get IIgs icons.
	if (creator != 0x70646f73)
		return 0;

	uint16_t fileType, auxType = 0;
	switch (type) {
	case 0x42494e41: fileType = 0x00; break; // BINA
	case 0x54455854: fileType = 0x04; break; // TEXT
	case 0x50535953: fileType = 0xff; break; // PSYS
	case 0x50533136: fileType = 0xb3; break; // PS16
	default: {
		uint8_t first = (uint8_t) (type >> 24);
		uint8_t second = (uint8_t) (type >> 16);
		if (first == 'p') {
			fileType = second;
			auxType = (uint16_t) type;
		} else {
			int high = hexDigit(first), low = hexDigit(second);
			if (high < 0 || low < 0 || (type & 0xffff) != 0x2020)
				return 0;
			fileType = (uint16_t) (16 * high + low);
		}
		break;
	}
	}
	*proType = fileType;
	*aux = auxType;
	return 1;
}

static unsigned fold(unsigned c)
{
	return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

size_t LSIIgsSuffixLength(const char *name, size_t length, uint16_t *type, uint16_t *aux)
{
	// Darling's IIgs file layer uses a host suffix only when a visible name remains.
	if (length <= 7 || name[length - 7] != ',')
		return 0;
	uint32_t digits = 0;
	for (size_t i = length - 6; i < length; i++) {
		uint8_t c = (uint8_t) name[i];
		int value = hexDigit((uint8_t) (c >= 'a' && c <= 'f' ? c - ('a' - 'A') : c));
		if (value < 0)
			return 0;
		digits = (digits << 4) | (unsigned) value;
	}
	*type = (uint16_t) (digits >> 16);
	*aux = (uint16_t) digits;
	return 7;
}

size_t LSIIgsAppleDoubleTableSize(const uint8_t header[kAppleDoubleHeader], uint64_t fileSize)
{
	if (fileSize < kAppleDoubleHeader || LSIIgsReadBE32(header) != 0x00051607 ||
			LSIIgsReadBE32(header + 4) != 0x00020000)
		return 0;
	size_t count = readBE16(header + 24);
	if (count > kMaxAppleDoubleEntries || count > (fileSize - kAppleDoubleHeader) / kAppleDoubleEntry)
		return 0;
	return count * kAppleDoubleEntry;
}

uint32_t LSIIgsProDOSInfoOffset(const uint8_t *table, size_t length, uint64_t fileSize)
{
	if (length > kMaxAppleDoubleEntries * kAppleDoubleEntry || length % kAppleDoubleEntry != 0)
		return 0;
	size_t tableEnd = kAppleDoubleHeader + length;
	uint32_t proDOSOffset = 0;
	for (size_t i = 0; i < length; i += kAppleDoubleEntry) {
		uint32_t id = LSIIgsReadBE32(table + i);
		uint32_t offset = LSIIgsReadBE32(table + i + 4);
		uint32_t size = LSIIgsReadBE32(table + i + 8);
		if (offset > fileSize || size > fileSize - offset || (size && offset < tableEnd))
			return 0;
		if (id == 11) {
			// A repeated ProDOS entry gives the file two competing types.
			if (proDOSOffset || size != kProDOSInfoSize)
				return 0;
			proDOSOffset = offset;
		}
	}
	return proDOSOffset;
}

int LSIIgsNameOrder(const char *a, const char *b)
{
	while (*a && fold((uint8_t) *a) == fold((uint8_t) *b)) {
		a++;
		b++;
	}
	return (int) fold((uint8_t) *a) - (int) fold((uint8_t) *b);
}

static size_t imageLength(const uint8_t *bytes, size_t length)
{
	if (length < kImageHeader)
		return 0;
	size_t size = readLE16(bytes + 2);
	size_t height = readLE16(bytes + 4), width = readLE16(bytes + 6);
	// QuickDraw II Auxiliary, Fig. 17-1. Odd widths leave half a byte at the end of each row.
	size_t row = (width + 1) / 2;
	if (!row || !height || size > (length - kImageHeader) / 2 ||
			height > size / row || row * height != size)
		return 0;
	return kImageHeader + 2 * size;
}

int LSIIgsParseIconFile(const uint8_t *bytes, size_t length, struct IIgsIconFile *file)
{
	file->records = NULL;
	file->count = 0;
	// File Type Notes, $CA. Disk handles are zero and the fixed strings carry Pascal lengths.
	if (length < kFileHeader + 2 || length > kIIgsIconFileLimit ||
			readLE16(bytes + 4) != 1 || bytes[10] > 15 ||
			memcmp(bytes, "\0\0\0\0", 4) || memcmp(bytes + 6, "\0\0\0\0", 4))
		return 0;

	size_t capacity = 0;
	for (size_t offset = kFileHeader; length - offset >= 2 && file->count < kMaxRecords;) {
		const uint8_t *data = bytes + offset;
		size_t size = readLE16(data);
		if (!size)
			return 1;
		if (size < kRecordHeader || size > length - offset || data[2] > 63 || data[66] > 15)
			break;

		const uint8_t *big = data + kRecordHeader;
		size_t bigSize = imageLength(big, size - kRecordHeader);
		if (!bigSize)
			break;
		const uint8_t *small = big + bigSize;
		size_t smallSize = imageLength(small, size - kRecordHeader - bigSize);
		if (!smallSize || kRecordHeader + bigSize + smallSize != size)
			break;

		if (file->count == capacity) {
			capacity = capacity ? capacity * 2 : 16;
			struct IIgsIconRecord *records = realloc(file->records, capacity * sizeof(*records));
			if (!records) {
				free(file->records);
				file->records = NULL;
				file->count = 0;
				return -1;
			}
			file->records = records;
		}
		struct IIgsIconRecord *record = &file->records[file->count++];
		record->pattern = data + 67;
		record->patternLength = data[66];
		record->type = readLE16(data + 82);
		record->aux = readLE16(data + 84);
		record->big = big;
		record->small = small;
		offset += size;
	}
	return file->count != 0;
}

static int nameMatches(const uint8_t *pattern, size_t length, const char *name)
{
	size_t i = 0, afterStar = 0;
	const char *retry = NULL;

	// $CA describes '*' as a wildcard. Allow it anywhere, including an empty match.
	// Retrying only the last star bounds the work by 15 times the name length.
	while (*name) {
		if (i < length && pattern[i] == '*') {
			afterStar = ++i;
			retry = name;
		} else if (i < length && fold(pattern[i]) == fold((uint8_t) *name)) {
			i++;
			name++;
		} else if (retry) {
			i = afterStar;
			name = ++retry;
		} else {
			return 0;
		}
	}
	while (i < length && pattern[i] == '*')
		i++;
	return i == length;
}

const struct IIgsIconRecord *LSIIgsMatchIcon(const struct IIgsIconFile *file, const char *name,
	uint16_t type, uint16_t aux, const struct IIgsIconRecord **fallback)
{
	for (size_t i = 0; i < file->count; i++) {
		const struct IIgsIconRecord *record = &file->records[i];
		if (!record->type && !record->aux && record->patternLength == 1 && record->pattern[0] == '*') {
			if (!*fallback)
				*fallback = record;
			continue;
		}
		// GUESS: the first specific match in file order wins.
		if ((!record->type || record->type == type) && (!record->aux || record->aux == aux) &&
				nameMatches(record->pattern, record->patternLength, name))
			return record;
	}
	return NULL;
}

struct Image {
	const uint8_t *pixels, *mask;
	size_t row, width;
};

static const uint8_t kPalette[2][4][3] = {
	{{0, 0, 0}, {255, 0, 0}, {0, 255, 0}, {255, 255, 255}},
	{{0, 0, 0}, {0, 0, 255}, {255, 255, 0}, {255, 255, 255}}
};

static unsigned pairAt(const struct Image *image, size_t row, size_t x)
{
	uint8_t byte = image->pixels[row * image->row + x / 2];
	return x % 2 ? byte & 15 : byte >> 4;
}

// A lone pair of a black and a white dot is a sharp edge. With an equal pair beside it the dots alternate: a gray area.
static int isDither(const struct Image *image, size_t row, size_t x, unsigned pair)
{
	return (x > 0 && pairAt(image, row, x - 1) == pair) ||
		(x + 1 < image->width && pairAt(image, row, x + 1) == pair);
}

static int imagePixel(const struct Image *image, size_t x, size_t y, uint8_t rgb[3])
{
	// QuickDraw II, ch. 16, Dithered Colors in 640 Mode and Table 16-7 (Vol. 3, ch. 43).
	// GUESS: the eye mixes the dots of a dithered pair to their equal RGB average. That is every pair with a colored dot,
	// and a pair of black and white with an equal one beside it. Other black and white dots stay sharp.
	// The mask still decides coverage for each dot, as in neutral DrawIcon mode.
	size_t i = y / 2 * image->row + x / 4;
	unsigned dot = (unsigned) (x % 2);
	unsigned shift = (x % 4 < 2) ? 4 : 0;
	if (((image->mask[i] >> (shift + 2 - 2 * dot)) & 3) == 0)
		return 0;
	unsigned pair = pairAt(image, y / 2, x / 2);
	unsigned left = pair >> 2, right = pair & 3;
	if ((left == 0 || left == 3) && (right == 0 || right == 3) &&
			(left == right || !isDither(image, y / 2, x / 2, pair))) {
		memcpy(rgb, kPalette[dot][dot ? right : left], 3);
	} else {
		for (size_t channel = 0; channel < 3; channel++)
			rgb[channel] = (uint8_t) ((kPalette[0][left][channel] + kPalette[1][right][channel] + 1) / 2);
	}
	return 1;
}

struct Span {
	size_t start, end;
};

static struct Span pixelSpan(size_t position, size_t extent, size_t step, size_t offset, size_t unit)
{
	struct Span span = {position * unit, (position + 1) * unit};
	if (span.start < offset)
		span.start = offset;
	if (span.end > offset + extent * step)
		span.end = offset + extent * step;
	if (span.start >= span.end)
		span.end = span.start;
	else {
		span.start -= offset;
		span.end -= offset;
	}
	return span;
}

static size_t overlap(struct Span span, size_t pixel, size_t step)
{
	size_t start = pixel * step, end = start + step;
	if (start < span.start)
		start = span.start;
	if (end > span.end)
		end = span.end;
	return end - start;
}

static void render(const uint8_t *data, size_t size, uint8_t *rgba)
{
	size_t width = readLE16(data + 6), height = readLE16(data + 4);
	struct Image image = {data + kImageHeader, data + kImageHeader + readLE16(data + 2), (width + 1) / 2, width};
	// 640-mode dots are half as wide as they are high. Duplicate rows for square pixels.
	width *= 2;
	height *= 2;
	size_t extent = width > height ? width : height;

	// Whole-number enlargements stay on the pixel grid. Reductions use exact area coverage.
	size_t unit = 1, step = size / extent;
	size_t left = (size - width * step) / 2, top = (size - height * step) / 2;
	if (!step) {
		unit = 2 * extent;
		step = 2 * size;
		left = (extent - width) * size;
		top = (extent - height) * size;
	}
	uint64_t area = (uint64_t) unit * unit;

	for (size_t y = 0; y < size; y++) {
		struct Span vertical = pixelSpan(y, height, step, top, unit);
		if (vertical.start == vertical.end)
			continue;
		for (size_t x = 0; x < size; x++) {
			struct Span horizontal = pixelSpan(x, width, step, left, unit);
			if (horizontal.start == horizontal.end)
				continue;
			uint64_t covered = 0, sum[3] = {0, 0, 0};
			for (size_t sy = vertical.start / step; sy <= (vertical.end - 1) / step; sy++) {
				for (size_t sx = horizontal.start / step; sx <= (horizontal.end - 1) / step; sx++) {
					uint8_t rgb[3];
					if (!imagePixel(&image, sx, sy, rgb))
						continue;
					uint64_t weight = (uint64_t) overlap(vertical, sy, step) * overlap(horizontal, sx, step);
					covered += weight;
					for (size_t channel = 0; channel < 3; channel++)
						sum[channel] += weight * rgb[channel];
				}
			}
			uint8_t *pixel = rgba + (y * size + x) * 4;
			if (covered) {
				for (size_t channel = 0; channel < 3; channel++)
					pixel[channel] = (uint8_t) ((sum[channel] + covered / 2) / covered);
				pixel[3] = (uint8_t) ((255 * covered + area / 2) / area);
			}
		}
	}
}

static void writeBE32(uint8_t *out, size_t n)
{
	out[0] = (uint8_t) (n >> 24);
	out[1] = (uint8_t) (n >> 16);
	out[2] = (uint8_t) (n >> 8);
	out[3] = (uint8_t) n;
}

static uint8_t *writePlane(uint8_t *out, const uint8_t *plane, size_t count)
{
	size_t i = 0;
	while (i < count) {
		size_t run = 1;
		while (run < 130 && run < count - i && plane[4 * (i + run)] == plane[4 * i])
			run++;
		if (run >= 3) {
			*out++ = (uint8_t) (run + 125);
			*out++ = plane[4 * i];
			i += run;
		} else {
			uint8_t *code = out++;
			size_t start = i;
			do {
				*out++ = plane[4 * i++];
			} while (i < count && i - start < 128 &&
					(count - i < 3 || plane[4 * i] != plane[4 * (i + 1)] ||
					plane[4 * i] != plane[4 * (i + 2)]));
			*code = (uint8_t) (i - start - 1);
		}
	}
	return out;
}

uint8_t *LSIIgsMakeIconFamily(const struct IIgsIconRecord *record, size_t *length)
{
	static const struct {
		size_t size;
		const char *rgb, *mask;
	} elements[] = {{16, "is32", "s8mk"}, {32, "il32", "l8mk"}, {128, "it32", "t8mk"}};
	size_t maxSize = 8 + 6 * 8 + 4 + 7 * (16 * 16 + 32 * 32 + 128 * 128);
	uint8_t *family = malloc(maxSize);
	uint8_t *rgba = malloc(kLargestElement * kLargestElement * 4);
	if (!family || !rgba) {
		free(family);
		free(rgba);
		return NULL;
	}

	memcpy(family, "icns", 4);
	uint8_t *out = family + 8;
	for (size_t i = 0; i < sizeof(elements) / sizeof(elements[0]); i++) {
		size_t size = elements[i].size, pixels = size * size;
		memset(rgba, 0, pixels * 4);
		render(size == 16 ? record->small : record->big, size, rgba);
		uint8_t *element = out;
		memcpy(out, elements[i].rgb, 4);
		out += 8;
		if (size == 128) {
			memset(out, 0, 4);
			out += 4;
		}
		// Each color plane takes at most twice its number of pixels with packet headers.
		for (size_t channel = 0; channel < 3; channel++)
			out = writePlane(out, rgba + channel, pixels);
		writeBE32(element + 4, (size_t) (out - element));

		memcpy(out, elements[i].mask, 4);
		writeBE32(out + 4, 8 + pixels);
		out += 8;
		for (size_t pixel = 0; pixel < pixels; pixel++)
			*out++ = rgba[4 * pixel + 3];
	}
	free(rgba);
	*length = (size_t) (out - family);
	writeBE32(family + 4, *length);
	return family;
}
