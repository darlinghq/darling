// Copyright (C) 2026 Lubos Dolezel
//
// A WindowPtr is a GrafPtr (32-bit, the classic Window Manager and QuickDraw): the pointer that NewCWindow, FrontWindow and
// the window list give out is the address of the window's own graphics port, so that a program written for the classic
// Toolbox can pass it to SetPort or GetGWorldPixMap and read its fields as a CWindowRecord.
// Contract: Inside Macintosh: Macintosh Toolbox Essentials, "Window Manager" (a WindowRecord starts with the window's
// GrafPort; the fields windowKind, visible, hilited, goAwayFlag, strucRgn, contRgn, updateRgn, titleHandle, nextWindow and
// refCon), and Inside Macintosh: Imaging With QuickDraw (CGrafPort and the pixel map of a port). The offsets are those
// of the records of those books: a CGrafPort is 108 bytes, a CWindowRecord has 48 bytes of window fields after it.
// i386 and ppc only. Build:
//   guest-cc.sh -a i386 -t 10.9 -o t classic_window_record.c -framework Carbon -Wl,-sdk_version,10.5
// Needs a window system.
#include <Carbon/Carbon.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifndef __LP64__

#pragma pack(push, 2)
// The fields of a CWindowRecord after its CGrafPort, 108 bytes into the record
struct WindowFields
{
	SInt16 windowKind;
	Boolean visible, hilited, goAwayFlag, spareFlag;
	RgnHandle strucRgn, contRgn, updateRgn;
	Handle windowDefProc, dataHandle;
	Handle titleHandle;
	SInt16 titleWidth;
	Handle controlList;
	WindowRef nextWindow;
	Handle windowPic;
	SInt32 refCon;
};
#pragma pack(pop)

enum {
	kPortPixMapAt = 2, kPortVersionAt = 6, kPortRectAt = 16, kClipRgnAt = 28, kRgbFgAt = 36, kPnLocAt = 48, kPnSizeAt = 52,
	kPnVisAt = 66, kTxFontAt = 68, kTxModeAt = 72, kTxSizeAt = 74, kWindowFieldsAt = 108
};

// A pascal string made of a C string (the "\p" literals need a compiler flag that the other slices do not all have)
static ConstStr255Param pstr(Str255 out, const char* c)
{
	out[0] = (unsigned char) strlen(c);
	memcpy(out + 1, c, out[0]);
	return out;
}

static const void* at(WindowPtr window, unsigned offset)
{
	return (const char*) window + offset;
}

static const struct WindowFields* fields(WindowPtr window)
{
	return at(window, kWindowFieldsAt);
}

static int rectEqual(Rect a, Rect b)
{
	return a.top == b.top && a.left == b.left && a.bottom == b.bottom && a.right == b.right;
}

static Rect boundsOf(RgnHandle rgn)
{
	Rect r = { 0, 0, 0, 0 };

	if (rgn)
		GetRegionBounds(rgn, &r);
	return r;
}

