/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// An i386 program that calls the wrapped host X11 libraries (libX11, libXrandr, libXi, libXcursor, libXext and
// libxkbfile, src/native) through the in-process bridge (src/startup/mldr/emu/emu_hostlib32.c). It
// covers Display and Screen through the Xlib.h macros, events (core, ClientMessage data, XKB and SHAPE extension
// events), the error handler, XImage and its function table, 32-bit property data, out arrays (XQueryTree,
// XGetWMProtocols, XGetVisualInfo), an array with its length (XFillRectangles), RandR and XInput 2 queries, Xcursor
// images, XKB keyboard descriptions and the variadic input method functions. Built against the host's headers, as
// Darling's own i386 code is (tests/ppc-hostlibs/build.sh builds it for ppc):
//
//   mkdir inc; ln -s /usr/include/X11 inc/X11
//   N=$DESTDIR/usr/libexec/darling/usr/lib/native   # the installed wrappers
//   clang -target i386-apple-macos10.13 -isysroot $SDK -Iinc -o i386_x11 tests/mldr/i386_x11.c $N/libX11.dylib \
//     $N/libXRandR.dylib $N/libXi.dylib $N/libXcursor.dylib $N/libXext.dylib $N/libxkbfile.dylib
//
// Run it in Darling with an X server: i386_x11 <display>, e.g. i386_x11 :99.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/XKBlib.h>
#include <X11/extensions/XKBrules.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/XInput2.h>
#include <X11/extensions/shape.h>
#include <X11/Xcursor/Xcursor.h>

static int failures;
#define CHECK(c, ...) do { int ok_ = !!(c); printf("%s: ", ok_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
	if (!ok_) failures++; } while (0)

static Display* dpy;
static Window win;

// The next event of `type` for which match() holds, waiting up to 3 s
static int wait_event(int type, XEvent* ev)
{
	for (int i = 0; i < 300; i++) {
		while (XPending(dpy) > 0) {
			XNextEvent(dpy, ev);
			if (ev->type == type)
				return 1;
		}
		usleep(10000);
	}
	return 0;
}

static int errors_seen;
static XErrorEvent last_error;
static int on_error(Display* d, XErrorEvent* e)
{
	errors_seen++;
	last_error = *e;
	(void)d;
	return 0;
}

static void test_display(const char* name)
{
	dpy = XOpenDisplay(name);
	CHECK(dpy != NULL, "XOpenDisplay %s", name);
	if (dpy == NULL)
		exit(1);
	const int s = DefaultScreen(dpy);
	CHECK(s == XDefaultScreen(dpy), "DefaultScreen %d", s);
	CHECK(ScreenCount(dpy) == XScreenCount(dpy), "ScreenCount %d", ScreenCount(dpy));
	CHECK(DisplayWidth(dpy, s) == XDisplayWidth(dpy, s) && DisplayHeight(dpy, s) == XDisplayHeight(dpy, s),
		"DisplayWidth/Height %dx%d", DisplayWidth(dpy, s), DisplayHeight(dpy, s));
	CHECK(RootWindow(dpy, s) == XRootWindow(dpy, s) && RootWindow(dpy, s) != 0, "RootWindow 0x%lx",
		RootWindow(dpy, s));
	CHECK(DefaultDepth(dpy, s) == XDefaultDepth(dpy, s), "DefaultDepth %d", DefaultDepth(dpy, s));
	CHECK(DefaultVisual(dpy, s)->visualid == XVisualIDFromVisual(XDefaultVisual(dpy, s)), "DefaultVisual id 0x%lx",
		DefaultVisual(dpy, s)->visualid);
	CHECK(ConnectionNumber(dpy) == XConnectionNumber(dpy), "ConnectionNumber %d", ConnectionNumber(dpy));
	CHECK(BlackPixel(dpy, s) == XBlackPixel(dpy, s) && WhitePixel(dpy, s) == XWhitePixel(dpy, s), "Black/WhitePixel");
	CHECK(ScreenOfDisplay(dpy, s)->display == dpy, "Screen's display is the Display");
	const unsigned long before = NextRequest(dpy);
	XNoOp(dpy);
	CHECK(NextRequest(dpy) == before + 1, "NextRequest follows the requests (%lu -> %lu)", before, NextRequest(dpy));
}

static void test_errors(void)
{
	XErrorHandler old = XSetErrorHandler(on_error);
	CHECK(old != NULL, "XSetErrorHandler returns the previous handler");
	XWindowAttributes wa;
	XGetWindowAttributes(dpy, (Window)0x1fffff0, &wa);
	XSync(dpy, False);
	CHECK(errors_seen == 1 && last_error.error_code == BadWindow && last_error.resourceid == 0x1fffff0 &&
		last_error.display == dpy, "error handler: error %d on 0x%lx", last_error.error_code, last_error.resourceid);
	char text[128] = "";
	XGetErrorText(dpy, last_error.error_code, text, sizeof(text));
	CHECK(strstr(text, "Window") != NULL, "XGetErrorText: %s", text);
}

