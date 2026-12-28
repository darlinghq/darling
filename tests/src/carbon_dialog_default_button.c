// Copyright (C) 2026 Lubos Dolezel
//
// How a dialog shows its default button. A program of the classic Mac OS gets the Dialog Manager's bold outline, with round
// corners and a gap to the button; a Carbon program gets no outline and the button in the default look. Neither gets anything in a
// dialog that did not call SetDialogDefaultItem(). Read back from the pixels of the window (CGWindowListCreateImage()). Needs a
// window system (X11 or Wayland).
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS carbon_dialog_default_button (dialogs of items are 32-bit only)\n");
	return 0;
}
#else
extern int64_t _HIWindowGetCGSWindowID(WindowRef window);

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void quitTimer(EventLoopTimerRef t, void* u) { QuitApplicationEventLoop(); }

static void spin(int ms)
{
	EventLoopTimerRef timer;

	InstallEventLoopTimer(GetMainEventLoop(), ms / 1000.0, 0, NewEventLoopTimerUPP(quitTimer), NULL, &timer);
	RunApplicationEventLoop();
	RemoveEventLoopTimer(timer);
}

static unsigned char* readPixels(WindowRef w, size_t* width, size_t* height)
{
	CGImageRef image = CGWindowListCreateImage(CGRectNull, kCGWindowListOptionIncludingWindow, (CGWindowID) _HIWindowGetCGSWindowID(w), kCGWindowImageBoundsIgnoreFraming);

	if (!image)
		return NULL;
	*width = CGImageGetWidth(image);
	*height = CGImageGetHeight(image);

	unsigned char* pixels = calloc(*width * *height, 4);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef ctx = CGBitmapContextCreate(pixels, *width, *height, 8, *width * 4, space, kCGImageAlphaPremultipliedLast);

	CGContextSetBlendMode(ctx, kCGBlendModeCopy);
	CGContextDrawImage(ctx, CGRectMake(0, 0, *width, *height), image);
	CGContextRelease(ctx);
	CGColorSpaceRelease(space);
	CGImageRelease(image);
	return pixels;
}

static int isBlack(const unsigned char* pixels, size_t width, int x, int y)
{
	const unsigned char* p = pixels + ((size_t) y * width + x) * 4;

	return p[0] < 60 && p[1] < 60 && p[2] < 60;
}

static int isLight(const unsigned char* pixels, size_t width, int x, int y)
{
	const unsigned char* p = pixels + ((size_t) y * width + x) * 4;

	return p[0] > 180 && p[1] > 180 && p[2] > 180;
}

static int isAccent(const unsigned char* pixels, size_t width, int x, int y)
{
	const unsigned char* p = pixels + ((size_t) y * width + x) * 4;

	return p[2] > 150 && p[2] > p[0] + 60;
}

// The colour half way down the blue of AppKit's default button, or half way down its pressed blue
static int isBlue(const unsigned char* pixels, size_t width, int x, int y, bool pressed)
{
	const unsigned char* p = pixels + ((size_t) y * width + x) * 4;
	const int want[2][3] = { { 62, 130, 252 }, { 45, 113, 242 } };

	for (int i = 0; i < 3; i++)
	{
		if (abs(p[i] - want[pressed][i]) > 9)
			return 0;
	}
	return 1;
}

// Pixels of the title, in the middle of the button, that pass the test
static int titlePixels(const unsigned char* pixels, size_t width, int (*test)(const unsigned char*, size_t, int, int))
{
	int count = 0;

	for (int y = 44; y < 57; y++)
	{
		for (int x = 88; x < 113; x++)
			count += test(pixels, width, x, y) != 0;
	}
	return count;
}

static int isWhite(const unsigned char* pixels, size_t width, int x, int y)
{
	const unsigned char* p = pixels + ((size_t) y * width + x) * 4;

	return p[0] > 225 && p[1] > 225 && p[2] > 225;
}

static void put16(unsigned char** p, int v) { *(*p)++ = (v >> 8) & 255; *(*p)++ = v & 255; }

// One button, "OK", of the frame 40 (top), 60 (left), 60, 140
static DialogRef makeDialog(void)
{
	unsigned char bytes[32], *p = bytes;
	Rect bounds = { 100, 100, 200, 300 };

	put16(&p, 0);                                                             // one item
	put16(&p, 0); put16(&p, 0);
	put16(&p, 40); put16(&p, 60); put16(&p, 60); put16(&p, 140);
	*p++ = kButtonDialogItem; *p++ = 2; *p++ = 'O'; *p++ = 'K';

	Handle items = NewHandle((Size) (p - bytes));

	memcpy(*items, bytes, (size_t) (p - bytes));
	return NewDialog(NULL, &bounds, "\p", true, plainDBox, (WindowRef) -1, false, 0, items);
}

