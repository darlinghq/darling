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

// The icons that LaunchServices gives to Apple IIgs files (src/frameworks/CoreServices/src/LaunchServices/LSIIgsIcon*.c),
// compiled for the build machine. Every fixture is written by the test.
#undef NDEBUG
#include "LSIIgsIconFile.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

#define CODE(a, b, c, d) (((uint32_t) (a) << 24) | ((uint32_t) (b) << 16) | ((uint32_t) (c) << 8) | (d))

static const uint32_t pdos = CODE('p', 'd', 'o', 's');
static const uint8_t violet[] = {128, 0, 128, 255}, lime[] = {128, 255, 0, 255};
static const uint8_t black[] = {0, 0, 0, 255}, white[] = {255, 255, 255, 255};
static unsigned reads;

void LSIIgsTestIconRead(void)
{
	reads++;
}

static void testMapping(void)
{
	static const struct {
		uint32_t code;
		uint16_t type, aux;
	} rules[] = {
		{CODE('B', 'I', 'N', 'A'), 0, 0}, {CODE('T', 'E', 'X', 'T'), 4, 0},
		{CODE('P', 'S', 'Y', 'S'), 0xff, 0}, {CODE('P', 'S', '1', '6'), 0xb3, 0},
		{CODE('A', '9', ' ', ' '), 0xa9, 0}, {CODE('p', 0x04, 0x12, 0x34), 4, 0x1234},
		{CODE('p', 0x00, 0xff, 0x80), 0, 0xff80}, {CODE('p', 0xff, 0, 0), 0xff, 0},
	};
	uint16_t type, aux;
	for (size_t i = 0; i < sizeof(rules) / sizeof(rules[0]); i++) {
		assert(LSIIgsMapFileType(rules[i].code, pdos, &type, &aux));
		assert(type == rules[i].type && aux == rules[i].aux);
		assert(!LSIIgsMapFileType(rules[i].code, CODE('P', 'D', 'O', 'S'), &type, &aux));
	}
	assert(!LSIIgsMapFileType(0, pdos, &type, &aux));
	assert(!LSIIgsMapFileType(CODE('B', 'I', 'N', 'A'), 0, &type, &aux));
	assert(!LSIIgsMapFileType(CODE('0', 'a', ' ', ' '), pdos, &type, &aux));
	assert(!LSIIgsMapFileType(CODE('G', 'F', ' ', ' '), pdos, &type, &aux));
	assert(!LSIIgsMapFileType(CODE('0', '1', ' ', '0'), pdos, &type, &aux));
	assert(!LSIIgsMapFileType(CODE('P', 0, 0, 0), pdos, &type, &aux));
	puts("PASS mapping (table rules, byte order, refusals)");
}

static void put16(uint8_t *p, size_t value)
{
	p[0] = (uint8_t) value;
	p[1] = (uint8_t) (value >> 8);
}

static size_t read32(const uint8_t *p)
{
	return ((size_t) p[0] << 24) | ((size_t) p[1] << 16) | ((size_t) p[2] << 8) | p[3];
}

static void put32(uint8_t *p, uint32_t value)
{
	p[0] = (uint8_t) (value >> 24);
	p[1] = (uint8_t) (value >> 16);
	p[2] = (uint8_t) (value >> 8);
	p[3] = (uint8_t) value;
}

static void makeCompanion(uint8_t bytes[46], uint16_t type, uint32_t aux)
{
	memset(bytes, 0, 46);
	put32(bytes, 0x00051607);
	put32(bytes + 4, 0x00020000);
	bytes[25] = 1;
	put32(bytes + 26, 11);
	put32(bytes + 30, 38);
	put32(bytes + 34, 8);
	bytes[39] = 0xc3;
	bytes[40] = (uint8_t) (type >> 8);
	bytes[41] = (uint8_t) type;
	put32(bytes + 42, aux);
}

