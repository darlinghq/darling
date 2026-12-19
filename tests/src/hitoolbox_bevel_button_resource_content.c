// Copyright (C) 2026 Lubos Dolezel
//
// NewControl for a bevel button (procIDs 32..34): in the Appearance Manager's classic calling convention the low byte of the
// minimum value is the type of the content and the maximum value is the resource ID of the content (an icon suite for 1, a color icon
// for 2, a picture for 3, an ICON for 4), the high byte of the minimum value holds the behavior, and the initial value is the ID of the
// menu. GetControlData(kControlBevelButtonContentTag) reports the content it was given.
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

static const unsigned char pEmpty[] = { 0 };

int main(void)
{
	Rect bounds = { 100, 100, 300, 400 }, r = { 10, 10, 30, 30 };
	WindowRef window = NULL;

	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window) == noErr && window);
	ControlRef suite = NewControl(window, &r, pEmpty, true, 0, kControlContentIconSuiteRes, 136, kControlBevelButtonNormalBevelProc, 0);
	ControlRef cicn = NewControl(window, &r, pEmpty, true, 0, kControlContentCIconRes, 400, kControlBevelButtonSmallBevelProc, 0);
	ControlRef pict = NewControl(window, &r, pEmpty, true, 0, kControlContentPictRes, 12, kControlBevelButtonLargeBevelProc, 0);
	ControlRef text = NewControl(window, &r, pEmpty, true, 0, 0, 0, kControlBevelButtonNormalBevelProc, 0);
	ControlButtonContentInfo info;
	Size size = 0;

	CHECK(suite != NULL && cicn != NULL && pict != NULL && text != NULL);
	memset(&info, 0, sizeof(info));
	CHECK(GetControlData(suite, kControlEntireControl, kControlBevelButtonContentTag, sizeof(info), &info, &size) == noErr);
	CHECK(info.contentType == kControlContentIconSuiteRes && info.u.resID == 136);
	memset(&info, 0, sizeof(info));
	CHECK(GetControlData(cicn, kControlEntireControl, kControlBevelButtonContentTag, sizeof(info), &info, &size) == noErr);
	CHECK(info.contentType == kControlContentCIconRes && info.u.resID == 400);
	memset(&info, 0, sizeof(info));
	CHECK(GetControlData(pict, kControlEntireControl, kControlBevelButtonContentTag, sizeof(info), &info, &size) == noErr);
	CHECK(info.contentType == kControlContentPictRes && info.u.resID == 12);
	memset(&info, 0, sizeof(info));
	CHECK(GetControlData(text, kControlEntireControl, kControlBevelButtonContentTag, sizeof(info), &info, &size) == noErr);
	CHECK(info.contentType == kControlContentTextOnly);
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
#endif
