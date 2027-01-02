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

// The wire format of the WebKit runner protocol (src/frameworks/WebKit/RunnerProtocol/WKRProtocol.h):
// exact bytes of each kind of field, so that the little-endian slices and the big-endian ppc slice,
// which share the encoder, agree; round trips; and rejection of malformed bodies.

#include "WKRSurface.h"
#include "WKRWire.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static void checkBytes(const WKRWriter* w, uint32_t offset, const uint8_t* expected, uint32_t length, const char* what)
{
	if (w->length < offset + length || memcmp(w->bytes + offset, expected, length) != 0) {
		fprintf(stderr, "wrong bytes for %s\n", what);
		failures++;
	}
}

static void testLayout(void)
{
	static const uint8_t header[] = {
		'W', 'K', 'R', '1',  1, 0, 0, 0,  0x78, 0x56, 0x34, 0x12,  2, 0, 0, 0,  3, 0, 0, 0,  1, 0, 0, 0
	};
	static const uint8_t u32[] = { 0xEF, 0xBE, 0xAD, 0xDE };
	static const uint8_t i32[] = { 0xFE, 0xFF, 0xFF, 0xFF };
	static const uint8_t u64[] = { 0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01 };
	// 1.5 is 0x3FF8000000000000
	static const uint8_t f64[] = { 0, 0, 0, 0, 0, 0, 0xF8, 0x3F };
	static const uint8_t str[] = { 3, 0, 0, 0, 'a', 'b', 'c', 0 };
	static const uint8_t empty[] = { 0, 0, 0, 0 };
	static const uint8_t null[] = { 0xFF, 0xFF, 0xFF, 0xFF };
	WKRWriter w;
	uint32_t at;

	WKRWriterInit(&w);
	WKRWriteHeader(&w, 0x12345678u, 2, 3, WKR_FLAG_WANTS_REPLY);
	CHECK(w.length == WKR_HEADER_SIZE);
	checkBytes(&w, 0, header, sizeof(header), "header");

	at = w.length;
	WKRWriteU32(&w, 0xDEADBEEFu);
	checkBytes(&w, at, u32, 4, "u32");
	at = w.length;
	WKRWriteI32(&w, -2);
	checkBytes(&w, at, i32, 4, "i32");
	at = w.length;
	WKRWriteU64(&w, 0x0102030405060708ull);
	checkBytes(&w, at, u64, 8, "u64");
	at = w.length;
	WKRWriteF64(&w, 1.5);
	checkBytes(&w, at, f64, 8, "f64");
	at = w.length;
	WKRWriteCString(&w, "abc");
	checkBytes(&w, at, str, sizeof(str), "string padded to 4");
	at = w.length;
	WKRWriteCString(&w, "");
	checkBytes(&w, at, empty, sizeof(empty), "empty string");
	at = w.length;
	WKRWriteCString(&w, NULL);
	checkBytes(&w, at, null, sizeof(null), "null string");
	CHECK(w.length % 4 == 0);
	CHECK(!w.failed);
	WKRWriterFree(&w);
}

static void testRoundTrip(void)
{
	WKRWriter w;
	WKRReader r;
	WKRHeader h;
	uint32_t length;
	int isNull;
	const uint8_t* bytes;
	char* s;
	double x, y, width, height;
	static const uint8_t blob[] = { 0, 1, 2, 3, 4 };

	WKRWriterInit(&w);
	WKRWriteHeader(&w, 7, 6, 5, 0);
	WKRWriteI64(&w, -1234567890123ll);
	WKRWriteBytes(&w, blob, sizeof(blob));
	WKRWriteNullBytes(&w);
	WKRWriteCString(&w, "h\xc3\xa9llo");
	WKRWriteRect(&w, 1.25, -2.5, 800, 600);
	CHECK(!w.failed);

	WKRReaderInit(&r, w.bytes, w.length);
	CHECK(WKRReadHeader(&r, &h));
	CHECK(h.serial == 7 && h.replyTo == 6 && h.viewID == 5 && h.flags == 0);
	CHECK(WKRReadI64(&r) == -1234567890123ll);
	bytes = WKRReadBytes(&r, &length, &isNull);
	CHECK(!isNull && length == sizeof(blob) && memcmp(bytes, blob, sizeof(blob)) == 0);
	bytes = WKRReadBytes(&r, &length, &isNull);
	CHECK(isNull && bytes == NULL && length == 0);
	s = WKRReadCStringCopy(&r);
	CHECK(s != NULL && strcmp(s, "h\xc3\xa9llo") == 0);
	free(s);
	WKRReadRect(&r, &x, &y, &width, &height);
	CHECK(x == 1.25 && y == -2.5 && width == 800 && height == 600);
	CHECK(!r.failed && r.offset == r.length);
	WKRWriterFree(&w);
}

