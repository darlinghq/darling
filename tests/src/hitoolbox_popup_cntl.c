// Copyright (C) 2026 fr4nck
// Copyright (C) 2026 Lubos Dolezel (the pixels of the pop-up controls)
//
// Pop-up menu controls made by NewControl (procID 1008, popupMenuProc, and 400, kControlPopupButtonProc) and controls
// read from 'CNTL' resources by GetNewControl: the minimum names the menu, which is read with GetMenu and put in the
// hierarchical part of the menu list when it is not there yet; the control's value is then the chosen item (1) and
// its maximum the number of items; the bounds, visibility and reference constant come from the resource.
// (Control Manager: NewControl, GetNewControl, pop-up menu control.)
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (pop-up menu controls: 32-bit only)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef MAC_BLACKBOX
#include <objc/message.h>
#include <objc/runtime.h>
#include <dlfcn.h>
static unsigned int _HIWindowGetCGSWindowID(WindowRef window)
{
	void* (*get)(WindowRef) = dlsym(RTLD_DEFAULT, "GetNativeWindowFromWindowRef");
	void* native = get ? get(window) : NULL;

	return native ? (unsigned int) ((long (*)(id, SEL)) objc_msgSend)((id) native, sel_registerName("windowNumber")) : 0;
}
#else
extern unsigned int _HIWindowGetCGSWindowID(WindowRef window);
#endif

static void quitTimer(EventLoopTimerRef t, void *u) { QuitApplicationEventLoop(); }

// Runs the event loop for the given time, so that the window is drawn
static void spin(int ms)
{
	EventLoopTimerRef timer;
	InstallEventLoopTimer(GetMainEventLoop(), ms / 1000.0, 0, NewEventLoopTimerUPP(quitTimer), NULL, &timer);
	RunApplicationEventLoop();
	RemoveEventLoopTimer(timer);
}

