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

// Host test of the input event message bodies (WKRInputWire.h): every field survives the round
// trip, and truncated bodies are refused.

#include "WKRInputWire.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { failures++; fprintf(stderr, "line %d: %s\n", __LINE__, #x); } } while (0)

// Every prefix of the body must be refused.
#define CHECK_TRUNCATED(w, type, read) do { \
	uint32_t n; \
	for (n = 0; n < (w).length; n++) { \
		WKRReader t; type out; \
		memset(&out, 0, sizeof(out)); \
		WKRReaderInit(&t, (w).bytes, n); \
		CHECK(!read(&t, &out)); \
	} \
} while (0)

int main(void)
{
	WKRWriter w;
	WKRReader r;

	{
		WKRMouseInput in = { 6, 1.5, -2.25, 0x20000, 123.5, 2, 3, 0.5, 4, -5 }, out;
		WKRWriterInit(&w);
		WKRWriteMouseInput(&w, &in);
		WKRReaderInit(&r, w.bytes, w.length);
		CHECK(WKRReadMouseInput(&r, &out) && r.offset == w.length);
		CHECK(out.type == 6 && out.x == 1.5 && out.y == -2.25 && out.modifiers == 0x20000);
		CHECK(out.timestamp == 123.5 && out.clickCount == 2 && out.button == 3 && out.pressure == 0.5);
		CHECK(out.deltaX == 4 && out.deltaY == -5);
		CHECK_TRUNCATED(w, WKRMouseInput, WKRReadMouseInput);
		WKRWriterFree(&w);
	}
	{
		WKRScrollInput in = { 10, 20, 0x100000, 7, 0.1, -0.2, 1, -2, 1, 4, 8 }, out;
		WKRWriterInit(&w);
		WKRWriteScrollInput(&w, &in);
		WKRReaderInit(&r, w.bytes, w.length);
		CHECK(WKRReadScrollInput(&r, &out) && r.offset == w.length);
		CHECK(out.x == 10 && out.y == 20 && out.modifiers == 0x100000 && out.timestamp == 7);
		CHECK(out.deltaX == 0.1 && out.deltaY == -0.2 && out.scrollingDeltaX == 1 && out.scrollingDeltaY == -2);
		CHECK(out.precise == 1 && out.phase == 4 && out.momentumPhase == 8);
		CHECK_TRUNCATED(w, WKRScrollInput, WKRReadScrollInput);
		WKRWriterFree(&w);
	}
	{
		char characters[] = "\xc3\xa9", ignoring[] = "e";
		WKRKeyInput in = { 10, 0x80000, 9.25, 14, 1, characters, ignoring }, out;
		WKRWriterInit(&w);
		WKRWriteKeyInput(&w, &in);
		WKRReaderInit(&r, w.bytes, w.length);
		CHECK(WKRReadKeyInput(&r, &out) && r.offset == w.length);
		CHECK(out.type == 10 && out.modifiers == 0x80000 && out.timestamp == 9.25 && out.keyCode == 14);
		CHECK(out.isARepeat == 1);
		CHECK(out.characters && strcmp(out.characters, characters) == 0);
		CHECK(out.charactersIgnoringModifiers && strcmp(out.charactersIgnoringModifiers, "e") == 0);
		WKRKeyInputFree(&out);
		CHECK_TRUNCATED(w, WKRKeyInput, WKRReadKeyInput);
		WKRWriterFree(&w);
	}
	{
		// flags changed: no characters
		WKRKeyInput in = { 12, 0x20000, 1, 56, 0, NULL, NULL }, out;
		WKRWriterInit(&w);
		WKRWriteKeyInput(&w, &in);
		WKRReaderInit(&r, w.bytes, w.length);
		CHECK(WKRReadKeyInput(&r, &out));
		CHECK(out.characters == NULL && out.charactersIgnoringModifiers == NULL);
		WKRWriterFree(&w);
	}

	if (failures) {
		fprintf(stderr, "%d checks failed\n", failures);
		return 1;
	}
	return 0;
}
