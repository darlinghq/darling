// Copyright (C) 2026 Lubos Dolezel
//
// The classic Event Manager (32-bit) and the Command-key equivalents of the menu bar: WaitNextEvent() sends a key
// down to the handlers of the application before it hands the event out. A menu item's Command-key equivalent
// runs the item's command through the handlers (a handler that handles it takes the key), a raw key handler that
// handles the key takes it, and a key that nobody handled is returned as a key down record. The expected
// behaviour is that observed on macOS 10.14.4 (a QUIRK in ClassicEvents.c, mac-probes/rl1210-host5/cmdkey.c).
// The program has a classic window, as the programs of the classic Event Manager do.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS classic_event_manager_menu_keys (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kTestCommand = 'TEST', kKeyCodeT = 17 };

static int g_commandCalls, g_rawKeyCalls;
static OSStatus g_commandResult;

static OSStatus commandHandler(EventHandlerCallRef call, EventRef event, void *info)
{
	HICommand command;

	if (GetEventParameter(event, kEventParamDirectObject, typeHICommand, NULL, sizeof(command), NULL, &command) == noErr &&
		command.commandID == kTestCommand)
	{
		g_commandCalls++;
		return g_commandResult;
	}
	return eventNotHandledErr;
}

static OSStatus rawKeyHandler(EventHandlerCallRef call, EventRef event, void *info)
{
	g_rawKeyCalls++;
	return noErr;
}

// Posts a key down of the T key (with the Command key down, or not) to the event queue of the program
static void postKey(UInt32 modifiers)
{
	EventRef event;
	UInt32 code = kKeyCodeT;
	char character = 't';

	CHECK(CreateEvent(NULL, kEventClassKeyboard, kEventRawKeyDown, 0, kEventAttributeNone, &event) == noErr);
	SetEventParameter(event, kEventParamKeyCode, typeUInt32, sizeof(code), &code);
	SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
	SetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, sizeof(character), &character);
	CHECK(PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard) == noErr);
	ReleaseEvent(event);
}

// The key down records that WaitNextEvent() hands out in the next moments, and the handlers' calls
static int keyDownRecords(EventRecord *first)
{
	EventRecord record;
	int count = 0;

	for (int i = 0; i < 5; i++)
	{
		if (WaitNextEvent(keyDownMask, &record, 2, NULL) && record.what == keyDown)
		{
			if (count++ == 0)
				*first = record;
		}
	}
	return count;
}

static EventHandlerRef install(EventTypeSpec spec, EventHandlerProcPtr proc)
{
	EventHandlerRef ref = NULL;

	CHECK(InstallApplicationEventHandler(NewEventHandlerUPP(proc), 1, &spec, NULL, &ref) == noErr);
	return ref;
}

static void test_menu_key_equivalents(void)
{
	EventRecord record;
	MenuRef menu = NULL;
	MenuItemIndex index;
	EventHandlerRef handler;

	CHECK(CreateNewMenu(300, 0, &menu) == noErr);
	SetMenuTitleWithCFString(menu, CFSTR("Probe"));
	AppendMenuItemTextWithCFString(menu, CFSTR("Test"), 0, kTestCommand, &index);
	SetMenuItemCommandKey(menu, index, false, 'T');
	InsertMenu(menu, 0);
	DrawMenuBar();
	while (GetNextEvent(everyEvent, &record))
		;

	// A command handler that handles the command: the key is taken
	g_commandResult = noErr;
	handler = install((EventTypeSpec) { kEventClassCommand, kEventCommandProcess }, commandHandler);
	g_commandCalls = 0;
	postKey(cmdKey);
	CHECK(keyDownRecords(&record) == 0);
	CHECK(g_commandCalls == 1);

	// One that does not handle it: it is called once, and the key is returned as a key down record
	g_commandResult = eventNotHandledErr;
	g_commandCalls = 0;
	postKey(cmdKey);
	CHECK(keyDownRecords(&record) == 1);
	CHECK(g_commandCalls == 1);
	CHECK((record.message & charCodeMask) == 't' && ((record.message & keyCodeMask) >> 8) == kKeyCodeT);
	CHECK((record.modifiers & cmdKey) != 0);
	RemoveEventHandler(handler);

	// No handler: the key is returned
	g_commandCalls = 0;
	postKey(cmdKey);
	CHECK(keyDownRecords(&record) == 1);
	CHECK(g_commandCalls == 0);

	// Without the Command key the menu item is not involved
	g_commandResult = noErr;
	handler = install((EventTypeSpec) { kEventClassCommand, kEventCommandProcess }, commandHandler);
	postKey(0);
	CHECK(keyDownRecords(&record) == 1);
	CHECK(g_commandCalls == 0);
	RemoveEventHandler(handler);

	// A handler of the raw key event that handles the key takes it
	handler = install((EventTypeSpec) { kEventClassKeyboard, kEventRawKeyDown }, rawKeyHandler);
	g_rawKeyCalls = 0;
	postKey(0);
	CHECK(keyDownRecords(&record) == 0);
	CHECK(g_rawKeyCalls == 1);
	RemoveEventHandler(handler);

	DeleteMenu(300);
	DisposeMenu(menu);
}

int main(void)
{
	setbuf(stdout, NULL);
	Rect bounds = { 100, 100, 300, 400 };
	WindowRef window = NewCWindow(NULL, &bounds, "\pkeys", true, documentProc, (WindowRef) -1, true, 0);

	CHECK(window != NULL);
	SelectWindow(window);
	test_menu_key_equivalents();
	if (g_failures)
	{
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS classic_event_manager_menu_keys\n");
	return 0;
}

#endif
