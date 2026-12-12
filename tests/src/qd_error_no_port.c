// Copyright (C) 2026 Lubos Dolezel
//
// QDError reports the memory, stack and region failures of QuickDraw operations (Imaging With QuickDraw, "QDError"). A pen, text,
// color or drawing call made while no port is current has nothing to draw into: it does nothing and leaves QDError alone, so a
// program that checks QDError afterwards does not find an error that no operation caused. A failure that is documented (a depth
// NewGWorld does not support is cDepthErr) is still reported.
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

static int failures;

#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void)
{
	Rect r = { 10, 10, 50, 50 };
	RgnHandle rgn = NewRgn();
	GWorldPtr world = NULL;
	GrafPtr port = (GrafPtr) 1;

	// a successful operation puts QDError at noErr; then no port is current
	CHECK(NewGWorld(&world, 32, &r, NULL, NULL, 0) == noErr && world);
	CHECK(QDError() == noErr);
	SetPort(NULL);
	GetPort(&port);
	CHECK(port == NULL);

	PenNormal();
	PenSize(2, 2);
	ForeColor(blackColor);
	BackColor(whiteColor);
	TextFont(1);
	TextSize(12);
	TextFace(bold);
	TextMode(srcOr);
	MoveTo(5, 5);
	Move(1, 1);
	LineTo(20, 20);
	Line(3, 3);
	ClipRect(&r);
	SetOrigin(0, 0);
	FrameRect(&r);
	PaintRect(&r);
	EraseRect(&r);
	InvertRect(&r);
	FrameOval(&r);
	PaintRoundRect(&r, 4, 4);
	GetClip(rgn);
	SetClip(rgn);
	DrawString("\pabc");
	CHECK(TextWidth("abc", 0, 3) == 0);
	CHECK(QDError() == noErr);

	// the failures the documentation names are still reported, and a port-less call after one leaves it as it is
	CHECK(NewGWorld(&world, 7, &r, NULL, NULL, 0) == cDepthErr);
	CHECK(QDError() == cDepthErr);
	PenNormal();
	MoveTo(1, 1);
	CHECK(QDError() == cDepthErr);

	DisposeRgn(rgn);
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