static void testCompanionBounds(void)
{
	uint8_t bytes[46];
	makeCompanion(bytes, 0xb3, 0xabcd);
	assert(LSIIgsAppleDoubleTableSize(bytes, sizeof(bytes)) == 12);
	assert(LSIIgsProDOSInfoOffset(bytes + 26, 12, sizeof(bytes)) == 38);
	assert(!LSIIgsAppleDoubleTableSize(bytes, 25));
	assert(!LSIIgsAppleDoubleTableSize(bytes, 37));
	assert(!LSIIgsProDOSInfoOffset(bytes + 26, 12, 45));
	bytes[24] = 1;
	assert(!LSIIgsAppleDoubleTableSize(bytes, 100000));
	bytes[24] = 0;
	bytes[5] = 1;
	assert(!LSIIgsAppleDoubleTableSize(bytes, sizeof(bytes)));
	bytes[5] = 2;
	bytes[3] = 0;
	assert(!LSIIgsAppleDoubleTableSize(bytes, sizeof(bytes)));
	put32(bytes + 30, 37);
	assert(!LSIIgsProDOSInfoOffset(bytes + 26, 12, sizeof(bytes)));
	put32(bytes + 30, UINT32_MAX);
	assert(!LSIIgsProDOSInfoOffset(bytes + 26, 12, sizeof(bytes)));
	put32(bytes + 30, 38);
	put32(bytes + 34, 7);
	assert(!LSIIgsProDOSInfoOffset(bytes + 26, 12, sizeof(bytes)));
	puts("PASS AppleDouble magic, version, entry count, offsets and sizes");
}

static void header(uint8_t *bytes)
{
	memset(bytes, 0, 26);
	bytes[4] = 1;
}

static size_t addImage(uint8_t *p, size_t width, size_t height, uint8_t fill, uint8_t mask, int color)
{
	size_t size = ((width + 1) / 2) * height;
	put16(p, color ? 0x8000 : 0);
	put16(p + 2, size);
	put16(p + 4, height);
	put16(p + 6, width);
	memset(p + 8, fill, size);
	memset(p + 8 + size, mask, size);
	return 8 + 2 * size;
}

static size_t addRecord(uint8_t *p, const char *name, uint16_t type, uint16_t aux,
	size_t bigWidth, size_t bigHeight, uint8_t fill)
{
	size_t nameLength = strlen(name);
	assert(nameLength <= 15);
	memset(p, 0, 86);
	p[66] = (uint8_t) nameLength;
	memcpy(p + 67, name, nameLength);
	put16(p + 82, type);
	put16(p + 84, aux);
	size_t size = 86;
	size += addImage(p + size, bigWidth, bigHeight, fill, 0xff, 1);
	size += addImage(p + size, 3, 2, 0x56, 0xff, 1);
	put16(p, size);
	return size;
}

static const struct IIgsIconRecord *match(const struct IIgsIconFile *file, const char *name,
	uint16_t type, uint16_t aux)
{
	const struct IIgsIconRecord *fallback = NULL;
	const struct IIgsIconRecord *record = LSIIgsMatchIcon(file, name, type, aux, &fallback);
	return record ? record : fallback;
}

static const uint8_t *element(const uint8_t *family, const char *type, size_t *length)
{
	size_t total = read32(family + 4);
	for (size_t at = 8; at < total;) {
		const uint8_t *p = family + at;
		assert(total - at >= 8);
		size_t size = read32(p + 4);
		assert(size >= 8 && size <= total - at);
		if (memcmp(p, type, 4) == 0) {
			*length = size - 8;
			return p + 8;
		}
		at += size;
	}
	assert(0);
	return NULL;
}

static void expectPixel(const uint8_t *family, size_t size, size_t x, size_t y, const uint8_t expected[4])
{
	const char *rgb = size == 16 ? "is32" : size == 32 ? "il32" : "it32";
	const char *alpha = size == 16 ? "s8mk" : size == 32 ? "l8mk" : "t8mk";
	size_t length, pixel = y * size + x, count = size * size;
	const uint8_t *mask = element(family, alpha, &length);
	assert(length == count && mask[pixel] == expected[3]);
	const uint8_t *p = element(family, rgb, &length), *end = p + length;
	if (size == 128) {
		assert(length >= 4 && memcmp(p, "\0\0\0\0", 4) == 0);
		p += 4;
	}
	for (size_t channel = 0; channel < 3; channel++) {
		for (size_t at = 0; at < count;) {
			assert(p < end);
			unsigned code = *p++;
			size_t n = code < 128 ? code + 1 : code - 125;
			size_t bytes = code < 128 ? n : 1;
			assert(n <= count - at && bytes <= (size_t) (end - p));
			if (pixel >= at && pixel < at + n)
				assert(p[bytes == 1 ? 0 : pixel - at] == expected[channel]);
			p += bytes;
			at += n;
		}
	}
	assert(p == end);
}