// The default button of a Carbon dialog: blue with a white title, pressed darker, and gray with a black title while another
// window is the active one
static void checkStates(void)
{
	DialogRef dialog = makeDialog(), other;
	ControlRef button = NULL;
	size_t width = 0, height = 0;
	unsigned char* pixels;

	CHECK(dialog != NULL && SetDialogDefaultItem(dialog, 1) == noErr);
	CHECK(GetDialogItemAsControl(dialog, 1, &button) == noErr);
	SelectWindow(GetDialogWindow(dialog));
	DrawDialog(dialog);

#define SHOT() (spin(600), pixels = readPixels(GetDialogWindow(dialog), &width, &height))
	SHOT();
	CHECK(pixels && isBlue(pixels, width, 70, 50, false) && titlePixels(pixels, width, isWhite) > 5);
	free(pixels);

	HiliteControl(button, kControlButtonPart);
	SHOT();
	CHECK(pixels && isBlue(pixels, width, 70, 50, true) && titlePixels(pixels, width, isWhite) > 5);
	free(pixels);
	HiliteControl(button, 0);

	other = makeDialog();
	MoveWindow(GetDialogWindow(other), 400, 300, false);
	SelectWindow(GetDialogWindow(other));
	SHOT();
	CHECK(pixels && isLight(pixels, width, 70, 50) && titlePixels(pixels, width, isBlack) > 5);
	free(pixels);

	SelectWindow(GetDialogWindow(dialog));
	SHOT();
	CHECK(pixels && isBlue(pixels, width, 70, 50, false) && titlePixels(pixels, width, isWhite) > 5);
	free(pixels);
#undef SHOT
	DisposeDialog(other);
	DisposeDialog(dialog);
}

// What is shown: the outline (round corner, gap to the button), the button in the default look, or a plain button
static void checkDialog(bool classic, bool setDefault)
{
	DialogRef dialog = makeDialog();

	CHECK(dialog != NULL);
	if (!dialog)
		return;
	if (setDefault)
		CHECK(SetDialogDefaultItem(dialog, 1) == noErr);
	SelectWindow(GetDialogWindow(dialog));
	DrawDialog(dialog);
	spin(600);

	size_t width = 0, height = 0;
	unsigned char* pixels = readPixels(GetDialogWindow(dialog), &width, &height);

	CHECK(pixels != NULL);
	if (pixels && width >= 200 && height >= 100)
	{
		bool outline = classic && setDefault;

		// the outline is 3 pixels wide, its outer edge 4 pixels outside the button
		CHECK(isBlack(pixels, width, 57, 50) == outline);
		CHECK(isBlack(pixels, width, 100, 37) == outline);
		CHECK(isBlack(pixels, width, 142, 50) == outline);
		// round corners, and a gap between outline and button
		CHECK(isLight(pixels, width, 56, 36));
		CHECK(isLight(pixels, width, 59, 50));
		// inside the button, left of its title
		CHECK(isAccent(pixels, width, 70, 50) == (!classic && setDefault));
	}
	free(pixels);
	DisposeDialog(dialog);
}

// What a program uses to draw the outline itself (68k, PowerPC and Carbon callers share it): the corners are round with a pen of 3
static void checkFrameRoundRect(void)
{
	GWorldPtr world = NULL, saved;
	GDHandle device;
	Rect bounds = { 0, 0, 40, 100 };
	RGBColor color;

	CHECK(NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr);
	GetGWorld(&saved, &device);
	SetGWorld(world, NULL);
	CHECK(LockPixels(GetGWorldPixMap(world)));
	EraseRect(&bounds);
	PenSize(3, 3);
	FrameRoundRect(&bounds, 16, 16);
#define BLACK_AT(h, v) (GetCPixel(h, v, &color), color.red < 0x4000 && color.green < 0x4000 && color.blue < 0x4000)
	CHECK(!BLACK_AT(0, 0) && !BLACK_AT(99, 39) && !BLACK_AT(99, 0) && !BLACK_AT(0, 39));
	CHECK(BLACK_AT(50, 0) && BLACK_AT(50, 2) && !BLACK_AT(50, 3));
	CHECK(BLACK_AT(0, 20) && BLACK_AT(2, 20) && !BLACK_AT(3, 20));
#undef BLACK_AT
	PenNormal();
	SetGWorld(saved, device);
	DisposeGWorld(world);
}

int main(void)
{
	checkDialog(false, false);
	checkDialog(false, true);
	checkStates();
	checkFrameRoundRect();
	void (*setClassic)(Boolean) = (void (*)(Boolean)) dlsym(RTLD_DEFAULT, "_HIDialogsSetClassicProgram");

	CHECK(setClassic != NULL);
	if (setClassic)
		setClassic(true);
	checkDialog(true, false);
	checkDialog(true, true);
	printf(g_failures ? "FAIL carbon_dialog_default_button\n" : "PASS carbon_dialog_default_button\n");
	return g_failures != 0;
}
#endif
