// Copyright (C) 2026 Lubos Dolezel
//
// The Multilingual Text Engine (32-bit): text, selection, keys, undo, search, points and lines. Contract:
// Multilingual Text Engine Reference. The widths of the characters are those of the system, so nothing depends on
// them. Needs a window system.
//
// Build in the guest SDK: clang -arch i386 mlte_core.c -framework Carbon -o mlte_core
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static Boolean textIs(TXNObject object, const char* expected)
{
	Handle text = NULL;
	Boolean same;

	if (TXNGetDataEncoded(object, kTXNStartOffset, kTXNEndOffset, &text, kTXNTextData) != noErr || !text)
		return false;
	same = (size_t) GetHandleSize(text) == strlen(expected) && memcmp(*text, expected, strlen(expected)) == 0;
	DisposeHandle(text);
	return same;
}

static void type(TXNObject object, char c, EventModifiers modifiers)
{
	EventRecord event = { keyDown, (unsigned char) c, 0, { 0, 0 }, modifiers };

	TXNKeyDown(object, &event);
}

static void setText(TXNObject object, const char* text)
{
	CHECK(TXNSetData(object, kTXNTextData, text, strlen(text), kTXNStartOffset, kTXNEndOffset) == noErr);
}

static void test_data_and_selection(TXNObject object)
{
	const UniChar unicode[] = { 'a', 0x00E9, 0x4E2D, 'b' };
	Handle data = NULL;
	TXNOffset start = 99, end = 99;

	CHECK(TXNSetData(object, kTXNUnicodeTextData, unicode, sizeof(unicode), kTXNStartOffset, kTXNEndOffset) == noErr);
	CHECK(TXNDataSize(object) == sizeof(unicode));
	CHECK(TXNGetData(object, kTXNStartOffset, kTXNEndOffset, &data) == noErr && data);
	if (data)
	{
		CHECK(GetHandleSize(data) == sizeof(unicode) && memcmp(*data, unicode, sizeof(unicode)) == 0);
		DisposeHandle(data);
	}
	CHECK(TXNSetSelection(object, 1, 3) == noErr);
	TXNGetSelection(object, &start, &end);
	CHECK(start == 1 && end == 3 && !TXNIsSelectionEmpty(object));
	CHECK(TXNSetData(object, kTXNTextData, "xy", 2, kTXNUseCurrentSelection, kTXNUseCurrentSelection) == noErr);
	TXNGetSelection(object, &start, &end);
	CHECK(start == 3 && end == 3 && TXNDataSize(object) == 4 * sizeof(UniChar));
	TXNSelectAll(object);
	TXNGetSelection(object, &start, &end);
	CHECK(start == 0 && end == 4);
}

static void test_keys_and_undo(TXNObject object)
{
	TXNActionKey action = 99;
	TXNOffset start, end;

	setText(object, "");
	ItemCount changes = TXNGetChangeCount(object);

	CHECK(!TXNCanUndo(object, NULL));
	type(object, 'a', 0);
	type(object, 'b', 0);
	type(object, 'c', 0);
	CHECK(textIs(object, "abc"));
	CHECK(TXNGetChangeCount(object) > changes);
	// Typing without a break is one step
	CHECK(TXNCanUndo(object, &action) && action == kTXNTypingAction);
	TXNUndo(object);
	CHECK(textIs(object, ""));
	CHECK(TXNCanRedo(object, &action) && action == kTXNTypingAction);
	TXNRedo(object);
	CHECK(textIs(object, "abc"));
	type(object, 0x1C, 0);
	TXNGetSelection(object, &start, &end);
	CHECK(start == 2 && end == 2);
	type(object, 0x08, 0);
	CHECK(textIs(object, "ac"));
	type(object, 0x1D, shiftKey);
	TXNGetSelection(object, &start, &end);
	CHECK(start == 1 && end == 2);
	type(object, 'Z', 0);
	CHECK(textIs(object, "aZ"));
	TXNUndo(object);
	CHECK(textIs(object, "ac"));
}

static void test_scrap(TXNObject object)
{
	setText(object, "one two");
	CHECK(TXNSetSelection(object, 0, 3) == noErr);
	CHECK(TXNCopy(object) == noErr);
	CHECK(TXNIsScrapPastable());
	CHECK(TXNSetSelection(object, kTXNEndOffset, kTXNEndOffset) == noErr);
	CHECK(TXNPaste(object) == noErr);
	CHECK(textIs(object, "one twoone"));
	CHECK(TXNSetSelection(object, 0, 4) == noErr);
	CHECK(TXNCut(object) == noErr);
	CHECK(textIs(object, "twoone"));
	CHECK(TXNPaste(object) == noErr);
	CHECK(textIs(object, "one twoone"));
}

static OSStatus find(TXNObject object, const char* what, TXNMatchOptions options, TXNOffset* start, TXNOffset* end)
{
	TXNMatchTextRecord match = { what, (long) strlen(what), kTextEncodingMacRoman };

	return TXNFind(object, &match, kTXNTextData, options, kTXNStartOffset, kTXNEndOffset, NULL, 0, start, end);
}

