// Copyright (C) 2026 Lubos Dolezel
// Checks of the automatic bindings of InputSprocket (keyboard and mouse to the elements by label and kind). The library source is
// compiled into this program with a keyboard and a mouse that the checks control, so that it runs on any host:
//
//   cc -std=gnu99 -Wall -I../../src/frameworks/InputSprocket/include bindings.c -o bindings && ./bindings
#include "../../src/frameworks/InputSprocket/src/inputsprocket.c"

#include <stdio.h>

static unsigned char fakeKeys[16];
static int fakeButton, fakeX, fakeY;

void GetKeys(unsigned char theKeys[16]) { memcpy(theKeys, fakeKeys, 16); }
void GetGlobalMouse(ISpPoint *where) { where->h = fakeX; where->v = fakeY; }
unsigned char Button(void) { return fakeButton; }
unsigned int CGMainDisplayID(void) { return 1; }
unsigned long CGDisplayPixelsWide(unsigned int d) { (void) d; return 1001; }
unsigned long CGDisplayPixelsHigh(unsigned int d) { (void) d; return 501; }

static int failures;
#define CHECK(cond, ...) do { int ok_ = (cond); printf("%s: ", ok_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
	if (!ok_) failures++; } while (0)

static void key(int code, int down)
{
	if (down) fakeKeys[code >> 3] |= 1 << (code & 7); else fakeKeys[code >> 3] &= ~(1 << (code & 7));
}

static ISpNeed need(ISpElementKind kind, ISpElementLabel label, unsigned long flags)
{
	ISpNeed n;

	memset(&n, 0, sizeof n);
	n.theKind = kind; n.theLabel = label; n.flags = flags;
	return n;
}