static void testMalformed(void)
{
	WKRWriter w;
	WKRReader r;
	WKRHeader h;
	uint32_t length;
	static const uint8_t wrongMagic[WKR_HEADER_SIZE] = { 'X', 'K', 'R', '1', 1 };
	static const uint8_t longString[] = { 0xF0, 0xFF, 0xFF, 0x7F, 'a' };

	// a header with another magic, and a truncated one
	WKRReaderInit(&r, wrongMagic, sizeof(wrongMagic));
	CHECK(!WKRReadHeader(&r, &h));
	WKRWriterInit(&w);
	WKRWriteHeader(&w, 1, 0, 0, 0);
	WKRReaderInit(&r, w.bytes, w.length - 1);
	CHECK(!WKRReadHeader(&r, &h));
	WKRWriterFree(&w);

	// a string longer than the body
	WKRReaderInit(&r, longString, sizeof(longString));
	CHECK(WKRReadBytes(&r, &length, NULL) == NULL && r.failed);

	// reads past the end keep failing and return zeroes
	WKRReaderInit(&r, longString, 2);
	CHECK(WKRReadU32(&r) == 0 && r.failed);
	CHECK(WKRReadU64(&r) == 0 && r.failed);
}

static void testSurface(void)
{
	WKRPixelRect r, a, b;

	CHECK(WKRSurfacePixels(800, 1) == 800 && WKRSurfacePixels(800.5, 2) == 1601);
	CHECK(WKRSurfacePixels(0, 2) == 1 && WKRSurfacePixels(-5, 1) == 1 && WKRSurfacePixels(1e30, 1) == WKR_SURFACE_MAX_PIXELS);
	CHECK(WKRSurfaceScale(0) == 1.0 && WKRSurfaceScale(1000) == 1.0 && WKRSurfaceScale(1.5) == 1.5);

	// rounded outwards to pixels, clipped to the surface
	r = WKRPixelRectFromPoints(10.25, 20, 5, 5.25, 2, 1600, 1200);
	CHECK(r.x == 20 && r.y == 40 && r.width == 11 && r.height == 11);
	r = WKRPixelRectFromPoints(-10, 590, 20, 100, 2, 1600, 1200);
	CHECK(r.x == 0 && r.y == 1180 && r.width == 20 && r.height == 20);
	CHECK(WKRPixelRectIsEmpty(WKRPixelRectFromPoints(900, 0, 10, 10, 1, 800, 600)));
	CHECK(WKRPixelRectIsEmpty(WKRPixelRectFromPoints(0, 0, 0, 10, 1, 800, 600)));

	a = WKRPixelRectMake(1, 2, 3, 4);
	b = WKRPixelRectMake(10, 0, 1, 1);
	r = WKRPixelRectUnion(a, b);
	CHECK(r.x == 1 && r.y == 0 && r.width == 10 && r.height == 6);
	r = WKRPixelRectUnion(WKRPixelRectMake(0, 0, 0, 0), a);
	CHECK(r.x == 1 && r.width == 3);

	// what a peer says of its surface
	CHECK(WKRSurfaceLayoutIsValid(100, 100, 400, 2 * 40960, 40960));
	CHECK(!WKRSurfaceLayoutIsValid(100, 100, 399, 2 * 40960, 40960));
	CHECK(!WKRSurfaceLayoutIsValid(100, 100, 400, 2 * 40960 - 1, 40960));
	CHECK(!WKRSurfaceLayoutIsValid(100, 100, 400, 2 * 40000, 39999));
	CHECK(!WKRSurfaceLayoutIsValid(100, 100, 400, 100, 0xFFFFFFFFFFFFFFFFull));
	CHECK(!WKRSurfaceLayoutIsValid(100000, 100000, 400000, 0xFFFFFFFFFFFFull, 0x7FFFFFFFFFFFull));
}

int main(void)
{
	testSurface();
	testLayout();
	testRoundTrip();
	testMalformed();
	if (failures != 0) {
		fprintf(stderr, "%d check(s) failed\n", failures);
		return 1;
	}
	printf("webkit runner wire format: all checks passed\n");
	return 0;
}
