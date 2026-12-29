// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

// NewDialog wants an item list; this one has no items (count minus one)
static Handle emptyItemList(void)
{
	Handle list = NULL;

	PtrToHand("\xff\xff", &list, 2);
	return list;
}

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

static Boolean filter(DialogRef dialog, EventRecord* event, short* item, void* context)
{
	CHECK(dialog == NULL && event != NULL && event->what == keyDown && context == item);
	*item = 3;
	return true;
}

static void test_parameters(void)
{
	Str255 saved[4], longest, roundTrip, word, empty;
	const unsigned char hello[] = { 5, 'h', 'e', 'l', 'l', 'o' };

	GetParamText(saved[0], saved[1], saved[2], saved[3]);
	memset(longest, 'a', sizeof(longest));
	longest[0] = 255;
	ParamText(hello, longest, (ConstStr255Param) "\0", hello);
	GetParamText(word, roundTrip, empty, NULL);
	CHECK(memcmp(word, hello, sizeof(hello)) == 0);
	CHECK(memcmp(roundTrip, longest, sizeof(longest)) == 0);
	CHECK(empty[0] == 0);
	GetParamText(NULL, NULL, NULL, word);
	CHECK(memcmp(word, hello, sizeof(hello)) == 0);
	ParamText(saved[0], saved[1], saved[2], saved[3]);
}

static void test_items(void)
{
	const Rect bounds = { 40, 40, 170, 260 }, box = { 8, 8, 24, 95 };
	DialogRef dialog = NewDialog(NULL, &bounds, NULL, false, 1, (WindowRef) -1, false, 0, emptyItemList());

	CHECK(dialog != NULL);
	if (!dialog)
		return;

	Handle data = NULL;
	OSStatus status = PtrToHand("abc", &data, 3);

	CHECK(status == noErr && data);
	if (status != noErr || !data)
	{
		DisposeDialog(dialog);
		return;
	}

	CHECK(InsertDialogItem(dialog, -1, kStaticTextDialogItem, data, &box) == paramErr);
	status = InsertDialogItem(dialog, 0, kStaticTextDialogItem | itemDisable, data, &box);

	CHECK(status == noErr);
	if (status == noErr)
	{
		DialogItemType type;
		Handle item;
		Rect actual;
		Str255 text;

		CHECK(CountDITL(dialog) == 1);
		GetDialogItem(dialog, 1, &type, &item, &actual);
		CHECK(type == (kStaticTextDialogItem | itemDisable));
		CHECK(EqualRect(&box, &actual));
		GetDialogItemText(item, text);
		CHECK(text[0] == 3 && memcmp(text + 1, "abc", 3) == 0);
		CHECK(RemoveDialogItems(dialog, 0, 1, false) == paramErr);
		CHECK(RemoveDialogItems(dialog, 1, 0, false) == paramErr);
		CHECK(RemoveDialogItems(dialog, 2, 1, false) == noErr && CountDITL(dialog) == 1);
		status = RemoveDialogItems(dialog, 1, 1, false);
		CHECK(status == noErr && CountDITL(dialog) == 0);
		if (status == noErr)
		{
			CHECK(GetHandleSize(data) == 3);
			DisposeHandle(data);
		}
	}
	else
		DisposeHandle(data);
	DisposeDialog(dialog);
}

static OSStatus sheetCommand(EventHandlerCallRef handler, EventRef event, void* context)
{
	HICommand command;

	if (GetEventParameter(event, kEventParamDirectObject, typeHICommand, NULL, sizeof(command), NULL, &command) == noErr)
		*(UInt32*) context = command.commandID;
	return noErr;
}

static void test_sheet(void)
{
	const Rect bounds = { 50, 50, 300, 450 };
	const EventTypeSpec type = { kEventClassCommand, kEventCommandProcess };
	WindowRef parent = NULL;
	DialogRef sheet = NULL;
	EventHandlerRef handler = NULL;
	UInt32 command = 0;

	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &bounds, &parent) == noErr);
	if (!parent)
		return;
	CHECK(InstallEventHandler(GetWindowEventTarget(parent), sheetCommand, 1, &type, &command, &handler) == noErr);
	CHECK(CreateStandardSheet(kAlertNoteAlert, CFSTR("Sheet"), NULL, NULL, GetWindowEventTarget(parent), &sheet) == noErr);
	if (sheet)
	{
		ShowWindow(parent);
		CHECK(ShowSheetWindow(GetDialogWindow(sheet), parent) == noErr);
		CHECK(CloseStandardSheet(sheet, kHICommandCancel) == noErr);
		EventRef event = NULL;

		if (!command && ReceiveNextEvent(1, &type, 0.1, true, &event) == noErr)
		{
			SendEventToEventTarget(event, GetEventDispatcherTarget());
			ReleaseEvent(event);
		}
		CHECK(command == kHICommandCancel);
	}
	if (handler)
		RemoveEventHandler(handler);
	DisposeWindow(parent);
}

int main(void)
{
	EventRecord event = { .what = keyDown };
	short item = 0;
	ModalFilterYDUPP upp = NewModalFilterYDUPP(filter);

	CHECK(upp != NULL);
	CHECK(InvokeModalFilterYDUPP(NULL, &event, &item, &item, upp) && item == 3);
	DisposeModalFilterYDUPP(upp);
	test_parameters();
	test_items();
	test_sheet();
	if (!failures)
		puts("PASS carbon_cb_dialogs");
	return failures != 0;
}