int main(void)
{
	enum { kFire, kPad, kXAxis, kYAxis, kQuit, kUtility, kCount };
	ISpNeed needs[kCount];
	ISpElementReference el[kCount];
	ISpElementListReference list;
	ISpElementEvent ev;
	ISpDeviceReference kb[2], mo[2];
	unsigned long n, s;
	unsigned char was;

	needs[kFire] = need(kISpElementKind_Button, kISpElementLabel_Btn_Fire, kISpNeedFlag_PolledOnly);
	needs[kPad] = need(kISpElementKind_DPad, kISpElementLabel_Pad_POV, kISpNeedFlag_PolledOnly | kISpNeedFlag_NoMultiConfig);
	needs[kXAxis] = need(kISpElementKind_Axis, kISpElementLabel_Axis_XAxis, kISpNeedFlag_PolledOnly);
	needs[kYAxis] = need(kISpElementKind_Axis, kISpElementLabel_Axis_YAxis, kISpNeedFlag_PolledOnly);
	needs[kQuit] = need(kISpElementKind_Button, kISpElementLabel_Btn_Quit, kISpNeedFlag_EventsOnly | kISpNeedFlag_NoConfig);
	needs[kUtility] = need(kISpElementKind_Button, 0x3F3F3F3F, kISpNeedFlag_Utility | kISpNeedFlag_EventsOnly);

	CHECK(ISpStartup() == 0 && ISpElement_NewVirtualFromNeeds(kCount, needs, el, 0) == 0, "elements from the needs");
	CHECK(ISpElementList_New(0, NULL, &list, 0) == 0, "list");
	ISpElementList_AddElements(list, 255, 1, &el[kQuit]);
	ISpElementList_AddElements(list, 256, 1, &el[kUtility]);
	CHECK(ISpDevices_ExtractByClass(kISpDeviceClass_Keyboard, 2, &n, kb) == 0 && n == 1, "one keyboard");
	CHECK(ISpDevices_ExtractByClass(kISpDeviceClass_Mouse, 2, &n, mo) == 0 && n == 1, "one mouse");
	CHECK(ISpInit(kCount, needs, el, 0x74657374, 0x756E6974, 0, 128, 0) == 0, "ISpInit");

	// not activated: no input is seen
	key(kKeySpace, 1);
	ISpElement_GetSimpleState(el[kFire], &s);
	CHECK(s == kISpButtonUp, "a device that is not activated gives nothing");
	ISpDevices_Activate(1, kb);
	ISpElement_GetSimpleState(el[kFire], &s);
	CHECK(s == kISpButtonDown, "the space bar is the fire button");
	ISpSuspend();
	ISpElement_GetSimpleState(el[kFire], &s);
	CHECK(s == kISpButtonUp, "nothing flows while suspended");
	ISpResume();
	key(kKeySpace, 0);

	// direction pad
	key(kKeyLeft, 1);
	ISpElement_GetSimpleState(el[kPad], &s); CHECK(s == kISpPadLeft, "left arrow: pad left");
	key(kKeyUp, 1);
	ISpElement_GetSimpleState(el[kPad], &s); CHECK(s == kISpPadUpLeft, "left and up arrows: pad up-left");
	key(kKeyLeft, 0); key(kKeyRight, 1);
	ISpElement_GetSimpleState(el[kPad], &s); CHECK(s == kISpPadUpRight, "right and up arrows: pad up-right");
	key(kKeyUp, 0); key(kKeyDown, 1);
	ISpElement_GetSimpleState(el[kPad], &s); CHECK(s == kISpPadDownRight, "right and down arrows: pad down-right");
	key(kKeyRight, 0);
	ISpElement_GetSimpleState(el[kPad], &s); CHECK(s == kISpPadDown, "down arrow: pad down");
	key(kKeyLeft, 1); key(kKeyRight, 1);
	ISpElement_GetSimpleState(el[kPad], &s); CHECK(s == kISpPadDown, "opposite arrows cancel (down remains)");
	key(kKeyLeft, 0); key(kKeyRight, 0); key(kKeyDown, 0);
	ISpElement_GetSimpleState(el[kPad], &s); CHECK(s == kISpPadIdle, "no arrow: pad idle");

	// axes
	ISpElement_GetSimpleState(el[kXAxis], &s); CHECK(s == (unsigned long) kISpAxisMiddle, "axis in the middle");
	key(kKeyLeft, 1);
	ISpElement_GetSimpleState(el[kXAxis], &s); CHECK(s == (unsigned long) kISpAxisMinimum, "left arrow: x axis minimum");
	key(kKeyLeft, 0); key(kKeyDown, 1);
	ISpElement_GetSimpleState(el[kYAxis], &s); CHECK(s == (unsigned long) kISpAxisMaximum, "down arrow: y axis maximum");
	key(kKeyDown, 0);

	// events of the list: the quit button is the escape key
	CHECK(ISpElementList_GetNextEvent(list, sizeof ev, &ev, &was) == 0 && !was, "no event while nothing changed");
	key(kKeyEscape, 1);
	CHECK(ISpElementList_GetNextEvent(list, sizeof ev, &ev, &was) == 0 && was && ev.element == el[kQuit] && ev.refCon == 255 &&
		ev.data == kISpButtonDown, "escape is an event of the quit button, with the refCon of its list entry");
	CHECK(ISpElementList_GetNextEvent(list, sizeof ev, &ev, &was) == 0 && !was, "the event is reported once");
	key(kKeyEscape, 0);
	CHECK(ISpElementList_GetNextEvent(list, sizeof ev, &ev, &was) == 0 && was && ev.data == kISpButtonUp, "the release is an event");
	key(kKeyEscape, 1);
	ISpElement_Flush(el[kQuit]);
	CHECK(ISpElementList_GetNextEvent(list, sizeof ev, &ev, &was) == 0 && !was, "flushing drops the pending change");
	key(kKeyEscape, 0);
	ISpElementList_GetNextEvent(list, sizeof ev, &ev, &was);

	// an unlabelled utility need stays idle
	key(kKeySpace, 1); key(kKeyReturn, 1);
	ISpElement_GetSimpleState(el[kUtility], &s); CHECK(s == kISpButtonUp, "a need no rule covers stays idle");
	key(kKeySpace, 0); key(kKeyReturn, 0);
	ISpDevices_Deactivate(1, kb);

	// mouse
	ISpDevices_Activate(1, mo);
	fakeButton = 1;
	ISpElement_GetSimpleState(el[kFire], &s); CHECK(s == kISpButtonDown, "the mouse button is the fire button");
	fakeButton = 0;
	fakeX = 0; fakeY = 500;
	ISpElement_GetSimpleState(el[kXAxis], &s); CHECK(s == (unsigned long) kISpAxisMinimum, "pointer at the left edge: x minimum");
	ISpElement_GetSimpleState(el[kYAxis], &s); CHECK(s == (unsigned long) kISpAxisMaximum, "pointer at the bottom edge: y maximum");
	fakeX = 5000; fakeY = -20;
	ISpElement_GetSimpleState(el[kXAxis], &s); CHECK(s == (unsigned long) kISpAxisMaximum, "pointer beyond the right edge is clamped");
	ISpElement_GetSimpleState(el[kYAxis], &s); CHECK(s == (unsigned long) kISpAxisMinimum, "pointer above the screen is clamped");
	fakeX = 500; fakeY = 250;
	ISpElement_GetSimpleState(el[kXAxis], &s);
	CHECK(s > 0x7FFFFFF0ul && s < 0x80000010ul, "pointer in the middle: x in the middle (%lx)", s);
	ISpDevices_Deactivate(1, mo);

	CHECK(ISpDevices_Activate(1, (ISpDeviceReference *) &list) == -50, "not a device is paramErr");
	ISpStop();
	ISpElement_DisposeVirtual(kCount, el);
	ISpElementList_Dispose(list);
	ISpShutdown();
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