static void test_window(void)
{
	const int s = DefaultScreen(dpy);
	win = XCreateSimpleWindow(dpy, RootWindow(dpy, s), 10, 20, 120, 80, 1, BlackPixel(dpy, s), WhitePixel(dpy, s));
	CHECK(win != 0, "XCreateSimpleWindow 0x%lx", win);
	XStoreName(dpy, win, "i386 X11 bridge");
	char* name = NULL;
	CHECK(XFetchName(dpy, win, &name) && name && strcmp(name, "i386 X11 bridge") == 0, "XFetchName %s", name ? name : "-");
	XFree(name);

	Atom del = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
	XSetWMProtocols(dpy, win, &del, 1);
	Atom* protocols = NULL;
	int n = 0;
	CHECK(XGetWMProtocols(dpy, win, &protocols, &n) && n == 1 && protocols[0] == del, "XGetWMProtocols: %d", n);
	XFree(protocols);

	Atom prop = XInternAtom(dpy, "_I386_TEST", False);
	long values[3] = { 7, 0x12345678, -1 };
	XChangeProperty(dpy, win, prop, XA_CARDINAL, 32, PropModeReplace, (unsigned char*)values, 3);
	Atom type;
	int format;
	unsigned long count, after;
	unsigned char* data = NULL;
	int r = XGetWindowProperty(dpy, win, prop, 0, 16, False, XA_CARDINAL, &type, &format, &count, &after, &data);
	const long* got = (const long*)data;
	CHECK(r == Success && type == XA_CARDINAL && format == 32 && count == 3 && got && got[0] == 7 &&
		got[1] == 0x12345678 && (unsigned long)got[2] == 0xffffffffUL, "32-bit property: %lu items", count);
	XFree(data);
	// the atoms of several names (an array of names in, an array of atoms out)
	char* names[3] = { "_I386_TEST", "_I386_TEST_TWO", "WM_DELETE_WINDOW" };
	Atom atoms[3] = { 0, 0, 0 };
	CHECK(XInternAtoms(dpy, names, 3, False, atoms) != 0 && atoms[0] == prop && atoms[1] != 0 && atoms[1] != atoms[0] &&
		atoms[2] == del, "XInternAtoms: %lu %lu %lu", atoms[0], atoms[1], atoms[2]);
	XChangeProperty(dpy, win, prop, XA_STRING, 8, PropModeReplace, (const unsigned char*)"bytes", 5);
	data = NULL;
	r = XGetWindowProperty(dpy, win, prop, 0, 16, True, AnyPropertyType, &type, &format, &count, &after, &data);
	CHECK(r == Success && format == 8 && count == 5 && memcmp(data, "bytes", 5) == 0, "8-bit property");
	XFree(data);

	XClassHint hint = { "i386x11", "I386X11" }, back = { NULL, NULL };
	XSetClassHint(dpy, win, &hint);
	CHECK(XGetClassHint(dpy, win, &back) && back.res_name && strcmp(back.res_class, "I386X11") == 0, "class hint");
	XFree(back.res_name);
	XFree(back.res_class);
	XSizeHints* sh = XAllocSizeHints();
	sh->flags = PMinSize;
	sh->min_width = 50;
	sh->min_height = 40;
	XSetWMNormalHints(dpy, win, sh);
	XFree(sh);
	XWMHints wmh = { .flags = InputHint, .input = True };
	XSetWMHints(dpy, win, &wmh);

	XSelectInput(dpy, win, StructureNotifyMask | ExposureMask | PropertyChangeMask);
	XMapWindow(dpy, win);
	XEvent ev;
	CHECK(wait_event(MapNotify, &ev) && ev.xmap.window == win && ev.xmap.display == dpy, "MapNotify");
	XMoveResizeWindow(dpy, win, 30, 40, 150, 90);
	int configured = 0;
	for (int i = 0; i < 5 && !configured; i++)
		configured = wait_event(ConfigureNotify, &ev) && ev.xconfigure.width == 150 && ev.xconfigure.height == 90;
	CHECK(configured, "ConfigureNotify %dx%d", ev.xconfigure.width, ev.xconfigure.height);

	XWindowAttributes wa;
	CHECK(XGetWindowAttributes(dpy, win, &wa) && wa.width == 150 && wa.map_state == IsViewable &&
		wa.visual->visualid == DefaultVisual(dpy, DefaultScreen(dpy))->visualid && wa.screen == DefaultScreenOfDisplay(dpy),
		"XGetWindowAttributes %dx%d", wa.width, wa.height);
	Window root = 0, parent = 0, *children = NULL;
	unsigned int nchildren = 0;
	int found = 0;
	CHECK(XQueryTree(dpy, RootWindow(dpy, DefaultScreen(dpy)), &root, &parent, &children, &nchildren) && nchildren > 0,
		"XQueryTree: %u children", nchildren);
	for (unsigned int i = 0; i < nchildren; i++) {
		Window w = children[i];
		while (w != 0 && w != win) { // under a window manager, ours is a descendant of a frame
			Window rr, pp, *cc = NULL;
			unsigned int nc = 0;
			if (!XQueryTree(dpy, w, &rr, &pp, &cc, &nc))
				break;
			w = 0;
			for (unsigned int j = 0; j < nc; j++)
				if (cc[j] == win)
					w = win;
			XFree(cc);
		}
		found |= children[i] == win || w == win;
	}
	CHECK(found && root == RootWindow(dpy, DefaultScreen(dpy)), "our window among the root's children");
	XFree(children);
	int x, y;
	Window child;
	CHECK(XTranslateCoordinates(dpy, win, root, 0, 0, &x, &y, &child), "XTranslateCoordinates %d,%d", x, y);
	unsigned int w, h, bw, depth;
	Window groot;
	CHECK(XGetGeometry(dpy, win, &groot, &x, &y, &w, &h, &bw, &depth) && groot == root && w == 150 && depth > 0,
		"XGetGeometry %ux%u depth %u", w, h, depth);
	Window proot, pchild;
	int rx, ry, wx, wy;
	unsigned int mask;
	CHECK(XQueryPointer(dpy, win, &proot, &pchild, &rx, &ry, &wx, &wy, &mask) && proot == root, "XQueryPointer");
	XVisualInfo tmpl = { .screen = DefaultScreen(dpy) };
	int nvis = 0;
	XVisualInfo* vis = XGetVisualInfo(dpy, VisualScreenMask, &tmpl, &nvis);
	int has_default = 0;
	for (int i = 0; vis && i < nvis; i++)
		has_default |= vis[i].visualid == DefaultVisual(dpy, DefaultScreen(dpy))->visualid && vis[i].depth > 0;
	CHECK(vis && nvis > 0 && has_default, "XGetVisualInfo: %d visuals", nvis);
	XFree(vis);
}

