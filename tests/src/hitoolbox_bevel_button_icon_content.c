// Copyright (C) 2026 Lubos Dolezel
//
// A bevel button with an icon suite as its content (Control Manager: CreateBevelButtonControl with kControlContentIconSuiteHandle,
// and a 'CNTL' resource's min/max naming a content resource) draws the icon in the middle of the button, at its own size. The suite
// here is a solid black 32 by 32 icon with a full mask: after Draw1Control the pixel at the middle of the button is black, and
// the same button without content has the light face of the bevel there.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (QuickDraw ports: 32-bit only)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int brightnessAt(WindowRef window, int x, int y)
{
	RGBColor c;
	GrafPtr saved;

	GetPort(&saved);
	SetPort(GetWindowPort(window));
	GetCPixel((short) x, (short) y, &c);
	SetPort(saved);
	return ((int) c.red + c.green + c.blue) / 3;
}

int main(void)
{
	Rect bounds = { 100, 100, 300, 400 }, r = { 20, 20, 44, 44 }, r2 = { 20, 80, 44, 104 };
	WindowRef window = NULL;
	ControlRef withIcon = NULL, plain = NULL;
	IconSuiteRef suite = NULL;
	Handle icon;
	ControlButtonContentInfo content;

	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &bounds, &window) == noErr && window);
	ShowWindow(window);
	SetPortWindowPort(window);
	ControlRef root;
	CHECK(CreateRootControl(window, &root) == noErr);
	CHECK(NewIconSuite(&suite) == noErr && suite);
	icon = NewHandle(256);
	CHECK(icon != NULL);
	memset(*icon, 0xFF, 256);
	CHECK(AddIconToSuite(icon, suite, 'ICN#') == noErr);
	memset(&content, 0, sizeof(content));
	content.contentType = kControlContentIconSuiteHandle;
	content.u.iconSuite = (Handle) suite;
	CHECK(CreateBevelButtonControl(window, &r, NULL, kControlBevelButtonNormalBevel, kControlBehaviorPushbutton, &content, 0, 0, 0,
		&withIcon) == noErr && withIcon);
	CHECK(CreateBevelButtonControl(window, &r2, NULL, kControlBevelButtonNormalBevel, kControlBehaviorPushbutton, NULL, 0, 0, 0,
		&plain) == noErr && plain);
	Draw1Control(withIcon);
	Draw1Control(plain);
	int iconPixel = brightnessAt(window, 32, 32), plainPixel = brightnessAt(window, 92, 32);

	CHECK(plainPixel > 0x8000);
	CHECK(iconPixel < 0x4000);
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
#endif