static void test_find(TXNObject object)
{
	TXNOffset start, end;

	setText(object, "cats Cat cat");
	CHECK(find(object, "cat", 0, &start, &end) == noErr && start == 0 && end == 3);
	CHECK(find(object, "cat", kTXNEntireWordMask, &start, &end) == noErr && start == 9 && end == 12);
	CHECK(find(object, "cat", kTXNEntireWordMask | kTXNIgnoreCaseMask, &start, &end) == noErr && start == 5 && end == 8);
	CHECK(find(object, "dog", 0, &start, &end) == kTXNNoMatchErr);
}

static void test_points_and_lines(TXNObject object)
{
	TXNControlTag tag = kTXNWordWrapStateTag;
	TXNControlData data;
	ItemCount lines = 0;
	Fixed width = 0, height = 0;

	setText(object, "first\rsecond\r");
	CHECK(TXNGetLineCount(object, &lines) == noErr && lines == 3);
	for (TXNOffset offset = 0; offset <= 13; offset++)
	{
		Point point;
		TXNOffset back = 999;

		CHECK(TXNOffsetToPoint(object, offset, &point) == noErr);
		point.v += 1;
		CHECK(TXNPointToOffset(object, point, &back) == noErr && back == offset);
	}

	setText(object, "word word word word word word word word word word word word word word word word word word word word");
	data.uValue = kTXNNoAutoWrap;
	CHECK(TXNSetTXNObjectControls(object, false, 1, &tag, &data) == noErr);
	CHECK(TXNGetLineCount(object, &lines) == noErr && lines == 1);
	data.uValue = kTXNAutoWrap;
	CHECK(TXNSetTXNObjectControls(object, false, 1, &tag, &data) == noErr);
	CHECK(TXNGetLineCount(object, &lines) == noErr && lines > 1);
	CHECK(TXNGetLineMetrics(object, 0, &width, &height) == noErr && width > 0 && width <= (200 << 16) && height > 0);
	// TXNSetRectBounds: the view rectangle, and a destination rectangle whose width the lines wrap at
	Rect original, view = { 0, 0, 250, 150 }, got;
	TXNLongRect narrow = { 0, 0, 250, 60 }, none = { 0, 0, 0, 0 };
	ItemCount narrowLines = 0; // (lines holds the count at the view's own width)
	TXNGetViewRect(object, &original);
	TXNSetRectBounds(object, &view, NULL, false);
	TXNGetViewRect(object, &got);
	// the vertical scroll bar, 15 points wide, is inside the view rectangle
	CHECK(got.top == 0 && got.left == 0 && got.bottom == 250 && got.right == 135 && TXNGetLineCount(object, &lines) == noErr);
	TXNSetRectBounds(object, NULL, &narrow, true);
	CHECK(TXNGetLineCount(object, &narrowLines) == noErr && narrowLines > lines);
	TXNResizeFrame(object, 150, 250, 0); // (the size it has: only the destination rectangle changes)
	CHECK(TXNGetLineCount(object, &narrowLines) == noErr && narrowLines == lines);
	TXNSetRectBounds(object, NULL, &none, false);
	TXNSetViewRect(object, &original);
}

static void test_attributes(TXNObject object)
{
	TXNTypeAttributes attribute = { kTXNQDFontSizeAttribute, kTXNFontSizeAttributeSize, { 0 } };
	TXNContinuousFlags flags = 0;

	setText(object, "abcdef");
	attribute.data.dataValue = 24 << 16;
	CHECK(TXNSetTypeAttributes(object, 1, &attribute, 0, 3) == noErr);
	CHECK(TXNSetSelection(object, 0, 3) == noErr);
	attribute.data.dataValue = 0;
	CHECK(TXNGetContinuousTypeAttributes(object, &flags, 1, &attribute) == noErr);
	CHECK((flags & kTXNSizeContinuousMask) && attribute.data.dataValue == 24 << 16);
	TXNSelectAll(object);
	CHECK(TXNGetContinuousTypeAttributes(object, &flags, 1, &attribute) == noErr);
	CHECK(!(flags & kTXNSizeContinuousMask));
}

int main(void)
{
	Rect bounds = { 50, 50, 350, 250 }, frame = { 0, 0, 300, 200 };
	WindowRef window = NULL;
	TXNObject object = NULL;
	TXNFrameID frameID = 0;

	CHECK(TXNInitTextension(NULL, 0, 0) == noErr);
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &bounds, &window) == noErr && window);
	CHECK(TXNNewObject(NULL, window, &frame, kTXNWantVScrollBarMask, kTXNTextEditStyleFrameType, kTXNTextFile,
		kTXNSystemDefaultEncoding, &object, &frameID, NULL) == noErr && object);
	if (object)
	{
		ShowWindow(window);
		TXNFocus(object, true);
		test_data_and_selection(object);
		test_keys_and_undo(object);
		test_scrap(object);
		test_find(object);
		test_points_and_lines(object);
		test_attributes(object);
		TXNDraw(object, NULL);
		TXNDeleteObject(object);
	}
	if (window)
		DisposeWindow(window);
	TXNTerminateTextension();
	printf("%s: %d failures\n", g_failures ? "FAIL" : "PASS", g_failures);
	return g_failures != 0;
}
