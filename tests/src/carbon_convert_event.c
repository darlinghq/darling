// Copyright (C) 2026 Lubos Dolezel
//
// ConvertEventRefToEventRecord (Carbon Event Manager Reference; CarbonEventsCore.h): the classic form of a Carbon event. The values were
// observed black-box on Mojave 10.14.4 i386: an event without a classic form, or without what the record needs, gives false and a
// null event, which has the time of the event all the same.
//
// Build for i386 and run with `darling shell`.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (this call is 32-bit only)\n");
	return 0;
}
#else
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static EventRef make(OSType cls, UInt32 kind)
{
	EventRef event = NULL;

	CHECK(CreateEvent(NULL, cls, kind, 100.0, kEventAttributeNone, &event) == noErr);
	return event;
}

static void setModifiers(EventRef event, UInt32 modifiers)
{
	SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
}

static Boolean convert(EventRef event, EventRecord* record)
{
	memset(record, 0xAA, sizeof(*record));
	Boolean converted = ConvertEventRefToEventRecord(event, record);
	ReleaseEvent(event);
	CHECK(record->when == 6000);
	CHECK(converted == (record->what != nullEvent));
	return converted;
}

int main(void)
{
	EventRecord record;
	EventRef event;

	CHECK(!ConvertEventRefToEventRecord(NULL, &record));

	for (UInt32 kind = kEventMouseDown; kind <= kEventMouseUp; kind++)
	{
		EventKind what = kind == kEventMouseDown ? mouseDown : mouseUp;
		HIPoint location = { 70.5, 80.5 };
		EventMouseButton button = kEventMouseButtonSecondary;

		event = make(kEventClassMouse, kind);
		SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(location), &location);
		CHECK(!convert(event, &record));
		event = make(kEventClassMouse, kind);
		setModifiers(event, 0);
		CHECK(!convert(event, &record));

		event = make(kEventClassMouse, kind);
		SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(location), &location);
		setModifiers(event, cmdKey);
		CHECK(convert(event, &record));
		CHECK(record.what == what && record.message == 0 && record.where.h == 70 && record.where.v == 80 && record.modifiers == cmdKey);

		event = make(kEventClassMouse, kind);
		SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(location), &location);
		SetEventParameter(event, kEventParamMouseButton, typeMouseButton, sizeof(button), &button);
		setModifiers(event, 0);
		CHECK(convert(event, &record) && record.what == what && record.modifiers == controlKey);
	}
	event = make(kEventClassMouse, kEventMouseMoved);
	setModifiers(event, 0);
	CHECK(!convert(event, &record));

	static const struct { UInt32 kind; EventKind what; } keys[] = {
		{ kEventRawKeyDown, keyDown }, { kEventRawKeyRepeat, autoKey }, { kEventRawKeyUp, keyUp } };
	for (int i = 0; i < 3; i++)
	{
		char ch = 'a';
		UInt32 code = 12;

		event = make(kEventClassKeyboard, keys[i].kind);
		SetEventParameter(event, kEventParamKeyCode, typeUInt32, sizeof(code), &code);
		CHECK(!convert(event, &record));
		event = make(kEventClassKeyboard, keys[i].kind);
		SetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, sizeof(ch), &ch);
		SetEventParameter(event, kEventParamKeyCode, typeUInt32, sizeof(code), &code);
		setModifiers(event, shiftKey);
		CHECK(convert(event, &record));
		CHECK(record.what == keys[i].what && record.message == 0x0C61 && record.modifiers == shiftKey);
	}
	CHECK(!convert(make(kEventClassKeyboard, kEventRawKeyModifiersChanged), &record));

	Rect bounds = { 100, 100, 200, 200 };
	WindowRef window = NULL;
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, &bounds, &window) == noErr);
	static const struct { UInt32 kind; EventKind what; EventModifiers modifiers; } windowEvents[] = {
		{ kEventWindowUpdate, updateEvt, 0 }, { kEventWindowActivated, activateEvt, activeFlag }, { kEventWindowDeactivated, activateEvt, 0 } };
	for (int i = 0; i < 3; i++)
	{
		event = make(kEventClassWindow, windowEvents[i].kind);
		SetEventParameter(event, kEventParamDirectObject, typeWindowRef, sizeof(window), &window);
		CHECK(convert(event, &record));
		CHECK(record.what == windowEvents[i].what && record.message == (UInt32) window && record.modifiers == windowEvents[i].modifiers);
	}
	CHECK(!convert(make(kEventClassWindow, kEventWindowDrawContent), &record));

	CHECK(convert(make(kEventClassApplication, kEventAppActivated), &record) && record.what == osEvt && record.message == 0x01000001);
	CHECK(convert(make(kEventClassApplication, kEventAppDeactivated), &record) && record.what == osEvt && record.message == 0x01000000);
	CHECK(!convert(make(kEventClassMenu, kEventMenuBeginTracking), &record));

	printf(failures ? "FAILED: %d\n" : "PASSED\n", failures);
	return failures != 0;
}
#endif