static int predicate_calls;
static Bool is_message(Display* d, XEvent* e, XPointer arg)
{
	(void)d;
	predicate_calls++;
	return e->type == ClientMessage && e->xclient.message_type == *(Atom*)arg;
}

static void test_client_message(void)
{
	Atom kind = XInternAtom(dpy, "_I386_MESSAGE", False);
	XEvent ev = { 0 };
	ev.xclient.type = ClientMessage;
	ev.xclient.window = win;
	ev.xclient.message_type = kind;
	ev.xclient.format = 32;
	for (int i = 0; i < 5; i++)
		ev.xclient.data.l[i] = 0x1000 * (i + 1) + i;
	CHECK(XSendEvent(dpy, win, False, NoEventMask, &ev), "XSendEvent");
	XEvent got;
	CHECK(wait_event(ClientMessage, &got) && got.xclient.message_type == kind && got.xclient.format == 32 &&
		got.xclient.data.l[0] == 0x1000 && got.xclient.data.l[4] == 0x5004 && got.xclient.send_event,
		"ClientMessage of longs: %lx %lx", got.xclient.data.l[0], got.xclient.data.l[4]);
	ev.xclient.format = 8;
	memcpy(ev.xclient.data.b, "twenty bytes of text", 20);
	XSendEvent(dpy, win, False, NoEventMask, &ev);
	XFlush(dpy);
	XEvent hit;
	int found = 0;
	for (int i = 0; i < 300 && !found; i++) {
		found = XCheckIfEvent(dpy, &hit, is_message, (XPointer)&kind);
		if (!found)
			usleep(10000);
	}
	CHECK(found && hit.xclient.format == 8 && memcmp(hit.xclient.data.b, "twenty bytes of text", 20) == 0 &&
		predicate_calls > 0, "XCheckIfEvent: ClientMessage of bytes, %d predicate calls", predicate_calls);

	// XSendEvent only reads the event, which may be one of the event structs cast to XEvent* (smaller than XEvent):
	// the memory after it stays as it was, and so does the event.
	struct { XClientMessageEvent ev; unsigned char after[sizeof(XEvent)]; } small;
	memset(&small, 0xa5, sizeof(small));
	memset(&small.ev, 0, sizeof(small.ev));
	small.ev.type = ClientMessage;
	small.ev.window = win;
	small.ev.message_type = kind;
	small.ev.format = 32;
	small.ev.data.l[0] = 0x7007;
	XClientMessageEvent before = small.ev;
	CHECK(XSendEvent(dpy, win, False, NoEventMask, (XEvent*)&small.ev), "XSendEvent of an XClientMessageEvent");
	int untouched = 0;
	while (untouched < (int)sizeof(small.after) && small.after[untouched] == 0xa5)
		untouched++;
	CHECK(untouched == (int)sizeof(small.after) && memcmp(&before, &small.ev, sizeof(before)) == 0,
		"XSendEvent leaves the event and the memory after it alone (%d of %d bytes after it intact)", untouched,
		(int)sizeof(small.after));
	CHECK(wait_event(ClientMessage, &got) && got.xclient.message_type == kind && got.xclient.data.l[0] == 0x7007,
		"the XClientMessageEvent arrives: %lx", got.xclient.data.l[0]);

	// XSendEvent does not read the event's display, which may hold anything, as an address with nothing mapped at it
	void* gone = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	munmap(gone, 4096);
	XEvent unset;
	memset(&unset, 0, sizeof(unset));
	unset.xclient.type = ClientMessage;
	unset.xclient.display = (Display*)gone;
	unset.xclient.window = win;
	unset.xclient.message_type = kind;
	unset.xclient.format = 32;
	unset.xclient.data.l[0] = 0x8008;
	CHECK(gone != MAP_FAILED && XSendEvent(dpy, win, False, NoEventMask, &unset),
		"XSendEvent of an event whose display points to unmapped memory");
	CHECK(wait_event(ClientMessage, &got) && got.xclient.message_type == kind && got.xclient.data.l[0] == 0x8008 &&
		got.xclient.display == dpy, "that event arrives: %lx", got.xclient.data.l[0]);
}

