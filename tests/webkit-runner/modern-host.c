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


// Host test of the script value format of the WKWebView messages (RunnerProtocol/WKRModern.h).

#include "WKRModern.h"
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static int skip(const WKRWriter* w, uint32_t* consumed)
{
	WKRReader r;
	int ok;
	WKRReaderInit(&r, w->bytes, w->length);
	ok = WKRSkipValue(&r);
	if (consumed != NULL)
		*consumed = r.offset;
	return ok;
}

// {"a": [true, 2.5, null]} followed by nothing
static void testNested(void)
{
	WKRWriter w;
	uint32_t consumed = 0;

	WKRWriterInit(&w);
	WKRWriteU32(&w, WKR_VALUE_DICT);
	WKRWriteU32(&w, 1);
	WKRWriteCString(&w, "a");
	WKRWriteU32(&w, WKR_VALUE_ARRAY);
	WKRWriteU32(&w, 3);
	WKRWriteU32(&w, WKR_VALUE_BOOL);
	WKRWriteU32(&w, 1);
	WKRWriteU32(&w, WKR_VALUE_NUMBER);
	WKRWriteF64(&w, 2.5);
	WKRWriteU32(&w, WKR_VALUE_NULL);
	CHECK(skip(&w, &consumed));
	CHECK(consumed == w.length);

	// cut short anywhere, it is rejected
	{
		uint32_t whole = w.length;
		for (w.length = 0; w.length < whole; w.length += 4)
			CHECK(!skip(&w, NULL));
		w.length = whole;
	}
	WKRWriterFree(&w);
}

static void testLimits(void)
{
	WKRWriter w;
	int i;

	// a count the body cannot hold
	WKRWriterInit(&w);
	WKRWriteU32(&w, WKR_VALUE_ARRAY);
	WKRWriteU32(&w, 0xFFFFFFFFu);
	CHECK(!skip(&w, NULL));
	WKRWriterFree(&w);

	// an unknown tag
	WKRWriterInit(&w);
	WKRWriteU32(&w, 99);
	CHECK(!skip(&w, NULL));
	WKRWriterFree(&w);

	// nesting up to the limit, and one past it
	for (i = 0; i < 2; i++)
	{
		int depth, levels = WKR_VALUE_MAX_DEPTH + i;
		WKRWriterInit(&w);
		for (depth = 0; depth < levels; depth++)
		{
			WKRWriteU32(&w, WKR_VALUE_ARRAY);
			WKRWriteU32(&w, 1);
		}
		WKRWriteU32(&w, WKR_VALUE_NONE);
		CHECK(skip(&w, NULL) == (i == 0));
		WKRWriterFree(&w);
	}
}

int main(void)
{
	testNested();
	testLimits();
	if (failures != 0)
	{
		fprintf(stderr, "%d check(s) failed\n", failures);
		return 1;
	}
	printf("webkit runner script values: all checks passed\n");
	return 0;
}
