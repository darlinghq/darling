// Copyright (C) 2026 Lubos Dolezel
//
// NewControl with the slider control definition IDs: kControlSliderProc (48) with the flags kControlSliderLiveFeedback (1),
// kControlSliderHasTickMarks (2), kControlSliderReverseDirection (4) and kControlSliderNonDirectional (8) added (Control Manager
// Reference, "Control Definition IDs"; the slider kind is 'sldr'). Every combination of the flags, 48 to 63, makes a slider; the IDs from 56 up used to
// make no control at all, as if they named a program-supplied definition function that does not exist.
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

int main(void)
{
	Rect bounds = { 100, 100, 300, 400 }, r = { 10, 10, 30, 160 };
	WindowRef window = NULL;
	static const unsigned char pEmpty[] = { 0 };
	short procID;

	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window) == noErr && window);
	if (!window)
		return 1;
	for (procID = kControlSliderProc; procID < kControlSliderProc + 16; procID++)
	{
		ControlRef slider = NewControl(window, &r, pEmpty, true, 30, 0, 100, procID, 0);
		ControlKind kind;

		if (!slider)
		{
			printf("FAIL: NewControl with procID %d made no control\n", procID);
			g_failures++;
			continue;
		}
		CHECK(GetControlKind(slider, &kind) == noErr && kind.signature == kControlKindSignatureApple && kind.kind == 'sldr');
		CHECK(GetControlMinimum(slider) == 0 && GetControlMaximum(slider) == 100 && GetControlValue(slider) == 30);
		DisposeControl(slider);
	}
	// an ID that names no control definition is still refused
	CHECK(NewControl(window, &r, pEmpty, true, 0, 0, 100, 7, 0) == NULL);
	DisposeWindow(window);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
#endif