static void test_window_is_its_port(void)
{
	Rect bounds = { 100, 120, 300, 520 };
	Str255 title;
	pstr(title, "Record");
	WindowPtr window = NewCWindow(NULL, &bounds, title, true, documentProc, (WindowPtr) -1, true, 0x12345);

	CHECK(window != NULL);
	if (!window)
		return;
	CGrafPtr port = GetWindowPort(window);
	CHECK((void*) port == (void*) window);

	// QuickDraw takes the window as the port
	SetPort((GrafPtr) window);
	GrafPtr current = NULL;
	GetPort(&current);
	CHECK(current == (GrafPtr) window);
	CHECK(IsValidWindowPtr(window));

	// GetGWorldPixMap(window) is the pixel map of the window's port, which has memory
	PixMapHandle pixMap = GetGWorldPixMap((GWorldPtr) window);
	CHECK(pixMap != NULL && pixMap == GetPortPixMap(port));
	CHECK(pixMap && *pixMap != NULL);
	if (pixMap && *pixMap) {
		CHECK((*pixMap)->baseAddr != NULL);
		CHECK(GetPixDepth(pixMap) == 32);
		CHECK(GetPixRowBytes(pixMap) >= 400 * 4);
		Rect pixBounds;
		GetPixBounds(pixMap, &pixBounds);
		CHECK(pixBounds.right - pixBounds.left == 400 && pixBounds.bottom - pixBounds.top == 200);
	}
	CHECK(*(PixMapHandle*) at(window, kPortPixMapAt) == pixMap);

	// The CGrafPort fields are those of the port: a color port the size of the content
	Rect portRect;
	GetPortBounds(port, &portRect);
	CHECK(rectEqual(*(const Rect*) at(window, kPortRectAt), portRect));
	CHECK(portRect.right - portRect.left == 400 && portRect.bottom - portRect.top == 200);
	CHECK((*(const UInt16*) at(window, kPortVersionAt) & 0xC000) == 0xC000);
	CHECK(GetPortBitMapForCopyBits(port) != NULL);

	// What the program does to the port shows in its record, and what it writes there is the port's state
	MoveTo(7, 9);
	CHECK(((const Point*) at(window, kPnLocAt))->h == 7 && ((const Point*) at(window, kPnLocAt))->v == 9);
	PenSize(3, 2);
	CHECK(((const Point*) at(window, kPnSizeAt))->h == 3 && ((const Point*) at(window, kPnSizeAt))->v == 2);
	TextFont(3);
	TextSize(12);
	CHECK(*(const SInt16*) at(window, kTxFontAt) == 3);
	CHECK(*(const SInt16*) at(window, kTxSizeAt) == 12);
	RGBColor red = { 0xFFFF, 0, 0 };
	RGBForeColor(&red);
	const RGBColor* fg = at(window, kRgbFgAt);
	CHECK(fg->red == 0xFFFF && fg->green == 0 && fg->blue == 0);
	HidePen();
	CHECK(*(const SInt16*) at(window, kPnVisAt) < 0);
	ShowPen();
	CHECK(*(const SInt16*) at(window, kPnVisAt) == 0);

	// Drawing and the pixel map are the same pixels: a pixel written to the base address is the one QuickDraw reads
	uint32_t* row = (uint32_t*) ((char*) (*pixMap)->baseAddr + 5 * GetPixRowBytes(pixMap));
	row[6] = 0x0000FF00; // green, in the byte order of the processor
	RGBColor got = { 0, 0, 0 };
	GetCPixel(6, 5, &got);
	CHECK(got.red == 0 && got.green == 0xFFFF && got.blue == 0);
	PenNormal();
	RGBForeColor(&red);
	Rect paint = { 20, 20, 30, 30 };
	PaintRect(&paint);
	uint32_t painted = ((uint32_t*) ((char*) (*pixMap)->baseAddr + 25 * GetPixRowBytes(pixMap)))[25];
	CHECK(painted == 0x00FF0000 || painted == 0xFFFF0000);

	// The clipping region is the one behind the handle in the record: a change of it that no QuickDraw call sees takes effect
	Rect clip = { 0, 0, 40, 40 };
	ClipRect(&clip);
	RgnHandle clipRgn = *(const RgnHandle*) at(window, kClipRgnAt);
	CHECK(clipRgn != NULL);
	if (clipRgn) {
		SetRectRgn(clipRgn, 0, 0, 10, 10);
		RGBColor blue = { 0, 0, 0xFFFF };
		RGBForeColor(&blue);
		PaintRect(&paint);
		GetCPixel(25, 25, &got);
		CHECK(got.red == 0xFFFF && got.blue == 0);
		SetRectRgn(clipRgn, 0, 0, 100, 100);
		PaintRect(&paint);
		GetCPixel(25, 25, &got);
		CHECK(got.red == 0 && got.blue == 0xFFFF);
	}
	DisposeWindow(window);
}

