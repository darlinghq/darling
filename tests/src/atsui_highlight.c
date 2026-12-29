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

// ATSUI cursor movement, object state and highlighting (ATSUI Reference). Highlighting needs QuickDraw regions and is
// only checked in 32-bit builds.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	// "Hello big world", then e with a combining acute accent and a surrogate pair
	static const UniChar text[] = {'H','e','l','l','o',' ','b','i','g',' ','w','o','r','l','d',' ','e',0x0301,0xD83D,0xDE00};
	enum { kLength = 20 };
	ATSUStyle style;
	ATSUTextLayout layout;
	UniCharCount runLength = kATSUToTextEnd;
	ATSUCreateStyle(&style);
	Boolean empty = false;
	expect("a new style is empty", ATSUStyleIsEmpty(style, &empty) == noErr && empty);
	Fixed size = 20 << 16;
	ATSUAttributeTag tag = kATSUSizeTag;
	ByteCount bytes = sizeof(size);
	ATSUAttributeValuePtr value = &size;
	ATSUSetAttributes(style, 1, &tag, &bytes, &value);
	expect("a style with a size is not", ATSUStyleIsEmpty(style, &empty) == noErr && !empty);
	URefCon refCon = 0;
	expect("style refCon", ATSUSetStyleRefCon(style, (URefCon) 42) == noErr && ATSUGetStyleRefCon(style, &refCon) == noErr && refCon == (URefCon) 42);
	expect("layout", ATSUCreateTextLayoutWithTextPtr(text, 0, kLength, kLength, 1, &runLength, &style, &layout) == noErr);
	expect("layout refCon", ATSUSetTextLayoutRefCon(layout, (URefCon) 7) == noErr && ATSUGetTextLayoutRefCon(layout, &refCon) == noErr && refCon == (URefCon) 7);

	UniCharArrayOffset at = 99;
	expect("next character", ATSUNextCursorPosition(layout, 0, kATSUByCharacter, &at) == noErr && at == 1);
	expect("next word", ATSUNextCursorPosition(layout, 0, kATSUByWord, &at) == noErr && at == 6);
	expect("previous word", ATSUPreviousCursorPosition(layout, 10, kATSUByWord, &at) == noErr && at == 6);
	expect("right is next in left to right text", ATSURightwardCursorPosition(layout, 6, kATSUByCharacter, &at) == noErr && at == 7);
	expect("left is previous", ATSULeftwardCursorPosition(layout, 6, kATSUByCharacter, &at) == noErr && at == 5);
	expect("a cluster is not split", ATSUNextCursorPosition(layout, 16, kATSUByCharacterCluster, &at) == noErr && at == 18);
	expect("a surrogate pair is not split", ATSUNextCursorPosition(layout, 18, kATSUByCharacter, &at) == noErr && at == 20);
	expect("back over the pair", ATSUPreviousCursorPosition(layout, 20, kATSUByCharacter, &at) == noErr && at == 18);
	expect("no movement past the end", ATSUNextCursorPosition(layout, kLength, kATSUByCharacter, &at) == noErr && at == kLength);
	expect("an offset outside", ATSUNextCursorPosition(layout, 100, kATSUByCharacter, &at) == kATSUInvalidTextRangeErr);

	ATSUCaret caret, edge;
	ATSUOffsetToPosition(layout, 6, true, &edge, NULL, NULL);
	expect("caret of an offset inside a word", ATSUOffsetToCursorPosition(layout, 8, true, kATSUByWord, &caret, NULL, NULL) == noErr && caret.fX == edge.fX);
	UniCharArrayOffset primary = 0;
	Boolean leading = false;
	expect("position to a word edge", ATSUPositionToCursorOffset(layout, edge.fX + (2 << 16), 0, kATSUByWord, &primary, &leading, NULL) == noErr && primary == 6);

	ATSUAttributeInfo info[4];
	ItemCount count = 99;
	Fixed width = 300 << 16;
	tag = kATSULineWidthTag;
	value = &width;
	ATSUSetLayoutControls(layout, 1, &tag, &bytes, &value);
	expect("all layout controls", ATSUGetAllLayoutControls(layout, info, 4, &count) == noErr && count == 1 && info[0].fTag == kATSULineWidthTag);
	expect("clear layout controls", ATSUClearLayoutControls(layout, kATSUClearAll, NULL) == noErr
			&& ATSUGetAllLayoutControls(layout, NULL, 0, &count) == noErr && count == 0);
	ItemCount breaks = 0;
	expect("batch line breaking", ATSUBatchBreakLines(layout, kATSUFromTextBeginning, kATSUToTextEnd, 80 << 16, &breaks) == noErr && breaks > 0);
	ItemCount soft = 0;
	expect("its breaks are set", ATSUGetSoftLineBreaks(layout, 0, kLength, 0, NULL, &soft) == noErr && soft == breaks);
	ATSUClearSoftLineBreaks(layout, 0, kLength);

