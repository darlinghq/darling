// Copyright (C) 2026 Lubos Dolezel
//
// GetEventParameter() gives a parameter as the type it is asked for when that is not the type it was stored as and
// the value can be coerced: the QuickDraw and HIToolbox forms of points and rectangles into one another (a program
// that asks for the mouse location of a mouse event as typeQDPoint gets it), and the numbers the Apple Event Manager
// coerces. A value that cannot be coerced is errAECoercionFail and leaves the outputs alone, a wildcard desired type
// is paramErr, a buffer that is too small gets the beginning of the value and the size says how much there is.
//
// The expected results were observed on macOS 26.7.3 (x86_64), through the public API, with the same inputs. The
// conversion of a fraction to the QuickDraw form cuts toward zero, and 16 bit coordinates wrap.
// Needs no window system. Exits non-zero on failure.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static EventRef make(OSType type, const void *data, ByteCount size)
{
	EventRef event = NULL;
	CreateEvent(NULL, kEventClassMouse, kEventMouseDown, 0, kEventAttributeNone, &event);
	SetEventParameter(event, 'test', type, size, data);
	return event;
}

static void pointToQD(double x, double y, short h, short v)
{
	HIPoint point = { x, y };
	EventRef event = make(typeHIPoint, &point, sizeof(point));
	Point result = { 0x7777, 0x7777 };
	EventParamType actual = 0;
	ByteCount size = 0;
	OSStatus status = GetEventParameter(event, 'test', typeQDPoint, &actual, sizeof(result), &size, &result);
	if (status != noErr || actual != typeQDPoint || size != sizeof(Point) || result.h != h || result.v != v) {
		printf("FAIL HIPoint (%g, %g) as QDPoint: status %d actual %x size %lu h %d v %d, expected h %d v %d\n", x, y,
			(int) status, (unsigned) actual, (unsigned long) size, result.h, result.v, h, v);
		g_failures++;
	}
	ReleaseEvent(event);
}

static void numberTo(OSType from, const void *data, ByteCount size, OSType to, OSStatus expected, const void *expectedData, ByteCount expectedSize)
{
	EventRef event = make(from, data, size);
	unsigned char out[16];
	memset(out, 0xAA, sizeof(out));
	ByteCount actualSize = 0;
	EventParamType actual = 0;
	OSStatus status = GetEventParameter(event, 'test', to, &actual, sizeof(out), &actualSize, out);
	if (status != expected) {
		printf("FAIL %.4s as %.4s: status %d, expected %d\n", (char *) &from, (char *) &to, (int) status, (int) expected);
		g_failures++;
	} else if (status == noErr && (actual != to || actualSize != expectedSize || memcmp(out, expectedData, expectedSize) != 0)) {
		printf("FAIL %.4s as %.4s: wrong value or size %lu\n", (char *) &from, (char *) &to, (unsigned long) actualSize);
		g_failures++;
	}
	ReleaseEvent(event);
}

