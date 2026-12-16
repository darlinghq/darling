// Copyright (C) 2026 Lubos Dolezel
//
// A custom control: RegisterControlDefinition gives a control definition function (kControlDefProcPtr) for a definition ID, and
// NewControl with the procID 16 times that ID plus a variation code makes a control that the function draws, hit tests and
// disposes of (Control Manager Reference, "Defining Your Own Controls"; Macintosh Toolbox Essentials, Control Manager). The function
// gets the variation code, the control and the messages initCntl, drawCntl, testCntl and dispCntl; FindControl and TestControl
// answer with the part testCntl gives; the control keeps the value, minimum, maximum and reference constant it was made with; an ID
// that nothing registered makes no control.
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

static int g_init, g_draw, g_test, g_dispose;
static SInt16 g_varCode;
static SInt32 g_lastPoint;

static SInt32 definition(SInt16 varCode, ControlRef control, ControlDefProcMessage message, SInt32 param)
{
	g_varCode = varCode;
	switch (message)
	{
		case initCntl: g_init++; return 0;
		case drawCntl: g_draw++; return 0;
		case dispCntl: g_dispose++; return 0;
		case testCntl:
		{
			Rect r;

			g_test++;
			g_lastPoint = param;
			GetControlBounds(control, &r);
			Point p = { (short) (param >> 16), (short) (param & 0xFFFF) };
			return PtInRect(p, &r) ? 5 : 0;
		}
	}
	return 0;
}

int main(void)
{
	Rect bounds = { 100, 100, 300, 400 }, r = { 10, 10, 40, 90 };
	WindowRef window = NULL;
	static const unsigned char title[] = { 2, 'C', 'd' };
	ControlDefSpec spec = { kControlDefProcPtr, { definition } };

	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window) == noErr && window);
	ShowWindow(window);
	// nothing registered under 130 yet
	CHECK(NewControl(window, &r, title, true, 7, 3, 9, 130 * 16 + 2, 99) == NULL);
	CHECK(RegisterControlDefinition(130, &spec, NULL) == noErr);

	ControlRef c = NewControl(window, &r, title, true, 7, 3, 9, 130 * 16 + 2, 99);

	CHECK(c != NULL);
	if (c) {
		CHECK(g_init == 1 && g_varCode == 2);
		CHECK(g_draw >= 1);
		CHECK(GetControlValue(c) == 7 && GetControlMinimum(c) == 3 && GetControlMaximum(c) == 9);
		CHECK(GetControlReference(c) == 99);

		Point inside = { 20, 50 }, outside = { 100, 100 };
		ControlRef found = NULL;

		CHECK(TestControl(c, inside) == 5);
		CHECK(g_lastPoint == (20 << 16 | 50));
		CHECK(TestControl(c, outside) == 0);
		CHECK(FindControl(inside, window, &found) == 5 && found == c);
		CHECK(FindControl(outside, window, &found) == 0 && found == NULL);

		int draws = g_draw;

		SetControlValue(c, 8);
		CHECK(GetControlValue(c) == 8 && g_draw > draws);
		draws = g_draw;
		HiliteControl(c, 5);
		CHECK(GetControlHilite(c) == 5 && g_draw > draws);
		DisposeControl(c);
		CHECK(g_dispose == 1);
	}
	DisposeWindow(window);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
#endif
