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


// Host test of the script values of the WKWebView messages (WKR_MSG_MODERN_*): they use the
// encoding of RunnerProtocol/WKRValue.h, and a receiver checks a whole value with WKRValueSkip
// before it builds any object from it.

#include "WKRValue.h"
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static int skip(const WKRWriter* w, uint32_t* consumed)
{
	WKRReader r;
	int ok;
	WKRReaderInit(&r, w->bytes, w->length);
	ok = WKRValueSkip(&r);
	if (consumed != NULL)
		*consumed = r.offset;
	return ok;
}

// {"a": [true, 2.5, null, "x"]} followed by nothing
static void testNested(void)
{
	WKRWriter w;
	uint32_t consumed = 0;

	WKRWriterInit(&w);
	WKRValueWriteDictionary(&w, 1);
	WKRWriteCString(&w, "a");
	WKRValueWriteArray(&w, 4);
	WKRValueWriteBool(&w, 1);
	WKRValueWriteNumber(&w, 2.5);
	WKRValueWriteNull(&w);
	WKRValueWriteString(&w, "x", 1);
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

// An object of the sender is skipped whole: its methods and keys too.
static void testObject(void)
{
	WKRWriter w;
	uint32_t consumed = 0;

	WKRWriterInit(&w);
	WKRValueWriteArray(&w, 2);
	WKRValueWriteObject(&w, 3, "Thing:NSObject", 0, 1);
	WKRWriteCString(&w, "go");
	WKRWriteU32(&w, 2);
	WKRWriteU32(&w, 1);
	WKRWriteCString(&w, "size");
	WKRValueWriteUndefined(&w);
	CHECK(skip(&w, &consumed));
	CHECK(consumed == w.length);
	WKRWriterFree(&w);
}

static void testLimits(void)
{
	WKRWriter w;
	int i;

	// a count the body cannot hold
	WKRWriterInit(&w);
	WKRValueWriteArray(&w, 0xFFFFFFFFu);
	CHECK(!skip(&w, NULL));
	WKRWriterFree(&w);

	// an unknown tag
	WKRWriterInit(&w);
	WKRWriteU32(&w, 99);
	CHECK(!skip(&w, NULL));
	WKRWriterFree(&w);

	// nesting up to the limit (the innermost value counts as a level), and one past it
	for (i = 0; i < 2; i++)
	{
		int depth, levels = (int)WKR_VALUE_MAX_DEPTH - 1 + i;
		WKRWriterInit(&w);
		for (depth = 0; depth < levels; depth++)
			WKRValueWriteArray(&w, 1);
		WKRValueWriteUndefined(&w);
		CHECK(skip(&w, NULL) == (i == 0));
		WKRWriterFree(&w);
	}
}

int main(void)
{
	testNested();
	testObject();
	testLimits();
	if (failures != 0)
	{
		fprintf(stderr, "%d check(s) failed\n", failures);
		return 1;
	}
	printf("webkit runner script values: all checks passed\n");
	return 0;
}
