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

// ATSUI text layout objects: the text location, style runs, layout and line controls, soft line breaks and line breaking
// (ATSUBreakLine). The behaviour is the documented one (ATSUI Reference, "Text Layout Objects"); widths are in points.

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
	static const UniChar text[] = {'H','e','l','l','o',' ','w','o','r','l','d',' ','a','g','a','i','n','!','\r','N','e','x','t'};
	enum { kLength = 23 };
	ATSUStyle a, b;
	ATSUCreateStyle(&a);
	ATSUCreateStyle(&b);
	Fixed size = 20 << 16;
	ATSUAttributeTag tag = kATSUSizeTag;
	ByteCount bytes = sizeof(size);
	ATSUAttributeValuePtr value = &size;
	ATSUSetAttributes(b, 1, &tag, &bytes, &value);

	// Creation with runs
	UniCharCount runLengths[2] = {5, kATSUToTextEnd};
	ATSUStyle styles[2] = {a, b};
	ATSUTextLayout layout = NULL;
	expect("ATSUCreateTextLayoutWithTextPtr", ATSUCreateTextLayoutWithTextPtr(text, 0, kLength, kLength, 2, runLengths, styles, &layout) == noErr && layout);
	void* where = NULL;
	Boolean inHandle = true;
	UniCharArrayOffset offset = 99;
	UniCharCount length = 0, total = 0;
	expect("ATSUGetTextLocation", ATSUGetTextLocation(layout, &where, &inHandle, &offset, &length, &total) == noErr
			&& where == text && !inHandle && offset == 0 && length == kLength && total == kLength);
	ATSUStyle got = NULL;
	UniCharArrayOffset start = 0;
	UniCharCount runLength = 0;
	expect("ATSUGetRunStyle of the first run", ATSUGetRunStyle(layout, 2, &got, &start, &runLength) == noErr && got == a && start == 0 && runLength == 5);
	expect("ATSUGetRunStyle of the second run", ATSUGetRunStyle(layout, 5, &got, &start, &runLength) == noErr && got == b && start == 5 && runLength == kLength - 5);
	expect("ATSUGetRunStyle outside", ATSUGetRunStyle(layout, 500, &got, &start, &runLength) == kATSUInvalidTextRangeErr);
	// A style for part of a run splits it
	expect("ATSUSetRunStyle", ATSUSetRunStyle(layout, a, 8, 4) == noErr);
	expect("the run before", ATSUGetRunStyle(layout, 6, &got, &start, &runLength) == noErr && got == b && start == 5 && runLength == 3);
	expect("the new run", ATSUGetRunStyle(layout, 9, &got, &start, &runLength) == noErr && got == a && start == 8 && runLength == 4);
	expect("the run after", ATSUGetRunStyle(layout, 12, &got, &start, &runLength) == noErr && got == b && start == 12 && runLength == kLength - 12);
	expect("a run past the end", ATSUSetRunStyle(layout, a, 20, 10) == kATSUInvalidTextRangeErr);

	// Text that was inserted and deleted
	UniChar roomy[40];
	memcpy(roomy, text, sizeof(text));
	ATSUTextMoved(layout, roomy);
	ATSUGetTextLocation(layout, &where, NULL, NULL, NULL, NULL);
	expect("ATSUTextMoved", where == roomy);
	expect("ATSUTextInserted", ATSUTextInserted(layout, 9, 3) == noErr);
	ATSUGetTextLocation(layout, NULL, NULL, &offset, &length, &total);
	expect("the layout grew", length == kLength + 3 && total == kLength + 3);
	ATSUGetRunStyle(layout, 10, &got, &start, &runLength);
	expect("the inserted text has the style of the character before", got == a && start == 8 && runLength == 7);
	ATSUGetRunStyle(layout, 16, &got, &start, &runLength);
	expect("the runs behind moved", got == b && start == 15);
	expect("ATSUTextDeleted", ATSUTextDeleted(layout, 9, 3) == noErr);
	ATSUGetTextLocation(layout, NULL, NULL, &offset, &length, &total);
	expect("the layout shrank", length == kLength && total == kLength);
	ATSUGetRunStyle(layout, 9, &got, &start, &runLength);
	expect("the runs are as they were", got == a && start == 8 && runLength == 4);

	// Layout controls
	Fixed width = 100 << 16, gotWidth = 0;
	ATSUAttributeTag widthTag = kATSULineWidthTag;
	ByteCount widthBytes = sizeof(width);
	ATSUAttributeValuePtr widthValue = &width;
	ByteCount actual = 0;
	expect("a control that is not set", ATSUGetLayoutControl(layout, kATSULineWidthTag, sizeof(gotWidth), &gotWidth, &actual) == kATSUNotSetErr && gotWidth == 0);
	expect("ATSUSetLayoutControls", ATSUSetLayoutControls(layout, 1, &widthTag, &widthBytes, &widthValue) == noErr);
	expect("ATSUGetLayoutControl", ATSUGetLayoutControl(layout, kATSULineWidthTag, sizeof(gotWidth), &gotWidth, &actual) == noErr && gotWidth == width);
	expect("a style tag is not a layout control", ATSUSetLayoutControls(layout, 1, &tag, &bytes, &value) == kATSUInvalidAttributeTagErr);
	// The control of a line is the layout's, until the line has one of its own
	expect("a line gets the control of the layout", ATSUGetLineControl(layout, 0, kATSULineWidthTag, sizeof(gotWidth), &gotWidth, &actual) == noErr && gotWidth == width);
	Fixed lineWidth = 50 << 16;
	ATSUAttributeValuePtr lineValue = &lineWidth;
	expect("ATSUSetLineControls", ATSUSetLineControls(layout, 0, 1, &widthTag, &widthBytes, &lineValue) == noErr);
	expect("the line's own control", ATSUGetLineControl(layout, 0, kATSULineWidthTag, sizeof(gotWidth), &gotWidth, &actual) == noErr && gotWidth == lineWidth);
	expect("another line keeps the layout's", ATSUGetLineControl(layout, 19, kATSULineWidthTag, sizeof(gotWidth), &gotWidth, &actual) == noErr && gotWidth == width);
	ATSUTextLayout twin = NULL;
	expect("ATSUCreateAndCopyTextLayout", ATSUCreateAndCopyTextLayout(layout, &twin) == noErr && twin != layout);
	expect("the copy has the controls", ATSUGetLayoutControl(twin, kATSULineWidthTag, sizeof(gotWidth), &gotWidth, &actual) == noErr && gotWidth == width);
	expect("and the line controls", ATSUGetLineControl(twin, 0, kATSULineWidthTag, sizeof(gotWidth), &gotWidth, &actual) == noErr && gotWidth == lineWidth);
	expect("and the runs", ATSUGetRunStyle(twin, 9, &got, &start, &runLength) == noErr && start == 8 && runLength == 4);
	ATSUTextLayout empty = NULL;
	ATSUCreateTextLayout(&empty);
	ATSUSetTextPointerLocation(empty, text, 0, kLength, kLength);
	expect("ATSUCopyLayoutControls", ATSUCopyLayoutControls(layout, empty) == noErr
			&& ATSUGetLayoutControl(empty, kATSULineWidthTag, sizeof(gotWidth), &gotWidth, &actual) == noErr && gotWidth == width);
	expect("ATSUCopyLineControls", ATSUCopyLineControls(layout, 0, empty, 7) == noErr);
	expect("a layout without style runs", ATSUGetRunStyle(empty, 0, &got, &start, &runLength) == kATSUNoStyleRunsAssignedErr);
	expect("ATSUSetTextPointerLocation", ATSUSetTextPointerLocation(empty, text, 0, kLength, kLength) == noErr);
	ATSUGetTextLocation(empty, &where, NULL, &offset, &length, &total);
	expect("the text of a layout", where == text && length == kLength);
	expect("bad text range", ATSUSetTextPointerLocation(empty, text, 10, 100, kLength) == kATSUInvalidTextRangeErr);
	expect("ATSUSetTransientFontMatching", ATSUSetTransientFontMatching(empty, true) == noErr);

	// Soft line breaks
	UniCharArrayOffset breaks[4];
	ItemCount count = 9;
	expect("no soft breaks yet", ATSUGetSoftLineBreaks(layout, kATSUFromTextBeginning, kATSUToTextEnd, 4, breaks, &count) == noErr && count == 0);
	expect("ATSUSetSoftLineBreak", ATSUSetSoftLineBreak(layout, 12) == noErr && ATSUSetSoftLineBreak(layout, 6) == noErr && ATSUSetSoftLineBreak(layout, 12) == noErr);
	expect("ATSUGetSoftLineBreaks", ATSUGetSoftLineBreaks(layout, 0, kLength, 4, breaks, &count) == noErr && count == 2 && breaks[0] == 6 && breaks[1] == 12);
	expect("only the breaks of a range", ATSUGetSoftLineBreaks(layout, 7, 10, 4, breaks, &count) == noErr && count == 1 && breaks[0] == 12);
	expect("counting without a buffer", ATSUGetSoftLineBreaks(layout, 0, kLength, 0, NULL, &count) == noErr && count == 2);
	expect("a break outside the text", ATSUSetSoftLineBreak(layout, 0) == kATSUInvalidTextRangeErr && ATSUSetSoftLineBreak(layout, kLength) == kATSUInvalidTextRangeErr);
	expect("ATSUClearSoftLineBreaks", ATSUClearSoftLineBreaks(layout, 0, 8) == noErr
			&& ATSUGetSoftLineBreaks(layout, 0, kLength, 4, breaks, &count) == noErr && count == 1 && breaks[0] == 12);
	ATSUClearSoftLineBreaks(layout, 0, kATSUToTextEnd);

	// Line breaking: a wide line holds the text up to the end of the paragraph, a narrow one breaks earlier
	UniCharArrayOffset lineBreak = 0;
	OSStatus status = ATSUBreakLine(layout, 0, 2000 << 16, false, &lineBreak);
	expect("a wide line ends at the paragraph end", status == noErr && lineBreak == 19);
	status = ATSUBreakLine(layout, 19, 2000 << 16, false, &lineBreak);
	expect("the last line ends at the text end", status == noErr && lineBreak == kLength);
	UniCharArrayOffset narrow = 0;
	status = ATSUBreakLine(layout, 0, 90 << 16, false, &narrow);
	expect("a narrow line breaks before the end", (status == noErr || status == kATSULineBreakInWord) && narrow > 0 && narrow < 19);
	ATSUGetSoftLineBreaks(layout, 0, kLength, 4, breaks, &count);
	expect("a break that is not used as a soft one is not kept", count == 0);
	status = ATSUBreakLine(layout, 0, 90 << 16, true, &narrow);
	ATSUGetSoftLineBreaks(layout, 0, kLength, 4, breaks, &count);
	expect("a break used as a soft one is kept", count == 1 && breaks[0] == narrow);
	// A width that fits nothing still makes progress
	status = ATSUBreakLine(layout, 0, 1 << 16, false, &narrow);
	expect("a line is at least one character", narrow >= 1);
	// Words that do not fit: the break is in a word
	static const UniChar longWord[] = {'a','b','c','d','e','f','g','h','i','j','k','l','m','n','o','p','q','r','s','t'};
	ATSUTextLayout word = NULL;
	ATSUCreateTextLayoutWithTextPtr(longWord, 0, 20, 20, 1, (UniCharCount[]) {20}, (ATSUStyle[]) {b}, &word);
	status = ATSUBreakLine(word, 0, 30 << 16, false, &narrow);
	expect("a break in the middle of a word is reported", status == kATSULineBreakInWord && narrow > 0 && narrow < 20);
	expect("breaking at the end of the text", ATSUBreakLine(layout, kLength, 100 << 16, false, &lineBreak) == noErr && lineBreak == kLength);

	expect("ATSUDisposeTextLayout", ATSUDisposeTextLayout(word) == noErr && ATSUDisposeTextLayout(empty) == noErr
			&& ATSUDisposeTextLayout(twin) == noErr && ATSUDisposeTextLayout(layout) == noErr);
	expect("a pointer that is no layout", ATSUDisposeTextLayout(NULL) == kATSUInvalidTextLayoutErr);
	ATSUDisposeStyle(a);
	ATSUDisposeStyle(b);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
}