static uint8_t *familyOf(const struct IIgsIconRecord *record)
{
	size_t length;
	uint8_t *family = LSIIgsMakeIconFamily(record, &length);
	assert(family && memcmp(family, "icns", 4) == 0 && read32(family + 4) == length);
	return family;
}

static size_t testRecords(uint8_t *bytes)
{
	header(bytes);
	size_t at = 26;
	at += addRecord(bytes + at, "*", 0, 0, 4, 4, 0xff);
	at += addRecord(bytes + at, "*.GS", 0xb3, 0, 4, 3, 0x55);
	at += addRecord(bytes + at, "Doc*Mid**.A*", 4, 0x1234, 4, 4, 0xaa);
	at += addRecord(bytes + at, "*.GS", 0xb3, 0, 4, 4, 0);
	size_t damaged = at;
	at += addRecord(bytes + at, "Broken", 0, 0, 4, 4, 0);
	at += addRecord(bytes + at, "After", 0, 0, 4, 4, 0);
	put16(bytes + at, 0);
	at += 2;

	struct IIgsIconFile file;
	assert(LSIIgsParseIconFile(bytes, at, &file) == 1 && file.count == 6);
	assert(match(&file, "AFTER", 0, 0) == &file.records[5]);
	free(file.records);
	put16(bytes + damaged + 86 + 4, 65535);
	assert(LSIIgsParseIconFile(bytes, at, &file) == 1 && file.count == 4);
	assert(match(&file, "After", 0, 0) == &file.records[0]);
	assert(match(&file, ".gs", 0xb3, 0xbeef) == &file.records[1]);
	assert(match(&file, "a.Gs", 0xb3, 0) == &file.records[1]);
	assert(match(&file, "DocMid.a", 4, 0x1234) == &file.records[2]);
	assert(match(&file, "dOCmoremID.Abc", 4, 0x1234) == &file.records[2]);
	assert(match(&file, "DocMid.a", 5, 0x1234) == &file.records[0]);
	assert(match(&file, "DocMid.a", 4, 0x3412) == &file.records[0]);
	assert(match(&file, "xDocMid.a", 4, 0x1234) == &file.records[0]);
	assert(match(&file, "DocAMid.ab", 4, 0) == &file.records[0]);
	puts("PASS parser, wildcard matching, fallback and damaged tail");

	static const uint8_t orange[] = {255, 128, 0, 255}, gray[] = {128, 128, 128, 255}, clear[] = {0, 0, 0, 0};
	uint8_t *small = (uint8_t *) file.records[1].small;
	small[9] = 0xf0;
	small[10] = 0x0f;
	small[12] = 0xcf;
	uint8_t *family = familyOf(&file.records[1]);
	expectPixel(family, 16, 2, 4, violet);
	expectPixel(family, 16, 4, 4, clear);
	expectPixel(family, 16, 6, 4, orange);
	expectPixel(family, 16, 8, 4, orange);
	expectPixel(family, 16, 14, 4, clear);
	expectPixel(family, 16, 12, 8, violet);
	expectPixel(family, 32, 0, 4, violet);
	expectPixel(family, 32, 4, 4, violet);
	expectPixel(family, 32, 0, 3, clear);
	expectPixel(family, 128, 16, 16, violet);
	free(family);

	uint8_t *mono = (uint8_t *) file.records[0].big;
	put16(mono, 0);
	memset(mono + 8, 0x3c, 8);
	family = familyOf(&file.records[0]);
	expectPixel(family, 32, 0, 0, black);
	expectPixel(family, 32, 4, 0, white);
	expectPixel(family, 32, 8, 0, white);
	expectPixel(family, 32, 12, 0, black);
	free(family);
	// Equal pairs side by side are a gray area, and an equal pair in another row is not beside them
	mono[8] = 0x33;
	mono[9] = 0xf3;
	mono[10] = 0x3f;
	family = familyOf(&file.records[0]);
	expectPixel(family, 32, 0, 0, gray);
	expectPixel(family, 32, 12, 0, gray);
	expectPixel(family, 32, 24, 0, black);
	expectPixel(family, 32, 28, 0, white);
	expectPixel(family, 32, 0, 8, black);
	expectPixel(family, 32, 4, 8, white);
	free(family);
	free(file.records);
	puts("PASS 16/32/128 icns (mixed color, sharp and dithered monochrome, masks and geometry)");
	return at;
}