static void test_image(void)
{
	const int s = DefaultScreen(dpy);
	if (DefaultDepth(dpy, s) != 24) {
		printf("skip: images, depth %d\n", DefaultDepth(dpy, s));
		return;
	}
	unsigned int* pixels = calloc(16, 4);
	for (int i = 0; i < 16; i++)
		pixels[i] = 0x00102030u * (unsigned)(i + 1) & 0x00ffffffu;
	XImage* img = XCreateImage(dpy, DefaultVisual(dpy, s), 24, ZPixmap, 0, (char*)pixels, 4, 4, 32, 16);
	CHECK(img != NULL && img->width == 4 && img->bytes_per_line == 16 && img->data == (char*)pixels, "XCreateImage");
#ifdef __BIG_ENDIAN__
	// the image has the server's byte order (ImageByteOrder), little-endian here: the pixels are written in this
	// program's order, so it says that, and Xlib converts them as it sends the image
	if (img->byte_order != MSBFirst) {
		img->byte_order = MSBFirst;
		CHECK(XInitImage(img) != 0, "XInitImage for the program's byte order");
	}
#endif
	CHECK(XGetPixel(img, 2, 1) == pixels[6], "XGetPixel through the image's functions");
	XPutPixel(img, 0, 0, 0x00abcdef);
	CHECK(pixels[0] == 0x00abcdef, "XPutPixel through the image's functions");
	Pixmap pm = XCreatePixmap(dpy, win, 4, 4, 24);
	XGCValues gcv = { .foreground = BlackPixel(dpy, s) };
	GC gc = XCreateGC(dpy, pm, GCForeground, &gcv);
	XPutImage(dpy, pm, gc, img, 0, 0, 0, 0, 4, 4);
	XImage* back = XGetImage(dpy, pm, 0, 0, 4, 4, AllPlanes, ZPixmap);
	CHECK(back != NULL && XGetPixel(back, 0, 0) == 0x00abcdef && XGetPixel(back, 3, 3) == pixels[15],
		"XGetImage reads back what XPutImage wrote");
	if (back != NULL)
		XDestroyImage(back);
	// an array of structs with its length: both rectangles are drawn
	XSetForeground(dpy, gc, WhitePixel(dpy, s));
	XRectangle rects[2] = { { 0, 0, 1, 1 }, { 3, 3, 1, 1 } };
	XFillRectangles(dpy, pm, gc, rects, 2);
	back = XGetImage(dpy, pm, 0, 0, 4, 4, AllPlanes, ZPixmap);
	CHECK(back != NULL && XGetPixel(back, 0, 0) == WhitePixel(dpy, s) && XGetPixel(back, 3, 3) == WhitePixel(dpy, s) &&
		XGetPixel(back, 1, 1) == pixels[5], "XFillRectangles: 2 rectangles");
	if (back != NULL)
		XDestroyImage(back);
	img->data = NULL;
	XDestroyImage(img);
	free(pixels);
	XFreeGC(dpy, gc);
	XFreePixmap(dpy, pm);
}

