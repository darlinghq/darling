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

// The mouse: fakeX and fakeY are the counts it has moved altogether, and where the cursor is while the two are associated
static int associated = 1, takenX, takenY;

int CGAssociateMouseAndMouseCursorPosition(unsigned int connected) { associated = connected != 0; return 0; }
void CGGetLastMouseDelta(int *dx, int *dy) { *dx = fakeX - takenX; *dy = fakeY - takenY; takenX = fakeX; takenY = fakeY; }
unsigned int CGMainDisplayID(void) { return 1; }
unsigned long CGDisplayPixelsWide(unsigned int d) { (void) d; return 1001; }
unsigned long CGDisplayPixelsHigh(unsigned int d) { (void) d; return 501; }

static unsigned long long fakeNow = 1000;
ISpAbsoluteTime UpTime(void) { ISpAbsoluteTime t = { (unsigned int) (fakeNow >> 32), (unsigned int) fakeNow }; fakeNow += 1000; return t; }
ISpAbsoluteTime AbsoluteToNanoseconds(ISpAbsoluteTime t) { return t; }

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
	ISpBoolean active;
	unsigned long n, s;
	ISpBoolean was;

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
	CHECK(associated, "the mouse moves the cursor before it is activated");
	ISpDevices_Activate(1, mo);
	CHECK(!associated, "an activated mouse is disconnected from the cursor");
	ISpSuspend();
	CHECK(associated, "suspending gives the cursor back");
	ISpResume();
	CHECK(!associated, "resuming takes it again");
	fakeButton = 1;
	ISpElement_GetSimpleState(el[kFire], &s); CHECK(s == kISpButtonDown, "the mouse button is the fire button");
	fakeButton = 0;
	fakeX = 0; fakeY = 500;
	ISpElement_GetSimpleState(el[kXAxis], &s); CHECK(s == (unsigned long) kISpAxisMinimum, "pointer at the left edge: x minimum");
	ISpElement_GetSimpleState(el[kYAxis], &s); CHECK(s == (unsigned long) kISpAxisMaximum, "pointer at the bottom edge: y maximum");
	fakeX = 5000; fakeY = -20;
	ISpElement_GetSimpleState(el[kXAxis], &s); CHECK(s == (unsigned long) kISpAxisMaximum, "pointer beyond the right edge is clamped");
	ISpElement_GetSimpleState(el[kYAxis], &s); CHECK(s == (unsigned long) kISpAxisMinimum, "pointer above the screen is clamped");
	fakeX -= 500; fakeY += 250;          /* back from the edges the position stopped at */
	ISpElement_GetSimpleState(el[kXAxis], &s);
	CHECK(s > 0x7FFFFFF0ul && s < 0x80000010ul, "pointer in the middle: x in the middle (%lx)", s);
	ISpDevices_Deactivate(1, mo);
	CHECK(associated, "a deactivated mouse moves the cursor again");

	CHECK(ISpDevices_Activate(1, (ISpDeviceReference *) &list) == -50, "not a device is paramErr");
	ISpStop();
	ISpElement_DisposeVirtual(kCount, el);
	ISpElementList_Dispose(list);
	ISpShutdown();
	// added: extraction counts the devices of the system, classes, events, deltas, device element lists
	{
		ISpNeed n2[3];
		ISpElementReference e2[3], dev[32];
		ISpElementListReference dl;
		ISpElementInfo info;
		ISpMovementData mv;
		ISpAbsoluteTime t = { 0, 5000 }, us;
		ISpDPadConfigurationInfo dc;

		ISpStartup();
		CHECK(ISpDevices_Extract(0, &n, NULL) == 0 && n == 2, "two devices counted with no buffer");
		CHECK(ISpDevices_ActivateClass(kISpDeviceClass_Keyboard) == 0 && ISpDevice_IsActive(kb[0], &active) == 0 && active,
			"ActivateClass activates the keyboard");
		ISpDevices_ActivateClass(kISpDeviceClass_Mouse);
		n2[0] = need(kISpElementKind_Delta, kISpElementLabel_Delta_X, 0);
		n2[1] = need(kISpElementKind_Button, kISpElementLabel_Btn_Jump, 0);
		n2[2] = need(kISpElementKind_Movement, kISpElementLabel_None, 0);
		CHECK(ISpElement_NewVirtualFromNeeds(3, n2, e2, 0) == 0, "more needs");
		CHECK(ISpTickle() == 0, "tickle");
		key(0x08, 1); ISpTickle(); key(0x08, 0); ISpTickle();
		CHECK(ISpElement_GetNextEvent(e2[1], sizeof ev, &ev, &was) == 0 && was && ev.data == 1 && ev.when.lo,
			"a press seen by ISpTickle is queued");
		CHECK(ISpElement_GetNextEvent(e2[1], 4, &ev, &was) == -50 && was, "a short buffer errors");
		CHECK(ISpElement_GetNextEvent(e2[1], sizeof ev, &ev, &was) == 0 && !was, "and the event is gone");
		fakeX += 3; ISpElement_GetSimpleState(e2[0], &s);
		CHECK(s == 491, "delta is the mouse movement in inches: 3 counts of 400 to the inch (%lx)", s);
		ISpElement_GetSimpleState(e2[0], &s);
		CHECK(s == 0, "a delta read consumes it");
		fakeX += 4000; ISpElement_GetSimpleState(e2[0], &s);
		CHECK(s == 655360, "movement longer than the screen is wide is reported whole: 4000 counts are 10 inches (%lx)", s);
		{
			ISpNeed ny = need(kISpElementKind_Delta, kISpElementLabel_Delta_Y, 0);
			ISpElementReference ey;

			CHECK(ISpElement_NewVirtualFromNeeds(1, &ny, &ey, 0) == 0, "a Y delta");
			ISpElement_GetSimpleState(ey, &s);
			fakeY += 3; ISpElement_GetSimpleState(ey, &s);
			CHECK((long) s == -491, "QUIRK: the mouse pulled towards the user gives a negative Y delta (%ld)", (long) s);
			fakeY -= 3; ISpElement_GetSimpleState(ey, &s);
			CHECK(s == 491, "QUIRK: pushed away from the user it is positive (%lx)", s);
			ISpElement_DisposeVirtual(1, &ey);
		}
		key(kKeyRight, 1);
		CHECK(ISpElement_GetComplexState(e2[2], sizeof mv, &mv) == 0 && mv.direction == kISpPadRight &&
			mv.xAxis == (unsigned long) kISpAxisMaximum, "movement data");
		key(kKeyRight, 0);
		CHECK(ISpDevice_GetElementList(kb[0], &dl) == 0 && ISpElementList_ExtractByLabel(dl, kISpElementLabel_Btn_Fire, 32, &n, dev) == 0
			&& n == 1 && ISpElement_GetInfo(dev[0], &info) == 0 && info.theKind == kISpElementKind_Button, "keyboard element list");
		CHECK(ISpElementList_Dispose(dl) == -50, "a device list is read-only");
		key(kKeySpace, 1);
		ISpElement_GetSimpleState(dev[0], &s); CHECK(s == 1, "the device element follows its key");
		key(kKeySpace, 0);
		CHECK(ISpGetGlobalElementList(&dl) == 0 && ISpElementList_Extract(dl, 0, &n, NULL) == 0 && n == 14, "global list");
		CHECK(ISpElement_GetConfigurationInfo(e2[2], 2, &dc) == -50, "short configuration buffer");
		CHECK(ISpTimeToMicroseconds(&t, &us) == 0 && us.lo == 5 && us.hi == 0, "time in microseconds");
		CHECK(ISpDevices_DeactivateClass(kISpDeviceClass_Keyboard) == 0 && ISpDevice_IsActive(kb[0], &active) == 0 && !active,
			"DeactivateClass");
		{
			/* the mouse's list, by place */
			static const struct { ISpElementKind kind; ISpElementLabel label; } expected[5] = {
				{ kISpElementKind_Delta, kISpElementLabel_Delta_X }, { kISpElementKind_Delta, kISpElementLabel_Delta_Y },
				{ kISpElementKind_Button, kISpElementLabel_Btn_Fire }, { kISpElementKind_Axis, kISpElementLabel_Axis_XAxis },
				{ kISpElementKind_Axis, kISpElementLabel_Axis_YAxis } };
			int i, same = 1;

			CHECK(ISpDevice_GetElementList(mo[0], &dl) == 0 && ISpElementList_Extract(dl, 32, &n, dev) == 0 && n == 5, "mouse element list");
			for (i = 0; i < 5 && same; i++)
				same = ISpElement_GetInfo(dev[i], &info) == 0 && info.theKind == expected[i].kind && info.theLabel == expected[i].label;
			CHECK(same, "QUIRK: the mouse lists X movement, Y movement, button, pointer X, pointer Y");
		}
		{
			ISpNeed na[2] = { need(kISpElementKind_Axis, kISpElementLabel_Axis_XAxis, kISpNeedFlag_Axis_AlreadyDelta),
				need(kISpElementKind_Axis, kISpElementLabel_Axis_XAxis, 0) };
			ISpElementReference ea[2];

			CHECK(ISpElement_NewVirtualFromNeeds(2, na, ea, 0) == 0, "two X axes, one already a delta");
			fakeX = 0; ISpElement_GetSimpleState(ea[0], &s);
			ISpElement_GetSimpleState(ea[1], &s);
			fakeX = 800; ISpElement_GetSimpleState(ea[1], &s);
			CHECK(s != (unsigned long) kISpAxisMiddle, "the mouse moves a plain axis (%lx)", s);
			ISpElement_GetSimpleState(ea[0], &s);
			CHECK(s == (unsigned long) kISpAxisMiddle, "QUIRK: and leaves an axis flagged AlreadyDelta (%lx)", s);
			ISpElement_DisposeVirtual(2, ea);
		}
		ISpElement_DisposeVirtual(3, e2);
		ISpShutdown();
		CHECK(associated, "shutting down gives the cursor back");
	}
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
