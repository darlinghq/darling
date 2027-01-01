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
#include <string.h>

static int failures;

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); \
		failures++; \
	} \
} while (0)

static void checkVersionNumber(uint8_t major, uint8_t minorAndBug, uint8_t stage, uint8_t prerelease,
	const char *expected)
{
	FinderInfoVersionResource version = {
		.majorRevision = major,
		.minorAndBugRevision = minorAndBug,
		.developmentStage = stage,
		.prereleaseRevision = prerelease,
	};
	char text[32];
	CHECK(FinderInfoFormatVersionNumber(&version, text, sizeof(text)));
	CHECK(strcmp(text, expected) == 0);
	CHECK(!FinderInfoFormatVersionNumber(&version, text, strlen(expected)));
}

static void testVersions(void)
{
	static const uint8_t normal[] = {
		0x01, 0x02, 0x60, 0x03, 0x00, 0x00,
		6, '1', '.', '0', '.', '2', 'b',
		12, '1', '.', '0', '.', '2', 'b', '3', ' ', 'b', 'e', 't', 'a',
	};
	FinderInfoVersionResource version;
	CHECK(FinderInfoDecodeVersionResource(normal, sizeof(normal), &version));
	CHECK(version.majorRevision == 0x01 && version.minorAndBugRevision == 0x02);
	CHECK(version.developmentStage == 0x60 && version.prereleaseRevision == 3 && version.regionCode == 0);
	CHECK(version.shortVersionLength == 6 && memcmp(version.shortVersion, "1.0.2b", 6) == 0);
	CHECK(version.longVersionLength == 12 && memcmp(version.longVersion, "1.0.2b3 beta", 12) == 0);

	for (size_t length = 0; length < sizeof(normal); length++)
		CHECK(!FinderInfoDecodeVersionResource(normal, length, &version));

	static const uint8_t empty[] = { 0x01, 0x00, 0x80, 0, 0, 0, 0, 0 };
	CHECK(FinderInfoDecodeVersionResource(empty, sizeof(empty), &version));
	CHECK(version.shortVersionLength == 0 && version.longVersionLength == 0);

	uint8_t pastShort[] = { 0x01, 0, 0x80, 0, 0, 0, 2, 'x', 0 };
	CHECK(!FinderInfoDecodeVersionResource(pastShort, 8, &version));
	uint8_t pastLong[] = { 0x01, 0, 0x80, 0, 0, 0, 1, 'x', 2, 'y' };
	CHECK(!FinderInfoDecodeVersionResource(pastLong, sizeof(pastLong), &version));
	CHECK(!FinderInfoDecodeVersionResource(NULL, 0, &version));
	CHECK(!FinderInfoDecodeVersionResource(empty, sizeof(empty), NULL));

	checkVersionNumber(0x01, 0x02, 0x20, 3, "1.0.2d3");
	checkVersionNumber(0x01, 0x02, 0x40, 3, "1.0.2a3");
	checkVersionNumber(0x01, 0x02, 0x60, 3, "1.0.2b3");
	checkVersionNumber(0x01, 0x02, 0x80, 3, "1.0.2");
	checkVersionNumber(0x01, 0x00, 0x20, 3, "1.0d3");
	checkVersionNumber(0x10, 0x20, 0x80, 0, "10.2");
	version.developmentStage = 0;
	char text[32];
	CHECK(!FinderInfoFormatVersionNumber(&version, text, sizeof(text)));
}

static void testSizes(void)
{
	static const uint8_t data[] = { 0x12, 0x34, 0x01, 0x23, 0x45, 0x67, 0x08, 0x9a, 0xbc, 0xde };
	FinderInfoSizeResource size;
	CHECK(FinderInfoDecodeSizeResource(data, sizeof(data), &size));
	CHECK(size.flags == 0x1234);
	CHECK(size.preferredSize == 0x01234567);
	CHECK(size.minimumSize == 0x089abcde);
	for (size_t length = 0; length < sizeof(data); length++)
		CHECK(!FinderInfoDecodeSizeResource(data, length, &size));
	CHECK(!FinderInfoDecodeSizeResource(NULL, 0, &size));
	CHECK(!FinderInfoDecodeSizeResource(data, sizeof(data), NULL));
}

int main(void)
{
	testVersions();
	testSizes();
	printf(failures == 0 ? "PASS finder info resource decoder\n" : "FAILED %d\n", failures);
	return failures != 0;
}