static void test_randr(void)
{
	int ev_base, err_base;
	if (!XRRQueryExtension(dpy, &ev_base, &err_base)) {
		printf("skip: no RandR\n");
		return;
	}
	XRRScreenResources* res = XRRGetScreenResourcesCurrent(dpy, RootWindow(dpy, DefaultScreen(dpy)));
	CHECK(res != NULL && res->noutput > 0, "XRRGetScreenResourcesCurrent: %d outputs, %d crtcs, %d modes",
		res ? res->noutput : -1, res ? res->ncrtc : -1, res ? res->nmode : -1);
	for (int i = 0; res && i < res->noutput; i++) {
		XRROutputInfo* info = XRRGetOutputInfo(dpy, res, res->outputs[i]);
		CHECK(info != NULL && info->name != NULL && (int)strlen(info->name) == info->nameLen, "output %s", info ? info->name : "-");
		if (info && info->crtc) {
			XRRCrtcInfo* crtc = XRRGetCrtcInfo(dpy, res, info->crtc);
			CHECK(crtc != NULL && crtc->width > 0 && crtc->noutput > 0 && crtc->outputs[0] == res->outputs[i],
				"crtc %ux%u", crtc ? crtc->width : 0, crtc ? crtc->height : 0);
			XRRFreeCrtcInfo(crtc);
		}
		XRRFreeOutputInfo(info);
	}
	// a property of an output with 32-bit and 16-bit items, set and read back
	if (res && res->noutput > 0) {
		Atom prop = XInternAtom(dpy, "_I386_OUTPUT_TEST", False);
		long values[3] = { 7, 0x12345678, -1 };
		XRRChangeOutputProperty(dpy, res->outputs[0], prop, XA_CARDINAL, 32, PropModeReplace, (unsigned char*)values, 3);
		Atom type;
		int format;
		unsigned long count, after;
		unsigned char* data = NULL;
		int r = XRRGetOutputProperty(dpy, res->outputs[0], prop, 0, 16, False, False, AnyPropertyType, &type, &format, &count,
			&after, &data);
		const long* got = (const long*)data;
		CHECK(r == Success && format == 32 && count == 3 && got && got[0] == 7 && got[1] == 0x12345678 &&
			(unsigned long)got[2] == 0xffffffffUL, "XRRChangeOutputProperty with 32-bit items: %lu items", count);
		XFree(data);
		unsigned short shorts[2] = { 0x1234, 0xfedc };
		XRRChangeOutputProperty(dpy, res->outputs[0], prop, XA_CARDINAL, 16, PropModeReplace, (unsigned char*)shorts, 2);
		data = NULL;
		r = XRRGetOutputProperty(dpy, res->outputs[0], prop, 0, 16, True, False, AnyPropertyType, &type, &format, &count,
			&after, &data);
		const unsigned short* sgot = (const unsigned short*)data;
		CHECK(r == Success && format == 16 && count == 2 && sgot && sgot[0] == 0x1234 && sgot[1] == 0xfedc,
			"XRRChangeOutputProperty with 16-bit items: %lu items", count);
		XFree(data);
	}
	XRRFreeScreenResources(res);
	int minw, minh, maxw, maxh;
	CHECK(XRRGetScreenSizeRange(dpy, RootWindow(dpy, DefaultScreen(dpy)), &minw, &minh, &maxw, &maxh) && maxw >= minw,
		"XRRGetScreenSizeRange %dx%d..%dx%d", minw, minh, maxw, maxh);
}