int main(void)
{
	// the mouse location: the HIPoint of the event, as the QuickDraw point
	pointToQD(100.5, 200.25, 100, 200);
	pointToQD(101.5, -1.5, 101, -1);
	pointToQD(-2.75, 3.999, -2, 3);
	pointToQD(40000, -40000, -25536, 25536);

	// the other direction
	{
		Point qd = { 77, 55 };	// v, h
		EventRef event = make(typeQDPoint, &qd, sizeof(qd));
		HIPoint point = { 0, 0 };
		EventParamType actual = 0;
		OSStatus status = GetEventParameter(event, 'test', typeHIPoint, &actual, sizeof(point), NULL, &point);
		CHECK(status == noErr && actual == typeHIPoint && point.x == 55 && point.y == 77);
		ReleaseEvent(event);
	}

	// rectangles
	{
		HIRect hr = { { 1.5, 2.5 }, { 30.5, 40.5 } };
		EventRef event = make(typeHIRect, &hr, sizeof(hr));
		Rect rc;
		CHECK(GetEventParameter(event, 'test', typeQDRectangle, NULL, sizeof(rc), NULL, &rc) == noErr);
		CHECK(rc.top == 2 && rc.left == 1 && rc.bottom == 43 && rc.right == 32);
		ReleaseEvent(event);
		Rect qr = { 1, 2, 3, 4 };	// top, left, bottom, right
		event = make(typeQDRectangle, &qr, sizeof(qr));
		HIRect back;
		CHECK(GetEventParameter(event, 'test', typeHIRect, NULL, sizeof(back), NULL, &back) == noErr);
		CHECK(back.origin.x == 2 && back.origin.y == 1 && back.size.width == 2 && back.size.height == 2);
		ReleaseEvent(event);
	}

	// the numbers
	{
		SInt16 s16 = 300; SInt32 s32 = 70000; float f = 2.5f; double d = 7.75; Boolean b = 1;
		SInt32 e32; SInt64 e64; double ed; SInt16 e16 = 300;
		e32 = 300; numberTo(typeSInt16, &s16, sizeof(s16), typeSInt32, noErr, &e32, sizeof(e32));
		e64 = 70000; numberTo(typeSInt32, &s32, sizeof(s32), typeSInt64, noErr, &e64, sizeof(e64));
		ed = 70000.0; numberTo(typeSInt32, &s32, sizeof(s32), typeIEEE64BitFloatingPoint, noErr, &ed, sizeof(ed));
		numberTo(typeSInt32, &s32, sizeof(s32), typeSInt16, errAECoercionFail, NULL, 0);
		numberTo(typeSInt16, &s16, sizeof(s16), typeSInt16, noErr, &e16, sizeof(e16));
		e32 = 2; numberTo(typeIEEE32BitFloatingPoint, &f, sizeof(f), typeSInt32, noErr, &e32, sizeof(e32));
		e32 = 8; numberTo(typeIEEE64BitFloatingPoint, &d, sizeof(d), typeSInt32, noErr, &e32, sizeof(e32));
		e32 = 1; numberTo(typeBoolean, &b, sizeof(b), typeSInt32, noErr, &e32, sizeof(e32));
		numberTo(typeSInt32, &s32, sizeof(s32), typeBoolean, errAECoercionFail, NULL, 0);
	}

	// not coercible, a wildcard, a small buffer, no buffer
	{
		HIPoint point = { 5, 6 };
		EventRef event = make(typeHIPoint, &point, sizeof(point));
		UInt32 out = 0x12345678;
		EventParamType actual = 0x41414141;
		ByteCount size = 0x77;
		CHECK(GetEventParameter(event, 'test', typeUInt32, &actual, sizeof(out), &size, &out) == errAECoercionFail);
		CHECK(out == 0x12345678 && actual == 0x41414141 && size == 0x77);
		CHECK(GetEventParameter(event, 'test', typeWildCard, &actual, sizeof(point), &size, &point) == paramErr);
		short small = 0x7777;
		CHECK(GetEventParameter(event, 'test', typeQDPoint, &actual, 2, &size, &small) == noErr);
		CHECK(size == sizeof(Point) && actual == typeQDPoint && small == 6);
		size = 0;
		CHECK(GetEventParameter(event, 'test', typeQDPoint, NULL, 0, &size, NULL) == noErr && size == sizeof(Point));
		CHECK(GetEventParameter(event, 'nope', typeQDPoint, NULL, sizeof(small), NULL, &small) == eventParameterNotFoundErr);
		ReleaseEvent(event);
	}

	// an event made from a CGEvent: its mouse location as the QuickDraw point
	{
		CGEventRef cg = CGEventCreateMouseEvent(NULL, kCGEventMouseMoved, CGPointMake(321, 123), kCGMouseButtonLeft);
		EventRef event = NULL;
		CHECK(cg != NULL && CreateEventWithCGEvent(NULL, cg, kEventAttributeNone, &event) == noErr);
		Point where = { 0, 0 };
		EventParamType actual = 0;
		CHECK(GetEventParameter(event, kEventParamMouseLocation, typeQDPoint, &actual, sizeof(where), NULL, &where) == noErr);
		CHECK(actual == typeQDPoint && where.h == 321 && where.v == 123);
		ReleaseEvent(event);
		CFRelease(cg);
	}

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