static void testLimits(void)
{
	uint8_t *bytes = calloc(1, kIIgsIconFileLimit + 1);
	assert(bytes);
	header(bytes);
	size_t at = 26;
	for (size_t i = 0; i < 4097; i++)
		at += addRecord(bytes + at, "*", 0, 0, 1, 1, 0);
	struct IIgsIconFile file;
	assert(!LSIIgsParseIconFile(bytes, kIIgsIconFileLimit + 1, &file));
	assert(LSIIgsParseIconFile(bytes, at, &file) == 1 && file.count == 4096);
	free(file.records);

	at = 26 + addRecord(bytes + 26, "*", 0, 0, 17, 16, 0x3c);
	put16(bytes + at, 0);
	assert(LSIIgsParseIconFile(bytes, at + 2, &file) == 1);
	uint8_t *family = familyOf(&file.records[0]);
	expectPixel(family, 32, 0, 0, (const uint8_t[]) {15, 15, 15, 15});
	expectPixel(family, 32, 31, 31, (const uint8_t[]) {240, 240, 240, 15});
	expectPixel(family, 32, 17, 16, (const uint8_t[]) {225, 225, 225, 255});
	free(family);
	free(file.records);

	at = 26 + addRecord(bytes + 26, "*", 0, 0, 60001, 1, 0xff);
	put16(bytes + at, 0);
	assert(LSIIgsParseIconFile(bytes, at + 2, &file) == 1 && file.count == 1);
	free(familyOf(&file.records[0]));
	free(file.records);
	free(bytes);
	puts("PASS length and count limits, area coverage, and 60001-pixel rows");
}

static uint32_t randomWord(uint32_t *state)
{
	*state = *state * 1664525u + 1013904223u;
	return *state >> 8;
}

static void testMutations(const uint8_t *original, size_t length)
{
	uint32_t state = 0x2d012026;
	for (unsigned i = 0; i < 24000; i++) {
		uint8_t bytes[1024];
		assert(length <= sizeof(bytes));
		memcpy(bytes, original, length);
		size_t size = i % 3 ? length : randomWord(&state) % length;
		unsigned changes = 1 + randomWord(&state) % 8;
		for (unsigned j = 0; j < changes; j++) {
			size_t offset = randomWord(&state) % length;
			bytes[offset] ^= (uint8_t) randomWord(&state);
		}
		uint8_t *input = malloc(size ? size : 1);
		assert(input);
		memcpy(input, bytes, size);
		struct IIgsIconFile file;
		int parsed = LSIIgsParseIconFile(input, size, &file);
		assert(parsed >= 0);
		const struct IIgsIconRecord *record = match(&file, "DocMid.Asm", 4, 0x1234);
		if (record && i % 32 == 0)
			free(familyOf(record));
		free(file.records);
		free(input);
	}
	puts("PASS 24000 deterministic mutations, including 8000 truncation cases");
}

static void writeFile(const char *path, const uint8_t *bytes, size_t length)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
	assert(fd >= 0);
	assert(write(fd, bytes, length) == (ssize_t) length);
	assert(close(fd) == 0);
}

static void writeIcon(const char *path, uint8_t fill)
{
	uint8_t bytes[256];
	header(bytes);
	size_t at = 26 + addRecord(bytes + 26, "*", 0, 0, 4, 4, fill);
	put16(bytes + at, 0);
	writeFile(path, bytes, at + 2);
	uint8_t info[32] = "CA  pdos";
	assert(setxattr(path, "user.com.apple.FinderInfo", info, sizeof(info), 0) == 0);
}

