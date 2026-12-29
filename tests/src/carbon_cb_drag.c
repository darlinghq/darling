// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

int main(void)
{
	PasteboardRef board = NULL, obtained = NULL;
	DragRef drag = NULL;

	CHECK(PasteboardCreate(kPasteboardUniqueName, &board) == noErr && board);
	if (!board)
		return 1;
	CHECK(PasteboardClear(board) == noErr);
	CFDataRef original = CFDataCreate(NULL, (const UInt8*) "abc", 3);
	PasteboardItemID id = (PasteboardItemID) (uintptr_t) 71;

	CHECK(PasteboardPutItemFlavor(board, id, CFSTR("public.utf8-plain-text"), original, kPasteboardFlavorNoFlags) == noErr);
	CFRelease(original);
	CHECK(NewDragWithPasteboard(board, NULL) != noErr);
	CHECK(NewDragWithPasteboard(board, &drag) == noErr && drag);
	if (drag)
	{
		CHECK(GetDragPasteboard(drag, &obtained) == noErr && obtained);
		CHECK(GetDragPasteboard(drag, NULL) != noErr);
		CFRelease(board);
		board = NULL;

		CFDataRef copy = NULL;

		CHECK(PasteboardCopyItemFlavorData(obtained, id, CFSTR("public.utf8-plain-text"), &copy) == noErr);
		CHECK(copy && CFDataGetLength(copy) == 3 && CFDataGetBytePtr(copy)[2] == 'c');
		if (copy)
			CFRelease(copy);
		CHECK(DisposeDrag(drag) == noErr);
	}
	if (board)
		CFRelease(board);
	if (!failures)
		puts("PASS carbon_cb_drag");
	return failures != 0;
}
