/* Copyright (C) 2026 Lubos Dolezel */

#include <Carbon/Carbon.h>
#undef NDEBUG
#include <assert.h>
#include <string.h>
#include <unistd.h>

static const char expected[] = "http://example.invalid/path";
static unsigned filterCalls;

static Boolean acceptURL(char* url, Str255 display)
{
	++filterCalls;
	assert(strcmp(url, expected) == 0);
	return true;
}

static void enterURL(EventLoopTimerRef timer, void* context)
{
	WindowRef window = FrontWindow();
	DialogRef dialog = window ? GetDialogFromWindow(window) : NULL;
	if (!dialog)
		return;
	for (DialogItemIndex index = 1; index <= CountDITL(dialog); ++index) {
		DialogItemType itemType;
		Handle item;
		GetDialogItem(dialog, index, &itemType, &item, NULL);
		if ((itemType & ~itemDisable) != kEditTextDialogItem)
			continue;

		Str255 text = { sizeof(expected) - 1 };
		memcpy(text + 1, expected, sizeof(expected) - 1);
		SetDialogItemText(item, text);
		RemoveEventLoopTimer(timer);

		EventRef event;
		assert(CreateEvent(NULL, kEventClassKeyboard, kEventRawKeyDown, GetCurrentEventTime(),
			kEventAttributeUserEvent, &event) == noErr);
		UInt32 key = 36, modifiers = 0;
		char character = '\r';
		assert(SetEventParameter(event, kEventParamKeyCode, typeUInt32, sizeof(key), &key) == noErr);
		assert(SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers) == noErr);
		assert(SetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, sizeof(character), &character) == noErr);
		assert(PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard) == noErr);
		ReleaseEvent(event);
		return;
	}
}

int main(void)
{
	alarm(15);
	NSLDialogOptions options;
	assert(NSLGetDefaultDialogOptions(&options) == noErr);
	NSLURLFilterUPP filter = NewNSLURLFilterUPP(acceptURL);
	EventLoopTimerUPP input = NewEventLoopTimerUPP(enterURL);
	EventLoopTimerRef timer;
	assert(InstallEventLoopTimer(GetMainEventLoop(), 0.1, 0.1, input, NULL, &timer) == noErr);
	char* selected = NULL;
	assert(NSLStandardGetURL(&options, NULL, NULL, filter, "http", &selected) == noErr);
	assert(selected && strcmp(selected, expected) == 0 && filterCalls == 1);
	assert(NSLFreeURL(selected) == NULL);
	DisposeEventLoopTimerUPP(input);
	DisposeNSLURLFilterUPP(filter);
	return 0;
}
