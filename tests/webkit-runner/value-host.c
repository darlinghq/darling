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

// Host test of the script value encoding of the WebKit runner protocol (WKRValue.h).

#include "WKRValue.h"
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static void testBytes(void)
{
	static const uint8_t expected[] = {
		2, 0, 0, 0, 1, 0, 0, 0,                          // true
		5, 0, 0, 0, 3, 0, 0, 0, 'a', 0, 'b', 0,          // "a\0b"
		6, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0,  // [undefined, null]
		9, 0, 0, 0, 7, 0, 0, 0                           // ref 7
	};
	WKRWriter w;
	WKRWriterInit(&w);
	WKRValueWriteBool(&w, 5);
	WKRValueWriteString(&w, "a\0b", 3);
	WKRValueWriteArray(&w, 2);
	WKRValueWriteUndefined(&w);
	WKRValueWriteNull(&w);
	WKRValueWriteRef(&w, 7);
	CHECK(!w.failed && w.length == sizeof(expected) && memcmp(w.bytes, expected, sizeof(expected)) == 0);
	WKRWriterFree(&w);
}

static void testRoundTrip(void)
{
	WKRWriter w;
	WKRReader r;
	WKRValue v;
	uint32_t length;
	const uint8_t* key;

	WKRWriterInit(&w);
	WKRValueWriteNumber(&w, -2.5);
	WKRValueWriteDate(&w, 1e9);
	WKRValueWriteDictionary(&w, 1);
	WKRWriteCString(&w, "k");
	WKRValueWriteNumber(&w, 3);
	WKRValueWriteObject(&w, 4, "DOMElement:DOMNode", WKR_OBJECT_DEFAULT_METHOD, 1);
	WKRWriteCString(&w, "go_");
	WKRWriteU32(&w, 1);
	WKRWriteU32(&w, 0);
	CHECK(!w.failed);

	WKRReaderInit(&r, w.bytes, w.length);
	CHECK(WKRValueRead(&r, &v, 0) && v.tag == WKR_VALUE_NUMBER && v.number == -2.5);
	CHECK(WKRValueRead(&r, &v, 0) && v.tag == WKR_VALUE_DATE && v.number == 1e9);
	CHECK(WKRValueRead(&r, &v, 0) && v.tag == WKR_VALUE_DICTIONARY && v.count == 1);
	key = WKRReadBytes(&r, &length, NULL);
	CHECK(length == 1 && key != NULL && key[0] == 'k');
	CHECK(WKRValueRead(&r, &v, 1) && v.number == 3);
	CHECK(WKRValueRead(&r, &v, 0) && v.tag == WKR_VALUE_OBJECT && v.handle == 4 && v.count == 1);
	CHECK(v.flags == WKR_OBJECT_DEFAULT_METHOD && v.length == 18 && memcmp(v.string, "DOMElement:DOMNode", 18) == 0);
	key = WKRReadBytes(&r, &length, NULL);
	CHECK(length == 3 && WKRReadU32(&r) == 1);
	CHECK(WKRValueReadCount(&r) == 0 && !r.failed && r.offset == r.length);
	WKRWriterFree(&w);
}

static int rejects(const uint32_t* words, unsigned count, unsigned depth)
{
	WKRWriter w;
	WKRReader r;
	WKRValue v;
	unsigned i;
	int ok;
	WKRWriterInit(&w);
	for (i = 0; i < count; i++)
		WKRWriteU32(&w, words[i]);
	WKRReaderInit(&r, w.bytes, w.length);
	ok = !WKRValueRead(&r, &v, depth) && r.failed;
	WKRWriterFree(&w);
	return ok;
}

static void testMalformed(void)
{
	static const uint32_t badTag[] = { 99 };
	static const uint32_t hugeArray[] = { WKR_VALUE_ARRAY, 0x7fffffff };
	static const uint32_t shortNumber[] = { WKR_VALUE_NUMBER, 0 };
	static const uint32_t longString[] = { WKR_VALUE_STRING, 100 };
	static const uint32_t nullString[] = { WKR_VALUE_STRING, 0xffffffffu };
	static const uint32_t zeroHandle[] = { WKR_VALUE_OBJECT, 0, 0, 0, 0 };
	static const uint32_t null[] = { WKR_VALUE_NULL };
	CHECK(rejects(badTag, 1, 0));
	CHECK(rejects(hugeArray, 2, 0));
	CHECK(rejects(shortNumber, 2, 0));
	CHECK(rejects(longString, 2, 0));
	CHECK(rejects(nullString, 2, 0));
	CHECK(rejects(zeroHandle, 5, 0));
	CHECK(rejects(null, 1, WKR_VALUE_MAX_DEPTH));
	CHECK(!rejects(null, 1, WKR_VALUE_MAX_DEPTH - 1));
	CHECK(rejects(null, 0, 0));
}

int main(void)
{
	testBytes();
	testRoundTrip();
	testMalformed();
	if (failures == 0)
		printf("script values: OK\n");
	return failures != 0;
}