#ifndef __LP64__
	enum { kWidth = 300, kHeight = 40 };
	static uint32_t pixels[kWidth * kHeight];
	memset(pixels, 0xFF, sizeof(pixels));
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, kWidth, kHeight, 8, kWidth * 4, space, kCGImageAlphaPremultipliedLast);
	tag = kATSUCGContextTag;
	bytes = sizeof(context);
	value = &context;
	ATSUSetLayoutControls(layout, 1, &tag, &bytes, &value);

	ATSUCaret from, to;
	ATSUOffsetToPosition(layout, 6, true, &from, NULL, NULL);
	ATSUOffsetToPosition(layout, 9, true, &to, NULL, NULL);
	RgnHandle region = NewRgn();
	expect("ATSUGetTextHighlight", ATSUGetTextHighlight(layout, 10 << 16, 10 << 16, 6, 3, region) == noErr);
	Rect box;
	GetRegionBounds(region, &box);
	int left = 10 + (from.fX >> 16), right = 10 + (to.fX >> 16);
	expect("the region spans the range", box.left >= left - 1 && box.left <= left + 1 && box.right >= right - 1 && box.right <= right + 2
			&& box.bottom - box.top >= 20);
	expect("an empty range gives an empty region", ATSUGetTextHighlight(layout, 10 << 16, 10 << 16, 6, 0, region) == noErr && EmptyRgn(region));
	expect("a range outside", ATSUGetTextHighlight(layout, 0, 0, 50, 3, region) == kATSUInvalidTextRangeErr);
	DisposeRgn(region);

	// the middle of the space before "big": row 10 from the bottom is in the line's box
	const int spaceX = 10 + (from.fX >> 16) - 2, inside = 10 + (from.fX >> 16) + 1, row = kHeight - 1 - 8;
	const uint32_t white = 0xFFFFFFFF;
	expect("ATSUHighlightText", ATSUHighlightText(layout, 10 << 16, 10 << 16, 5, 4) == noErr);
	expect("inversion darkens the background", pixels[row * kWidth + spaceX] != white);
	expect("ATSUUnhighlightText", ATSUUnhighlightText(layout, 10 << 16, 10 << 16, 5, 4) == noErr);
	expect("and restores it", pixels[row * kWidth + spaceX] == white && pixels[row * kWidth + inside] == white);

	ATSUUnhighlightData data = {kATSUBackgroundColor, {{0, 1, 0, 1}}};
	expect("ATSUSetHighlightingMethod", ATSUSetHighlightingMethod(layout, kRedrawHighlighting, &data) == noErr);
	expect("redraw without data", ATSUSetHighlightingMethod(layout, kRedrawHighlighting, NULL) == paramErr);
	ATSUHighlightText(layout, 10 << 16, 10 << 16, 5, 1);
	uint32_t highlighted = pixels[row * kWidth + spaceX + 1];
	expect("the highlight colour is painted", highlighted != white);
	ATSUUnhighlightText(layout, 10 << 16, 10 << 16, 5, 1);
	const unsigned char* p = (const unsigned char*) &pixels[row * kWidth + spaceX + 1];
	expect("and replaced by the background colour", p[0] < 16 && p[1] > 240 && p[2] < 16);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
#endif

	printf("%s\n", failures ? "FAILED" : "PASS: atsui_highlight");
	return failures != 0;
}