static void put32(unsigned char *p, unsigned v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void put16(unsigned char *p, unsigned v) { p[0] = v >> 8; p[1] = v; }

struct Res { const char *type; short id; const unsigned char *data; size_t len; };

// A resource file (resources in the data fork) holding the given resources, one per type.
static size_t resource_file(unsigned char *out, const struct Res *res, int count)
{
	size_t data = 256, p = data;
	unsigned offsets[8];
	for (int i = 0; i < count; i++) {
		offsets[i] = (unsigned) (p - data);
		put32(out + p, (unsigned) res[i].len); memcpy(out + p + 4, res[i].data, res[i].len);
		p += 4 + res[i].len;
	}
	size_t map = p, typeList = 28, refList = typeList + 2 + 8 * count, mapLen = refList + 12 * count;
	memset(out + map, 0, mapLen);
	put32(out, 256); put32(out + 4, (unsigned) map); put32(out + 8, (unsigned) (map - data)); put32(out + 12, (unsigned) mapLen);
	memset(out + 16, 0, 240);
	memcpy(out + map, out, 16);
	put16(out + map + 24, (unsigned) typeList); put16(out + map + 26, (unsigned) mapLen);
	put16(out + map + typeList, (unsigned) (count - 1));
	for (int i = 0; i < count; i++) {
		unsigned char *t = out + map + typeList + 2 + 8 * i;
		memcpy(t, res[i].type, 4); put16(t + 4, 0); put16(t + 6, (unsigned) (refList - typeList + 12 * i));
		unsigned char *r = out + map + refList + 12 * i;
		put16(r, (unsigned) res[i].id); put16(r + 2, 0xFFFF); put32(r + 4, offsets[i]);
	}
	return map + mapLen;
}

int main(void)
{
	// MENU 200 "Pop" with three items; CNTL 128: pop-up of menu 200, title width 60, in (10,10)-(30,200).
	static const unsigned char menu[] = {
		0x00, 0xC8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF, 3, 'P', 'o', 'p',
		3, 'O', 'n', 'e', 0, 0, 0, 0, 3, 'T', 'w', 'o', 0, 0, 0, 0, 5, 'T', 'h', 'r', 'e', 'e', 0, 0, 0, 0, 0 };
	static const unsigned char cntl[] = {
		0, 10, 0, 10, 0, 30, 0, 200, 0, 0, 1, 0, 0, 60, 0, 0xC8, 0x03, 0xF0, 0x12, 0x34, 0x56, 0x78, 5, 'T', 'y', 'p', 'e', ':' };
	struct Res res[] = { {"MENU", 200, menu, sizeof(menu)}, {"CNTL", 128, cntl, sizeof(cntl)} };
	unsigned char file[1024];
	size_t len = resource_file(file, res, 2);
	char path[] = "/tmp/hitoolbox_popup_cntl.XXXXXX";
	int fd = mkstemp(path);
	if (fd < 0 || write(fd, file, len) != (ssize_t) len) return 1;
	close(fd);

	FSRef ref;
	HFSUniStr255 dataFork;
	FSGetDataForkName(&dataFork);
	ResFileRefNum rf = kResFileNotOpened;
	CHECK(FSPathMakeRef((const UInt8 *) path, &ref, NULL) == noErr);
	CHECK(FSOpenResourceFile(&ref, dataFork.length, dataFork.unicode, fsRdPerm, &rf) == noErr);
	UseResFile(rf);

	Rect bounds = { 100, 100, 420, 400 };
	WindowRef window = NULL;
	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window) == noErr && window);
	ControlRef root = NULL;
	CHECK(CreateRootControl(window, &root) == noErr);   // as the Control Manager of this system requires

	// NewControl, procID 1008: menu 200 is read and put in the menu list.
	CHECK(GetMenuHandle(200) == NULL);
	Rect r = { 40, 10, 60, 200 };
	ControlRef popup = NewControl(window, &r, "\pFormat:", true, 0, 200, 60, 1008, 7);
	CHECK(popup != NULL);
	CHECK(GetMenuHandle(200) != NULL);
	CHECK(GetControlValue(popup) == 1);
	CHECK(GetControlMaximum(popup) == 3);
	CHECK(GetControlReference(popup) == 7);
	SetControlValue(popup, 3);
	CHECK(GetControlValue(popup) == 3);
	CHECK(CountMenuItems(GetMenuHandle(200)) == 3);

	// procID 400 with the variable width variant takes the menu already in the list.
	ControlRef appearance = NewControl(window, &r, "\p", true, 0, 200, 0, kControlPopupButtonProc | kControlPopupVariableWidthVariant, 0);
	CHECK(appearance != NULL && GetControlMaximum(appearance) == 3);

	// GetNewControl reads CNTL 128.
	ControlRef fromResource = GetNewControl(128, window);
	CHECK(fromResource != NULL);
	if (fromResource) {
		Rect b; GetControlBounds(fromResource, &b);
		CHECK(b.top == 10 && b.left == 10 && b.bottom == 30 && b.right == 200);
		CHECK(GetControlReference(fromResource) == 0x12345678);
		CHECK(GetControlValue(fromResource) == 1 && GetControlMaximum(fromResource) == 3);
		CHECK(IsControlVisible(fromResource));
	}
	CHECK(GetNewControl(999, window) == NULL);

	// How it looks: a pop-up control with a title and a title width shows the title as a label at the left and the current item in
	// the box; the item, not the title, changes with the control's value (Macintosh Toolbox Essentials, pop-up menu control). The window is
	// read back with CGWindowListCreateImage(), which needs a window system (X11 or Wayland): without one this part is skipped.
	Rect rA = { 130, 10, 150, 200 }, rB = { 160, 10, 180, 200 };
	ControlRef first = NewControl(window, &rA, "\pFormat:", true, 0, 200, 60, 1008, 8);
	ControlRef second = NewControl(window, &rB, "\pFormat:", true, 0, 200, 60, 1008, 9);
	CHECK(first != NULL && second != NULL);
	SetControlValue(first, 3);    // item 3 ("Three"); the other control shows item 1 ("One")
	// A pop-up control with an empty title has no label and shows the current item in its box (a 'CNTL' with a zero-length title is the
	// usual way a pop-up without a label is made): two such controls with different values differ in the box
	Rect rC = { 200, 10, 220, 200 }, rD = { 230, 10, 250, 200 };
	ControlRef third = NewControl(window, &rC, "\p", true, 0, 200, 0, 1008, 10);
	ControlRef fourth = NewControl(window, &rD, "\p", true, 0, 200, 0, 1008, 11);
	CHECK(third != NULL && fourth != NULL);
	SetControlValue(third, 3);
	// A title with a title width of 0 has no room: no label, and the box shows the current item as well
	Rect rE = { 260, 10, 280, 200 }, rF = { 290, 10, 310, 200 };
	ControlRef fifth = NewControl(window, &rE, "\pHidden title", true, 0, 200, 0, 1008, 12);
	ControlRef sixth = NewControl(window, &rF, "\pHidden title", true, 0, 200, 0, 1008, 13);
	CHECK(fifth != NULL && sixth != NULL);
	SetControlValue(fifth, 3);
	ShowWindow(window);
	spin(700);

	CGImageRef image = CGWindowListCreateImage(CGRectNull, kCGWindowListOptionIncludingWindow, _HIWindowGetCGSWindowID(window),
		kCGWindowImageBoundsIgnoreFraming);
	if (image == NULL) {
		printf("SKIP the pixels of the pop-up controls (no window system)\n");
	} else {
		size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
		unsigned char *pixels = calloc(w * h, 4);
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef ctx = CGBitmapContextCreate(pixels, w, h, 8, w * 4, space, kCGImageAlphaPremultipliedLast);
		CGContextSetBlendMode(ctx, kCGBlendModeCopy);
		CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), image);
		CGContextRelease(ctx);
		CGColorSpaceRelease(space);
		CGImageRelease(image);
		CHECK(w >= 200 && h >= 310);

		// the title area (x 10 to 70) of the two controls is the same; the box (x 70 to 200) differs by the item
		int titleInk = 0, titleDiff = 0, boxDiff = 0;
		for (int y = 0; y < 20; y++) {
			for (int x = 12; x < 68; x++) {
				const unsigned char *a = pixels + ((size_t) (130 + y) * w + (size_t) x) * 4, *b = pixels + ((size_t) (160 + y) * w + (size_t) x) * 4;
				titleInk += a[0] < 160;
				titleDiff += memcmp(a, b, 4) != 0;
			}
			for (int x = 76; x < 170; x++) {
				const unsigned char *a = pixels + ((size_t) (130 + y) * w + (size_t) x) * 4, *b = pixels + ((size_t) (160 + y) * w + (size_t) x) * 4;
				boxDiff += memcmp(a, b, 4) != 0;
			}
		}
		CHECK(titleInk > 10);       // the title "Format:" is drawn at the left
		CHECK(titleDiff == 0);      // the same title on both controls
		CHECK(boxDiff > 20);        // the box shows the item, which differs

		// the untitled pop-up controls: the box shows the item, and it differs with the value
		int untitledInk = 0, untitledDiff = 0;
		for (int y = 0; y < 20; y++) {
			for (int x = 14; x < 170; x++) {
				const unsigned char *a = pixels + ((size_t) (200 + y) * w + (size_t) x) * 4, *b = pixels + ((size_t) (230 + y) * w + (size_t) x) * 4;
				untitledInk += a[0] < 100;
				untitledDiff += memcmp(a, b, 4) != 0;
			}
		}
		CHECK(untitledInk > 15);     // the item "Three" is drawn in the box
		CHECK(untitledDiff > 20);    // and the control with item 1 shows another one

		// the pop-up controls whose title has no width: the same title, so a difference is the item
		int hiddenDiff = 0;
		for (int y = 0; y < 20; y++) {
			for (int x = 14; x < 170; x++) {
				const unsigned char *a = pixels + ((size_t) (260 + y) * w + (size_t) x) * 4, *b = pixels + ((size_t) (290 + y) * w + (size_t) x) * 4;
				hiddenDiff += memcmp(a, b, 4) != 0;
			}
		}
		CHECK(hiddenDiff > 20);
		free(pixels);
	}

	DisposeWindow(window);
	CloseResFile(rf);
	unlink(path);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}

#endif
