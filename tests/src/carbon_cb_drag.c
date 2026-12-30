// Copyright (C) 2026 Lubos Dolezel

// Drags and pasteboards. The expected results were observed on Mac OS X 10.14.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

#define PLAIN_TEXT CFSTR("com.apple.traditional-mac-plain-text")

static void test_drag_of_pasteboard(void)
{
	PasteboardRef pasteboard = NULL;
	DragRef drag = NULL;
	CFDataRef hello = CFDataCreate(NULL, (const UInt8*) "hello", 5);
	DragItemRef item = 0;
	UInt16 count = 0;
	FlavorType type = 0;
	char buffer[16];
	Size size = sizeof(buffer);

	CHECK(PasteboardCreate(kPasteboardUniqueName, &pasteboard) == noErr);
	CHECK(PasteboardClear(pasteboard) == noErr);
	CHECK(NewDragWithPasteboard(pasteboard, &drag) == noErr);
	CHECK(PasteboardPutItemFlavor(pasteboard, (PasteboardItemID) 7, PLAIN_TEXT, hello, 0) == noErr);
	CHECK(PasteboardPutItemFlavor(pasteboard, (PasteboardItemID) 7, CFSTR("org.darlinghq.test.nothing"), hello, 0) == noErr);

	CHECK(CountDragItems(drag, &count) == noErr && count == 1);
	CHECK(GetDragItemReferenceNumber(drag, 1, &item) == noErr && item == 7);
	CHECK(CountDragItemFlavors(drag, item, &count) == noErr && count == 1);
	if (count != 1)
		for (UInt16 i = 1; i <= count && i < 8; i++)
		{
			FlavorType extra = 0;
			GetFlavorType(drag, item, i, &extra);
			printf("flavor %u %08x\n", i, (unsigned) extra);
		}
	CHECK(GetFlavorType(drag, item, 1, &type) == noErr && type == 'TEXT');
	CHECK(GetFlavorData(drag, item, 'TEXT', buffer, &size, 0) == noErr && size == 5 && !memcmp(buffer, "hello", 5));
	CHECK(DisposeDrag(drag) == noErr);
	CFRelease(pasteboard);
	CFRelease(hello);
}

static void test_pasteboard_of_drag(void)
{
	DragRef drag = NULL;
	PasteboardRef pasteboard = NULL;
	PasteboardItemID item = 0;
	ItemCount count = 0;
	CFDataRef data = NULL;

	CHECK(NewDrag(&drag) == noErr);
	CHECK(AddDragItemFlavor(drag, 5, 'TEXT', "abc", 3, 0) == noErr);
	CHECK(GetDragPasteboard(drag, &pasteboard) == noErr && pasteboard != NULL);
	if (pasteboard)
	{
		CHECK(PasteboardGetItemCount(pasteboard, &count) == noErr && count == 1);
		CHECK(PasteboardGetItemIdentifier(pasteboard, 1, &item) == noErr && item == (PasteboardItemID) 5);
		CHECK(PasteboardCopyItemFlavorData(pasteboard, item, PLAIN_TEXT, &data) == noErr);
		CHECK(data && CFDataGetLength(data) == 3);
		if (data)
			CFRelease(data);
	}
	CHECK(DisposeDrag(drag) == noErr);
}

int main(void)
{
	test_drag_of_pasteboard();
	test_pasteboard_of_drag();
	if (!failures)
		puts("PASS carbon_cb_drag");
	return failures != 0;
}