static uint8_t *findIcon(const char *path, uint32_t creator)
{
	size_t length;
	return _LSCopyIIgsIconData(path, CODE('P', 'S', '1', '6'), creator, &length);
}

static void writeCompanion(const char *path, uint16_t type, uint32_t aux)
{
	uint8_t bytes[46];
	makeCompanion(bytes, type, aux);
	writeFile(path, bytes, sizeof(bytes));
}

static void expectIcon(const char *path, uint32_t creator, const uint8_t *color)
{
	uint8_t *family = findIcon(path, creator);
	if (color) {
		assert(family);
		expectPixel(family, 32, 0, 0, color);
	} else {
		assert(!family);
	}
	free(family);
}

static void testRecognition(void)
{
	assert(mkdir("metadata", 0700) == 0);
	assert(mkdir("metadata/Icons", 0700) == 0);
	const uint8_t empty[] = "";
	uint8_t bytes[512];
	header(bytes);
	size_t at = 26;
	at += addRecord(bytes + at, "*", 0, 0, 4, 4, 0xff);
	at += addRecord(bytes + at, "Suffix*", 0xb3, 0xabcd, 4, 4, 0x55);
	put16(bytes + at, 0);
	writeFile("metadata/Icons/Finder.Icons,CA0000", bytes, at + 2);

	header(bytes);
	at = 26 + addRecord(bytes + 26, "Suffix*", 0xb3, 0xabcd, 4, 4, 0);
	at += addRecord(bytes + at, "Side*", 4, 0x1234, 4, 4, 0xaa);
	put16(bytes + at, 0);
	writeFile("metadata/Icons/Alpha,040000", bytes, at + 2);
	writeCompanion("metadata/Icons/._Alpha,040000", 0xca, 0);

	header(bytes);
	at = 26 + addRecord(bytes + 26, "Hidden", 0xb3, 0, 4, 4, 0);
	put16(bytes + at, 0);
	writeFile("metadata/Icons/._Hidden,CA0000", bytes, at + 2);
	uint8_t info[32] = "CA  pdos";
	assert(setxattr("metadata/Icons/._Hidden,CA0000", "user.com.apple.FinderInfo", info, sizeof(info), 0) == 0);

	unsigned before = reads;
	const char *const refused[] = {"metadata/NAME,B3000", "metadata/,B30000", "metadata/Plain.txt",
		"metadata/Malformed", "metadata/Linked.txt", "metadata/Pipe.txt", "metadata/._Hidden,b30000"};
	writeFile("metadata/._Malformed", (const uint8_t *) "bad", 3);
	writeCompanion("metadata/other", 0xb3, 0);
	assert(symlink("other", "metadata/._Linked.txt") == 0);
	assert(mkfifo("metadata/._Pipe.txt", 0600) == 0);
	for (size_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++) {
		writeFile(refused[i], empty, 0);
		expectIcon(refused[i], 0, NULL);
	}
	assert(reads == before);

	writeFile("metadata/SufFix,b3aBcD", empty, 0);
	expectIcon("metadata/SufFix,b3aBcD", 0, violet);
	expectIcon("metadata/SufFix,b3aBcD", pdos, violet);
	assert(reads == before + 2);
	writeFile("metadata/Hidden", empty, 0);
	expectIcon("metadata/Hidden", pdos, white);

	writeFile("metadata/Sidecar", empty, 0);
	writeCompanion("metadata/._Sidecar", 4, 0x1234);
	expectIcon("metadata/Sidecar", 0, lime);
	writeFile("metadata/sIDeOverride,b3aBcD", empty, 0);
	writeCompanion("metadata/._sIDeOverride,b3aBcD", 4, 0x1234);
	expectIcon("metadata/sIDeOverride,b3aBcD", pdos, lime);
	writeCompanion("metadata/._sIDeOverride,b3aBcD", 0x104, 0x1234);
	expectIcon("metadata/sIDeOverride,b3aBcD", pdos, NULL);
	writeCompanion("metadata/._sIDeOverride,b3aBcD", 4, 0x11234);
	expectIcon("metadata/sIDeOverride,b3aBcD", pdos, NULL);

	writeFile("metadata/SuffixDamaged,B3ABCD", empty, 0);
	writeFile("metadata/._SuffixDamaged,B3ABCD", (const uint8_t *) "bad", 3);
	expectIcon("metadata/SuffixDamaged,B3ABCD", pdos, violet);
	assert(reads == before + 2);

	const char *companion = "metadata/Icons/._Alpha,040000";
	const struct timespec times[] = {{0, UTIME_OMIT}, {1, 0}};
	// Rewrite only the companion. Both the icon data and the directory stay put.
	writeCompanion(companion, 4, 0);
	assert(utimensat(AT_FDCWD, companion, times, 0) == 0);
	expectIcon("metadata/Sidecar", 0, white);
	assert(reads == before + 3);
	writeCompanion(companion, 0xca, 1);
	expectIcon("metadata/Sidecar", 0, lime);
	assert(reads == before + 5);
	puts("PASS shared recognition, metadata precedence, visible names and companion cache invalidation");
}

