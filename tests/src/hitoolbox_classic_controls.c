// Copyright (C) 2026 Lubos Dolezel
//
// NewControl with the classic control definition IDs (Macintosh Toolbox Essentials, Control Manager: pushButProc 0, checkBoxProc 1,
// radioButProc 2, scrollBarProc 16, each with 8 added to use the window's font): they make the buttons and the scroll bar, which are the
// Appearance Manager's controls on a system that has it. The control kinds are the ones of the Appearance controls. TrackControl
// with the mouse button up (nothing to track, no release to wait for) returns at once, runs no action procedure and gives the part
// under the mouse; it used to wait for a release that had happened already.
#include <Carbon/Carbon.h>
#include <stdio.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (the classic Control Manager calls: 32-bit only)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static const unsigned char pOK[] = { 2, 'O', 'K' }, pCheck[] = { 5, 'C', 'h', 'e', 'c', 'k' }, pRadio[] = { 5, 'R', 'a', 'd', 'i', 'o' },
	pEmpty[] = { 0 };
static int g_actions;

static void action(ControlRef c, ControlPartCode part)
{
	(void) c;
	(void) part;
	g_actions++;
}

// the kinds of the Appearance controls: kControlKindSignatureApple 'appl' with push, cbox, rdio and sbar
static OSType kindOf(ControlRef c)
{
	ControlKind kind;

	if (!c || GetControlKind(c, &kind) != noErr || kind.signature != 'appl')
		return 0;
	return kind.kind;
}

// Puts the release of the button in the event queue, where a tracking loop finds it after its first pass
static void postMouseUp(void)
{
	EventRef up = NULL;

	if (CreateEvent(NULL, kEventClassMouse, kEventMouseUp, GetCurrentEventTime(), kEventAttributeNone, &up) == noErr) {
		PostEventToQueue(GetMainEventQueue(), up, kEventPriorityStandard);
		ReleaseEvent(up);
	}
}

int main(void)
{
	Rect bounds = { 100, 100, 300, 400 };
	WindowRef window = NULL;

	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window) == noErr && window);
	Rect r = { 10, 10, 30, 110 };
	ControlRef push = NewControl(window, &r, pOK, true, 0, 0, 1, 0, 11);
	ControlRef check = NewControl(window, &r, pCheck, true, 1, 0, 1, 1, 12);
	ControlRef radio = NewControl(window, &r, pRadio, true, 0, 0, 1, 2, 13);
	ControlRef bar = NewControl(window, &r, pEmpty, true, 0, 0, 100, 16, 14);
	ControlRef pushFont = NewControl(window, &r, pOK, true, 0, 0, 1, 8, 15);
	ControlRef barFont = NewControl(window, &r, pEmpty, true, 0, 0, 100, 24, 16);

	CHECK(push != NULL && kindOf(push) == 'push');
	CHECK(check != NULL && kindOf(check) == 'cbox');
	CHECK(radio != NULL && kindOf(radio) == 'rdio');
	CHECK(bar != NULL && kindOf(bar) == 'sbar');
	CHECK(pushFont != NULL && kindOf(pushFont) == 'push');
	CHECK(barFont != NULL && kindOf(barFont) == 'sbar');
	if (check) {
		CHECK(GetControlValue(check) == 1);
		CHECK(GetControlReference(check) == 12);
	}
	if (bar) {
		CHECK(GetControlMaximum(bar) == 100);
		SetControlValue(bar, 40);
		CHECK(GetControlValue(bar) == 40);
	}
	if (check) {
		Point start = { 20, 50 };
		ControlPartCode part = TrackControl(check, start, NewControlActionUPP(action));

		CHECK(g_actions == 0);
		CHECK(part == kControlNoPart || part == kControlCheckBoxPart);
	}
	// (ControlActionUPP) -1 asks for the control's own action function (Macintosh Toolbox Essentials, Control Manager, TrackControl).
	// The click is on a part of the horizontal scroll bar; the release is in the queue already.
	if (bar) {
		Point arrow = { 20, 16 };

		SetControlValue(bar, 50);
		CHECK(TestControl(bar, arrow) != kControlNoPart && TestControl(bar, arrow) != kControlIndicatorPart);

		SetControlAction(bar, NewControlActionUPP(action));
		g_actions = 0;
		postMouseUp();
		CHECK(HandleControlClick(bar, arrow, 0, (ControlActionUPP) -1L) == TestControl(bar, arrow));
		CHECK(g_actions >= 1);
		// a record that holds -1 has no action function to run
		SetControlAction(bar, (ControlActionUPP) -1L);
		g_actions = 0;
		postMouseUp();
		CHECK(HandleControlClick(bar, arrow, 0, (ControlActionUPP) -1L) == TestControl(bar, arrow));
		CHECK(g_actions == 0);
		SetControlAction(bar, NULL);
	}
	// GetAuxiliaryControlRecord (Control Manager Reference): FALSE for a control whose color table was not changed, the handle of its
	// auxiliary control record all the same, owned by the control, with a cleared acRefCon the program may use; the same handle every time
	if (push) {
		AuxCtlHandle ac = NULL, again = NULL;

		CHECK(GetAuxiliaryControlRecord(push, &ac) == false && ac != NULL && *ac != NULL && (*ac)->acOwner == push && (*ac)->acRefCon == 0);
		if (ac)
			(*ac)->acRefCon = 4711;
		CHECK(GetAuxiliaryControlRecord(push, &again) == false && again == ac && (*again)->acRefCon == 4711);
		// the record refers to the default control color table (Macintosh Toolbox Essentials, "The Control Color Table Record"):
		// ctSize 3; the parts cFrameColor, cBodyColor and cTextColor
		CHECK(ac && (*ac)->acCTable != NULL);
		if (ac && (*ac)->acCTable) {
			struct { SInt32 ccSeed; SInt16 ccRider, ctSize; ColorSpec ctTable[4]; } *t = (void*) *(Handle) (*ac)->acCTable;

			CHECK(t->ctSize == 3 && t->ctTable[0].value == 0 && t->ctTable[1].value == 1 && t->ctTable[2].value == 2);
			CHECK(t->ctTable[0].rgb.red == 0 && t->ctTable[1].rgb.red == 0xFFFF && t->ctTable[2].rgb.red == 0);
		}
		ac = (AuxCtlHandle) 1;
		CHECK(GetAuxiliaryControlRecord(NULL, &ac) == false && ac == NULL);
		CHECK(GetAuxiliaryControlRecord(push, NULL) == false);
	}
	// an ID that is none of the classic ones and no Appearance one is still refused
	CHECK(NewControl(window, &r, pEmpty, true, 0, 0, 1, 7, 0) == NULL);
	DisposeWindow(window);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
#endif
