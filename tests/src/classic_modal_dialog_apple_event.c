// Copyright (C) 2026 Lubos Dolezel
//
// A program of the classic launcher (_HIClassicQueueAppleEvents) that asks something in a modal dialog while it starts up: an Apple event
// that came before (the one of its launch, for example) waits until the event loop of the program asks for it, no handler runs before
// AEProcessAppleEvent, and then the handler that the program installed after the dialog runs. Contract: Inside Macintosh:
// Interapplication Communication, "Accepting and Processing Apple Events". i386 only (the classic Event Manager is 32-bit). Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP classic_modal_dialog_apple_event (the classic Event Manager is 32-bit)\n");
	return 77;
}
#else

// (an event of our own: the system may send the event of a launch too)
enum { kEventClass = 'DlTs', kEventID = 'wait' };

static int calls, highLevelInFilter;
static UInt32 start;

static OSErr handler(const AppleEvent* event, AppleEvent* reply, long refCon)
{
	calls++;
	return noErr;
}

// Ends the dialog after a second
static Boolean filter(DialogRef dialog, EventRecord* event, DialogItemIndex* item)
{
	if (event->what == kHighLevelEvent)
		highLevelInFilter++;
	if (TickCount() - start < 60)
		return false;
	*item = 1;
	return true;
}

int main(void)
{
	void (*queue)(void) = (void (*)(void)) dlsym(RTLD_DEFAULT, "_HIClassicQueueAppleEvents");
	OSStatus (*receive)(const AppleEvent*) = (OSStatus (*)(const AppleEvent*)) dlsym(RTLD_DEFAULT, "_AEReceiveEvent");
	static const unsigned char items[] = { 0, 0, 0, 0, 0, 0, 0, 40, 0, 16, 0, 84, 0, 100, 4, 2, 'O', 'K' };
	Rect bounds = { 100, 100, 180, 300 };
	ProcessSerialNumber self = { 0, kCurrentProcess };
	AEAddressDesc target;
	AppleEvent event;
	Handle list;
	DialogRef dialog;
	DialogItemIndex item = 0;
	int failures = 0;

	if (!queue || !receive)
	{
		printf("FAIL: no classic event queue\n");
		return 1;
	}
	queue();
	if (AECreateDesc(typeProcessSerialNumber, &self, sizeof(self), &target) != noErr ||
		AECreateAppleEvent(kEventClass, kEventID, &target, kAutoGenerateReturnID, kAnyTransactionID, &event) != noErr ||
		receive(&event) != noErr)
	{
		printf("FAIL: no Apple event\n");
		return 1;
	}
	if (PtrToHand(items, &list, sizeof(items)) != noErr ||
		!(dialog = NewDialog(NULL, &bounds, "\p", true, dBoxProc, (WindowRef) -1, false, 0, list)))
	{
		printf("FAIL: no dialog\n");
		return 1;
	}
	start = TickCount();
	ModalDialog(NewModalFilterUPP(filter), &item);
	DisposeDialog(dialog);
	if (item != 1 || highLevelInFilter)
	{
		printf("FAIL: item %d, %d high-level events in the filter function\n", item, highLevelInFilter);
		failures++;
	}

	AEInstallEventHandler(kEventClass, kEventID, NewAEEventHandlerUPP(handler), 0, false);

	Boolean found = false;

	for (UInt32 until = TickCount() + 180; !found && TickCount() < until;)
	{
		EventRecord record;

		if (!WaitNextEvent(everyEvent, &record, 6, NULL))
			continue;
		if (record.what == updateEvt)
		{
			BeginUpdate((WindowRef) record.message);
			EndUpdate((WindowRef) record.message);
		}
		else if (record.what == kHighLevelEvent && record.message == kEventClass)
		{
			OSErr err = AEProcessAppleEvent(&record);

			found = true;
			if (err != noErr || calls != 1)
			{
				printf("FAIL: AEProcessAppleEvent gave %d, %d calls of the handler\n", err, calls);
				failures++;
			}
		}
	}
	if (!found)
	{
		printf("FAIL: the event loop got no high-level event after the dialog\n");
		failures++;
	}
	if (!failures)
		printf("PASS classic_modal_dialog_apple_event\n");
	return failures ? 1 : 0;
}
#endif