static void *concurrentLookup(void *path)
{
	uint8_t *family = findIcon(path, pdos);
	assert(family);
	free(family);
	return NULL;
}

static void testCache(void)
{
	assert(mkdir("volume", 0700) == 0);
	assert(mkdir("volume/iCoNs", 0700) == 0);
	assert(mkdir("volume/files", 0700) == 0);
	assert(mkdir("volume/files/Icons", 0700) == 0);
	assert(mkdir("external", 0700) == 0);
	writeIcon("external/Finder.Icons", 0);
	assert(symlink("../external", "volume/Icons") == 0);
	writeFile("volume/files/Icons/Damaged", (const uint8_t *) "bad", 3);
	uint8_t info[32] = "CA  pdos";
	assert(setxattr("volume/files/Icons/Damaged", "user.com.apple.FinderInfo", info, sizeof(info), 0) == 0);
	writeIcon("volume/iCoNs/Finder.Icons", 0x55);
	writeIcon("volume/iCoNs/Aardvark", 0);
	assert(symlink("../iCoNs/Finder.Icons", "volume/files/Icons/Finder.Icons") == 0);
	const char *example = "volume/files/File000";
	writeFile(example, (const uint8_t *) "", 0);
	assert(!findIcon(example, CODE('e', 'l', 's', 'e')) && reads == 0);
	for (unsigned i = 0; i < 500; i++) {
		char path[64];
		snprintf(path, sizeof(path), "volume/files/File%03u", i);
		writeFile(path, (const uint8_t *) "", 0);
		uint8_t *family = findIcon(path, pdos);
		assert(family);
		expectPixel(family, 32, 0, 0, violet);
		free(family);
	}
	assert(reads == 3);
	printf("PASS 500 files, %u icon-file reads (one per candidate)\n", reads);

	writeIcon("volume/iCoNs/Finder.Icons", 0xaa);
	const struct timespec times[] = {{0, UTIME_OMIT}, {1, 0}};
	assert(utimensat(AT_FDCWD, "volume/iCoNs/Finder.Icons", times, 0) == 0);
	pthread_t threads[4];
	for (size_t i = 0; i < sizeof(threads) / sizeof(threads[0]); i++)
		assert(pthread_create(&threads[i], NULL, concurrentLookup, (void *) example) == 0);
	for (size_t i = 0; i < sizeof(threads) / sizeof(threads[0]); i++)
		assert(pthread_join(threads[i], NULL) == 0);
	assert(reads == 5);
	uint8_t *family = findIcon(example, pdos);
	assert(family);
	expectPixel(family, 32, 0, 0, lime);
	free(family);

	assert(rename("volume/iCoNs/Finder.Icons", "volume/Finder.Icons") == 0);
	assert(symlink("../Finder.Icons", "volume/iCoNs/Finder.Icons") == 0);
	family = findIcon(example, pdos);
	assert(family && reads == 6);
	expectPixel(family, 32, 0, 0, black);
	free(family);

	assert(setxattr("volume/iCoNs/Aardvark", "user.com.apple.FinderInfo", "TEXTpdos", 8, 0) == 0);
	assert(!findIcon(example, pdos) && reads == 6);

	writeIcon("volume/iCoNs/Aardvark", 0);
	uint8_t bytes[256];
	header(bytes);
	size_t at = 26 + addRecord(bytes + 26, "AnotherName", 0, 0, 4, 4, 0);
	put16(bytes + at, 0);
	writeFile("volume/files/Icons/Damaged", bytes, at + 2);
	assert(!findIcon(example, pdos) && reads == 7);
	puts("PASS same-device ancestor search, symlink rejection, cache invalidation and concurrent lookups");
}