// The Display and what hangs off it are Xlib's: the program reads them (through the macros) and sees them change
// as Xlib changes them, but what it writes into them does not reach Xlib.
static void test_display_host_owned(void)
{
	const int s = DefaultScreen(dpy);
	const unsigned long before = NextRequest(dpy);
	for (int i = 0; i < 100; i++)
		XNoOp(dpy);
	CHECK(NextRequest(dpy) == before + 100, "NextRequest after 100 requests (%lu -> %lu)", before, NextRequest(dpy));
	XSync(dpy, False);
	CHECK(LastKnownRequestProcessed(dpy) == NextRequest(dpy) - 1, "LastKnownRequestProcessed after XSync (%lu, next %lu)",
		LastKnownRequestProcessed(dpy), NextRequest(dpy));

	((_XPrivDisplay)dpy)->default_screen = s + 7;
	const int seen = XDefaultScreen(dpy);
	((_XPrivDisplay)dpy)->default_screen = s;
	CHECK(seen == s, "a write into the program's Display does not reach Xlib (XDefaultScreen %d)", seen);

	// a change Xlib makes to a Screen: its size, which XRRUpdateConfiguration takes from a ConfigureNotify of the root
	int ev_base, err_base;
	if (!XRRQueryExtension(dpy, &ev_base, &err_base)) {
		printf("skip: no RandR\n");
		return;
	}
	const Window root = RootWindow(dpy, s);
	const int w = DisplayWidth(dpy, s), h = DisplayHeight(dpy, s);
	XConfigureEvent ce = { .type = ConfigureNotify, .display = dpy, .event = root, .window = root, .width = w + 16,
		.height = h };
	const int updated = XRRUpdateConfiguration((XEvent*)&ce);
	const int seen_w = DisplayWidth(dpy, s);
	ce.width = w;
	XRRUpdateConfiguration((XEvent*)&ce);
	CHECK(updated && seen_w == w + 16 && DisplayWidth(dpy, s) == w && XDisplayWidth(dpy, s) == w,
		"DisplayWidth follows a change Xlib makes to the Screen (%d -> %d -> %d)", w, seen_w, DisplayWidth(dpy, s));
}

static void test_xi(void)
{
	int major = 2, minor = 2;
	if (XIQueryVersion(dpy, &major, &minor) != Success) {
		printf("skip: no XInput 2\n");
		return;
	}
	int n = 0;
	XIDeviceInfo* devices = XIQueryDevice(dpy, XIAllDevices, &n);
	int pointer = -1, valuators = 0;
	for (int i = 0; devices && i < n; i++) {
		if (devices[i].use == XIMasterPointer) {
			pointer = devices[i].deviceid;
			for (int c = 0; c < devices[i].num_classes; c++) {
				if (devices[i].classes[c]->type == XIValuatorClass) {
					XIValuatorClassInfo* v = (XIValuatorClassInfo*)devices[i].classes[c];
					valuators += v->number >= 0 && v->max >= v->min;
				}
			}
		}
	}
	CHECK(devices && n >= 2 && pointer >= 0 && valuators >= 2, "XIQueryDevice: %d devices, master pointer %d with %d valuators",
		n, pointer, valuators);
	XIFreeDeviceInfo(devices);
	unsigned char bits[XIMaskLen(XI_LASTEVENT)] = { 0 };
	XISetMask(bits, XI_RawMotion);
	XIEventMask mask = { XIAllMasterDevices, sizeof(bits), bits };
	CHECK(XISelectEvents(dpy, RootWindow(dpy, DefaultScreen(dpy)), &mask, 1) == Success, "XISelectEvents");
	Atom matrix = XInternAtom(dpy, "Coordinate Transformation Matrix", True);
	Atom type;
	int format;
	unsigned long count, after;
	unsigned char* data = NULL;
	if (matrix != None && XIGetProperty(dpy, pointer, matrix, 0, 9, False, AnyPropertyType, &type, &format, &count, &after,
	    &data) == Success && data) {
		float* m = (float*)data;
		CHECK(format == 32 && count == 9 && m[0] == 1.0f && m[4] == 1.0f && m[8] == 1.0f, "XIGetProperty: a 3x3 matrix");
		XFree(data);
	}
}

static void test_xkb(void)
{
	int opcode, event, error, major = XkbMajorVersion, minor = XkbMinorVersion;
	if (!XkbQueryExtension(dpy, &opcode, &event, &error, &major, &minor)) {
		printf("skip: no XKB\n");
		return;
	}
	XkbDescPtr desc = XkbGetKeyboard(dpy, XkbAllComponentsMask, XkbUseCoreKbd);
	CHECK(desc != NULL && desc->min_key_code >= 8 && desc->max_key_code > desc->min_key_code && desc->names &&
		desc->names->groups[0] != None, "XkbGetKeyboard: keys %d..%d", desc ? desc->min_key_code : 0,
		desc ? desc->max_key_code : 0);
	if (desc && desc->names && desc->names->groups[0]) {
		char* group = XGetAtomName(dpy, desc->names->groups[0]);
		CHECK(group != NULL && group[0], "first group %s", group ? group : "-");
		XFree(group);
	}
	XkbDescPtr map = XkbGetMap(dpy, XkbAllMapComponentsMask, XkbUseCoreKbd);
	const KeyCode a = XKeysymToKeycode(dpy, XK_a);
	unsigned int consumed = 0;
	KeySym sym = 0;
	CHECK(map && map->map && XkbTranslateKeyCode(map, a, 0, &consumed, &sym) && sym == XK_a, "XkbTranslateKeyCode: 0x%lx", sym);
	CHECK(map && map->map->modmap != NULL, "modifier map");
	CHECK(XkbKeycodeToKeysym(dpy, a, 0, 1) == XK_A, "XkbKeycodeToKeysym, shifted");
	XkbFreeKeyboard(map, XkbAllMapComponentsMask, True);
	XkbFreeKeyboard(desc, XkbAllComponentsMask, True);

	XkbRF_VarDefsRec vd = { 0 };
	char* rules = NULL;
	CHECK(XkbRF_GetNamesProp(dpy, &rules, &vd) && vd.layout != NULL, "XkbRF_GetNamesProp: %s %s", rules ? rules : "-",
		vd.layout ? vd.layout : "-");

	// an extension event: XKB's StateNotify when Caps Lock is locked
	XkbSelectEventDetails(dpy, XkbUseCoreKbd, XkbStateNotify, XkbAllStateComponentsMask, XkbModifierLockMask);
	XkbLockModifiers(dpy, XkbUseCoreKbd, LockMask, LockMask);
	XEvent ev;
	int got = wait_event(event, &ev);
	XkbEvent* xkb = (XkbEvent*)&ev;
	CHECK(got && xkb->any.xkb_type == XkbStateNotify && (xkb->state.locked_mods & LockMask) && xkb->state.display == dpy,
		"XkbStateNotify: locked 0x%x", got ? xkb->state.locked_mods : 0);
	XkbLockModifiers(dpy, XkbUseCoreKbd, LockMask, 0);
	XkbStateRec state;
	XSync(dpy, False);
	CHECK(XkbGetState(dpy, XkbUseCoreKbd, &state) == Success && !(state.locked_mods & LockMask), "XkbGetState");
}