static void test_window_fields(void)
{
	Rect bounds = { 150, 200, 350, 600 };
	Str255 title;
	pstr(title, "Title one");
	WindowPtr window = NewCWindow(NULL, &bounds, title, false, documentProc, (WindowPtr) -1, true, 0x12345);

	CHECK(window != NULL);
	if (!window)
		return;
	const struct WindowFields* f = fields(window);
	CHECK(sizeof(struct WindowFields) == 48);
	CHECK(f->windowKind == userKind);
	CHECK(f->visible == false);
	CHECK(f->goAwayFlag == true);
	CHECK(f->refCon == 0x12345);
	CHECK(f->windowKind == GetWindowKind(window));

	// the regions, in global coordinates: the content, and the structure, which the title bar and the frame enlarge
	Rect content = { 0, 0, 0, 0 }, structure = { 0, 0, 0, 0 };
	GetWindowBounds(window, kWindowContentRgn, &content);
	GetWindowBounds(window, kWindowStructureRgn, &structure);
	CHECK(rectEqual(content, bounds));
	CHECK(rectEqual(boundsOf(f->contRgn), content));
	CHECK(rectEqual(boundsOf(f->strucRgn), structure));
	CHECK(structure.top < content.top);

	// the title is a pascal string in a handle
	CHECK(f->titleHandle != NULL && *f->titleHandle != NULL);
	if (f->titleHandle && *f->titleHandle) {
		const unsigned char* name = (const unsigned char*) *f->titleHandle;
		CHECK(name[0] == 9 && memcmp(name + 1, "Title one", 9) == 0);
	}
	Str255 other;
	SetWTitle(window, pstr(other, "Other"));
	CHECK(f->titleHandle && *f->titleHandle && ((unsigned char*) *f->titleHandle)[0] == 5 && memcmp(*f->titleHandle + 1, "Other", 5) == 0);

	// visible, hilited, kind, refCon follow the window
	ShowWindow(window);
	CHECK(f->visible == true && f->visible == IsWindowVisible(window));
	CHECK(f->hilited == IsWindowHilited(window));
	HideWindow(window);
	CHECK(f->visible == false);
	ShowWindow(window);
	SetWindowKind(window, 77);
	CHECK(f->windowKind == 77);
	// windowKind is the program's to write as well, as a desk accessory does with its driver reference number
	((struct WindowFields*) f)->windowKind = -5;
	HideWindow(window);
	ShowWindow(window);
	CHECK(f->windowKind == -5 && GetWindowKind(window) == -5);
	SetWindowKind(window, 77);
	SetWRefCon(window, 0x2468);
	CHECK(f->refCon == 0x2468 && GetWRefCon(window) == 0x2468);
	HiliteWindow(window, false);
	CHECK(f->hilited == false);
	HiliteWindow(window, true);
	CHECK(f->hilited == true);

	// the window moves
	MoveWindow(window, 300, 260, false);
	GetWindowBounds(window, kWindowContentRgn, &content);
	GetWindowBounds(window, kWindowStructureRgn, &structure);
	CHECK(content.left == 300 && rectEqual(boundsOf(f->contRgn), content));
	CHECK(rectEqual(boundsOf(f->strucRgn), structure));
	SizeWindow(window, 300, 120, true);
	GetWindowBounds(window, kWindowContentRgn, &content);
	CHECK(content.right - content.left == 300 && content.bottom - content.top == 120);
	CHECK(rectEqual(boundsOf(f->contRgn), content));

	// the update region is the window's: what is invalid is in it, in the coordinates of the window
	Rect all = { 0, 0, 1000, 1000 };
	ValidWindowRect(window, &all);
	CHECK(f->updateRgn != NULL && EmptyRgn(f->updateRgn));
	Rect invalid = { 10, 20, 30, 40 };
	InvalWindowRect(window, &invalid);
	CHECK(rectEqual(boundsOf(f->updateRgn), invalid));
	DisposeWindow(window);
}

static void test_window_list(void)
{
	Rect a = { 100, 100, 200, 300 }, b = { 120, 120, 220, 320 }, c = { 140, 140, 240, 340 };
	Str255 name;
	WindowPtr first = NewCWindow(NULL, &a, pstr(name, "a"), true, documentProc, (WindowPtr) -1, false, 1);
	WindowPtr second = NewCWindow(NULL, &b, pstr(name, "b"), true, documentProc, (WindowPtr) -1, false, 2);
	WindowPtr third = NewCWindow(NULL, &c, pstr(name, "c"), true, documentProc, (WindowPtr) -1, false, 3);

	CHECK(first && second && third);
	if (!first || !second || !third)
		return;
	// the newest window is in front: the list is third, second, first
	CHECK(FrontWindow() == third);
	CHECK(fields(third)->nextWindow == second);
	CHECK(fields(second)->nextWindow == first);
	CHECK(fields(first)->nextWindow == NULL);
	CHECK(GetNextWindow(third) == second && GetNextWindow(second) == first);
	SelectWindow(first);
	CHECK(FrontWindow() == first);
	CHECK(fields(first)->nextWindow == third);
	CHECK(fields(third)->nextWindow == second);
	CHECK(fields(second)->nextWindow == NULL);
	SendBehind(first, NULL);
	CHECK(fields(third)->nextWindow == second && fields(second)->nextWindow == first && fields(first)->nextWindow == NULL);
	DisposeWindow(second);
	CHECK(fields(third)->nextWindow == first);
	DisposeWindow(third);
	DisposeWindow(first);
}

#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (the classic Window Manager is 32-bit only)\n");
	return 0;
#else
	setvbuf(stdout, NULL, _IONBF, 0);
	test_window_is_its_port();
	test_window_fields();
	test_window_list();
	printf(g_failures ? "FAIL classic_window_record\n" : "PASS classic_window_record\n");
	return g_failures != 0;
#endif
}
