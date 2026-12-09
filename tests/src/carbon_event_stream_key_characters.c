// Copyright (C) 2026 Lubos Dolezel
//
// The raw key events that Carbon reads from the window system's event stream: the Mac character code of the key
// (kEventParamKeyMacCharCodes, the char code of a classic key down record) and the repeat of a held key.
// The window system reports the arrow, function and editing keys as private-use Unicode characters (the NS*FunctionKey
// ones); the Mac character code of such a key is the control code of the constants of Events.h (kLeftArrowCharCode 28,
// kRightArrowCharCode 29, kUpArrowCharCode 30, kDownArrowCharCode 31, kHomeCharCode 1, kEndCharCode 4, kPageUpCharCode 11,
// kPageDownCharCode 12, kHelpCharCode 5, kDeleteCharCode 127, kFunctionKeyCharCode 16 for the function keys), while the Unicode
// parameter keeps the private-use character. A key that is held down is a kEventRawKeyRepeat, as the autorepeat flag of the
// CGEvent says (the kind is that of the CreateEventWithCGEvent quirk observed on macOS 10.14.4 and 26.7.3).
// The events are put into the stream the way the window system backends do it. i386 and x86_64 and ppc.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void _CGSEventStreamPost(CGEventRef event);

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// Posts a key event of the key code with the text, as a backend of the window system does
static void post(CGKeyCode key, bool down, UniChar text, bool repeat, CGEventFlags flags)
{
	CGEventRef event = CGEventCreateKeyboardEvent(NULL, key, down);

	CGEventSetFlags(event, flags);
	CGEventKeyboardSetUnicodeString(event, 1, &text);
	CGEventSetIntegerValueField(event, kCGKeyboardEventAutorepeat, repeat);
	_CGSEventStreamPost(event);
	CFRelease(event);
}

// The next raw key event of the queue, or NULL
static EventRef next(void)
{
	static const EventTypeSpec keys[] = {
		{ kEventClassKeyboard, kEventRawKeyDown }, { kEventClassKeyboard, kEventRawKeyRepeat }, { kEventClassKeyboard, kEventRawKeyUp }
	};
	EventRef event = NULL;

	if (ReceiveNextEvent(3, keys, 2.0, true, &event) != noErr)
		return NULL;
	return event;
}

static int macChar(EventRef event)
{
	char c = 0;

	if (GetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, NULL, sizeof(c), NULL, &c) != noErr)
		return -1;
	return (unsigned char) c;
}

static int unicode(EventRef event)
{
	UniChar text[4] = { 0 };

	if (GetEventParameter(event, kEventParamKeyUnicodes, typeUnicodeText, NULL, sizeof(text), NULL, text) != noErr)
		return -1;
	return text[0];
}

static void expect(const char *what, CGKeyCode key, UniChar text, int wanted)
{
	EventRef event;

	post(key, true, text, false, 0);
	event = next();
	if (!event) { printf("FAIL %s: no event\n", what); g_failures++; return; }
	if (GetEventKind(event) != kEventRawKeyDown || macChar(event) != wanted)
	{
		printf("FAIL %s: kind %u char code %d, wanted %d\n", what, (unsigned) GetEventKind(event), macChar(event), wanted);
		g_failures++;
	}
	if (text >= 0xF700 && unicode(event) != text)
	{
		printf("FAIL %s: unicode %x, wanted %x\n", what, unicode(event), text);
		g_failures++;
	}
	ReleaseEvent(event);
}

int main(void)
{
	// The first wait for events starts the reading of the stream: events posted before it wait there
	{
		EventRef none = NULL;

		ReceiveNextEvent(0, NULL, 0.3, false, &none);
	}
	// Letters and printable keys are what the text says
	expect("a", 0, 'a', 'a');
	expect("A", 0, 'A', 'A');
	expect("space", 49, ' ', ' ');
	expect("return", 36, 0x0D, 13);
	expect("keypad enter", 76, 0x03, 3);
	expect("escape", 53, 0x1B, 27);
	expect("tab", 48, 0x09, 9);
	// Arrow, navigation and function keys have the private-use text and the control code as the character code
	expect("left arrow", kVK_LeftArrow, 0xF702, kLeftArrowCharCode);
	expect("right arrow", kVK_RightArrow, 0xF703, kRightArrowCharCode);
	expect("up arrow", kVK_UpArrow, 0xF700, kUpArrowCharCode);
	expect("down arrow", kVK_DownArrow, 0xF701, kDownArrowCharCode);
	expect("home", kVK_Home, 0xF729, kHomeCharCode);
	expect("end", kVK_End, 0xF72B, kEndCharCode);
	expect("page up", kVK_PageUp, 0xF72C, kPageUpCharCode);
	expect("page down", kVK_PageDown, 0xF72D, kPageDownCharCode);
	expect("forward delete", kVK_ForwardDelete, 0xF728, kDeleteCharCode);
	expect("help", kVK_Help, 0xF746, kHelpCharCode);
	expect("F1", kVK_F1, 0xF704, kFunctionKeyCharCode);

	// A held key is a key down, then repeats, then a key up; the key up of a shifted letter is the capital
	{
		EventRef event;

		post(0, true, 'a', false, 0);
		event = next();
		CHECK(event && GetEventKind(event) == kEventRawKeyDown);
		if (event) ReleaseEvent(event);
		post(0, true, 'a', true, 0);
		event = next();
		CHECK(event && GetEventKind(event) == kEventRawKeyRepeat && macChar(event) == 'a');
		if (event) ReleaseEvent(event);
		post(0, false, 'a', false, 0);
		event = next();
		CHECK(event && GetEventKind(event) == kEventRawKeyUp && macChar(event) == 'a');
		if (event) ReleaseEvent(event);

		post(0, false, 'A', false, kCGEventFlagMaskShift);
		event = next();
		CHECK(event && GetEventKind(event) == kEventRawKeyUp && macChar(event) == 'A');
		if (event) ReleaseEvent(event);
	}
	if (g_failures == 0)
		printf("PASS carbon_event_stream_key_characters\n");
	return g_failures != 0;
}