static void test_shape(void)
{
	int event, error;
	if (!XShapeQueryExtension(dpy, &event, &error)) {
		printf("skip: no SHAPE\n");
		return;
	}
	XShapeSelectInput(dpy, win, ShapeNotifyMask);
	XRectangle r = { 5, 6, 70, 40 };
	XShapeCombineRectangles(dpy, win, ShapeBounding, 0, 0, &r, 1, ShapeSet, Unsorted);
	XEvent ev;
	const int got = wait_event(event + ShapeNotify, &ev);
	XShapeEvent* se = (XShapeEvent*)&ev;
	CHECK(got && se->window == win && se->kind == ShapeBounding && se->width == 70 && se->height == 40 && se->shaped,
		"ShapeNotify %ux%u", got ? se->width : 0, got ? se->height : 0);
	int n = 0, ordering;
	XRectangle* rects = XShapeGetRectangles(dpy, win, ShapeBounding, &n, &ordering);
	CHECK(rects && n == 1 && rects[0].width == 70, "XShapeGetRectangles: %d", n);
	XFree(rects);
}

static void test_xcursor(void)
{
	XcursorImage* img = XcursorImageCreate(16, 16);
	CHECK(img != NULL && img->width == 16 && img->pixels != NULL, "XcursorImageCreate");
	for (int i = 0; img && i < 16 * 16; i++)
		img->pixels[i] = 0xff000000u | (unsigned)i;
	if (img) {
		img->xhot = 3;
		img->yhot = 4;
	}
	// the guest's copy of the pixels is as long as the image (width * height), not one pixel: filling them all leaves the
	// fields of the image alone and gives the server a real cursor
	CHECK(img != NULL && img->width == 16 && img->height == 16 && img->version == 1 && img->xhot == 3 && img->yhot == 4,
		"the pixels of an XcursorImage do not overrun its fields");
	int pixels_kept = img != NULL;
	for (int i = 0; img && i < 16 * 16; i++)
		pixels_kept = pixels_kept && img->pixels[i] == (0xff000000u | (unsigned)i);
	CHECK(pixels_kept, "all 256 pixels of an XcursorImage are kept");
	// the host sees every pixel: an image written to a file by libXcursor and read back has them all
	char path[] = "/tmp/xcursor_pixels_XXXXXX";
	int fd = mkstemp(path);
	if (fd >= 0)
		close(fd);
	XcursorImages* one = XcursorImagesCreate(1);
	if (one != NULL && img != NULL) {
		one->images[one->nimage++] = img;
		XcursorImagesSetName(one, "test");
	}
	const int saved = fd >= 0 && one != NULL && img != NULL && XcursorFilenameSaveImages(path, one);
	CHECK(saved, "XcursorFilenameSaveImages");
	XcursorImage* loaded = saved ? XcursorFilenameLoadImage(path, 16) : NULL;
	CHECK(loaded != NULL && loaded->width == 16 && loaded->height == 16 && loaded->xhot == 3 && loaded->yhot == 4,
		"the saved image is read back");
	int host_saw = loaded != NULL;
	for (int i = 0; loaded && i < 16 * 16; i++)
		host_saw = host_saw && loaded->pixels[i] == (0xff000000u | (unsigned)i);
	CHECK(host_saw, "libXcursor got all 256 pixels of the image");
	if (loaded != NULL)
		XcursorImageDestroy(loaded);
	if (fd >= 0)
		unlink(path);
	if (one != NULL) {
		one->nimage = 0; // img is destroyed below
		XcursorImagesDestroy(one);
	}
	const int errors_before = errors_seen;
	Cursor c = img ? XcursorImageLoadCursor(dpy, img) : 0;
	CHECK(c != 0, "XcursorImageLoadCursor 0x%lx", c);
	XSync(dpy, False);
	CHECK(errors_seen == errors_before, "XcursorImageLoadCursor makes no X error (%d new, last request %d code %d)",
		errors_seen - errors_before, last_error.request_code, last_error.error_code);
	XDefineCursor(dpy, win, c);
	XcursorImageDestroy(img);
	CHECK(XcursorGetDefaultSize(dpy) > 0, "XcursorGetDefaultSize %d", XcursorGetDefaultSize(dpy));
	XSync(dpy, False);
}

