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

// Host test of the plain C part of the legacy messages: frame refs and bounded list counts.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "WKRLegacyWire.h"

static int failures;

static void check(int condition, const char* what)
{
	if (!condition) {
		fprintf(stderr, "FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	static const unsigned char expected[] = {
		2, 0, 0, 0,  1, 0, 0, 0,  2, 0, 0, 0,  'a', 'b', 0, 0,
	};
	WKRWriter w;
	WKRReader r;
	WKRFrameRef frame;

	WKRWriterInit(&w);
	WKRWriteFrameRef(&w, 2, 1, "ab");
	check(w.length == sizeof(expected) && memcmp(w.bytes, expected, sizeof(expected)) == 0, "frame ref bytes");
	WKRReaderInit(&r, w.bytes, w.length);
	WKRReadFrameRef(&r, &frame);
	check(!r.failed && frame.frameID == 2 && frame.parentID == 1 && frame.name != NULL
		&& strcmp(frame.name, "ab") == 0, "frame ref round trip");
	free(frame.name);
	WKRWriterFree(&w);

	WKRWriterInit(&w);
	WKRWriteFrameRef(&w, 0, 0, NULL);
	WKRReaderInit(&r, w.bytes, w.length);
	WKRReadFrameRef(&r, &frame);
	check(r.failed, "frame ID 0 is rejected");
	free(frame.name);
	WKRWriterFree(&w);

	WKRWriterInit(&w);
	WKRWriteU32(&w, 2);
	WKRWriteU64(&w, 0);
	WKRReaderInit(&r, w.bytes, w.length);
	check(WKRReadCount(&r, 4) == 2 && !r.failed, "a count that fits");
	WKRReaderInit(&r, w.bytes, w.length);
	check(WKRReadCount(&r, 8) == 0 && r.failed, "a count that cannot fit");
	WKRReaderInit(&r, w.bytes, 2);
	check(WKRReadCount(&r, 4) == 0 && r.failed, "a truncated count");
	WKRWriterFree(&w);

	if (failures)
		return 1;
	puts("legacy wire: OK");
	return 0;
}