static void testDirectoryLimits(void)
{
	unsigned before = reads;
	char directory[64], path[96];
	for (unsigned i = 0; i < 9; i++) {
		snprintf(directory, sizeof(directory), "vol%u", i);
		assert(mkdir(directory, 0700) == 0);
		snprintf(path, sizeof(path), "%s/Icons", directory);
		assert(mkdir(path, 0700) == 0);
		snprintf(path, sizeof(path), "%s/Icons/Icon", directory);
		writeIcon(path, 0);
		snprintf(path, sizeof(path), "%s/Item", directory);
		writeFile(path, (const uint8_t *) "", 0);
		if (i == 8)
			concurrentLookup("vol0/Item");
		concurrentLookup(path);
	}
	assert(reads == before + 9);
	concurrentLookup("vol0/Item");
	assert(reads == before + 9);
	concurrentLookup("vol1/Item");
	assert(reads == before + 10);

	assert(mkdir("many", 0700) == 0);
	assert(mkdir("many/Icons", 0700) == 0);
	for (unsigned i = 65; i > 0; i--) {
		snprintf(path, sizeof(path), "many/Icons/Icon%02u", i - 1);
		writeIcon(path, 0);
	}
	writeFile("many/Item", (const uint8_t *) "", 0);
	before = reads;
	concurrentLookup("many/Item");
	concurrentLookup("many/Item");
	assert(reads == before + 64);
	writeIcon("many/Icons/FINDER.ICONS", 0);
	writeIcon("many/Icons/Finder.Icons", 0x55);
	uint8_t *family = findIcon("many/Item", pdos);
	assert(family && reads == before + 128);
	expectPixel(family, 32, 0, 0, violet);
	free(family);

	assert(mkdir("deep", 0700) == 0);
	assert(mkdir("deep/Icons", 0700) == 0);
	writeIcon("deep/Icons/Icon", 0);
	strcpy(directory, "deep");
	for (unsigned i = 0; i < 15; i++) {
		strcat(directory, "/d");
		assert(mkdir(directory, 0700) == 0);
	}
	snprintf(path, sizeof(path), "%s/Item", directory);
	writeFile(path, (const uint8_t *) "", 0);
	concurrentLookup(path);
	strcat(directory, "/d");
	assert(mkdir(directory, 0700) == 0);
	snprintf(path, sizeof(path), "%s/Item", directory);
	writeFile(path, (const uint8_t *) "", 0);
	assert(!findIcon(path, pdos));
	puts("PASS 8-entry LRU, 64-file cap, and 16-level walk");
}

static int removeEntry(const char *path, const struct stat *st, int kind, struct FTW *where)
{
	(void) st;
	(void) kind;
	(void) where;
	return remove(path);
}

int main(void)
{
	// The fixtures carry extended attributes, which not every file system has.
	char folder[] = "iigs-file-icons.XXXXXX";
	assert(mkdtemp(folder) && chdir(folder) == 0);
	if (setxattr(".", "user.darling.test", "", 0, 0) != 0 && errno == ENOTSUP) {
		assert(chdir("..") == 0 && rmdir(folder) == 0);
		puts("skipped: the build folder's file system has no extended attributes");
		return 77;
	}
	testMapping();
	testCompanionBounds();
	uint8_t bytes[1024];
	size_t length = testRecords(bytes);
	testLimits();
	testMutations(bytes, length);
	testCache();
	testRecognition();
	testDirectoryLimits();
	assert(chdir("..") == 0 && nftw(folder, removeEntry, 16, FTW_DEPTH | FTW_PHYS) == 0);
	return 0;
}