static int preedit_start(XIC ic, XPointer client, XPointer call) { (void)ic; (void)client; (void)call; return -1; }
static void preedit_other(XIC ic, XPointer client, XPointer call) { (void)ic; (void)client; (void)call; }

static void test_input_method(void)
{
	XSetLocaleModifiers("@im=none");
	XIM im = XOpenIM(dpy, NULL, NULL, NULL);
	CHECK(im != NULL, "XOpenIM");
	if (im == NULL)
		return;
	XIMStyles* styles = NULL;
	char* failed = XGetIMValues(im, XNQueryInputStyle, &styles, NULL);
	int nothing = 0;
	for (int i = 0; styles && i < styles->count_styles; i++)
		nothing |= styles->supported_styles[i] == (XIMPreeditNothing | XIMStatusNothing);
	CHECK(failed == NULL && styles && styles->count_styles > 0 && nothing, "XGetIMValues: %d styles",
		styles ? styles->count_styles : 0);
	XFree(styles);
	XIC ic = XCreateIC(im, XNInputStyle, (long)(XIMPreeditNothing | XIMStatusNothing), XNClientWindow, win,
		XNFocusWindow, win, NULL);
	CHECK(ic != NULL, "XCreateIC");
	XIMCallback callbacks[2] = { { NULL, (XIMProc)preedit_start }, { NULL, (XIMProc)preedit_other } };
	XVaNestedList list = XVaCreateNestedList(0, XNPreeditStartCallback, &callbacks[0], XNPreeditDoneCallback,
		&callbacks[1], NULL);
	CHECK(list != NULL, "XVaCreateNestedList");
	XFree(list);
	if (ic != NULL) {
		failed = XSetICValues(ic, XNFocusWindow, win, NULL);
		CHECK(failed == NULL, "XSetICValues");
		XSetICFocus(ic);
		Window focus = 0;
		failed = XGetICValues(ic, XNFocusWindow, &focus, NULL);
		CHECK(failed == NULL && focus == win, "XGetICValues: focus 0x%lx", focus);

		XKeyEvent key = { .type = KeyPress, .display = dpy, .window = win, .root = RootWindow(dpy, DefaultScreen(dpy)),
			.keycode = XKeysymToKeycode(dpy, XK_a), .same_screen = True };
		char text[8] = "";
		KeySym sym = 0;
		Status status = 0;
		const int len = Xutf8LookupString(ic, &key, text, sizeof(text) - 1, &sym, &status);
		CHECK(len == 1 && text[0] == 'a' && sym == XK_a && status == XLookupBoth, "Xutf8LookupString %d %s", len, text);
		XDestroyIC(ic);
	}
	XCloseIM(im);

	XKeyEvent key = { .type = KeyPress, .display = dpy, .window = win, .keycode = XKeysymToKeycode(dpy, XK_b),
		.state = ShiftMask, .same_screen = True };
	char text[8] = "";
	KeySym sym = 0;
	const int len = XLookupString(&key, text, sizeof(text) - 1, &sym, NULL);
	CHECK(len == 1 && text[0] == 'B' && sym == XK_B, "XLookupString %d %c", len, text[0]);
}

int main(int argc, char** argv)
{
	test_display(argc > 1 ? argv[1] : NULL);
	test_errors();
	test_window();
	test_client_message();
	test_image();
	test_randr();
	test_display_host_owned();
	test_xi();
	test_xkb();
	test_shape();
	test_xcursor();
	test_input_method();
	XDestroyWindow(dpy, win);
	CHECK(XCloseDisplay(dpy) == 0, "XCloseDisplay");
	printf("%s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
	return failures != 0;
}
