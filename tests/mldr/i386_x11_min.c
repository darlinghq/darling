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

// The smallest i386 reproduction of the XSelectInput fault of darling#4516.
// It links Darling's native libX11 in the x86 root and makes two described host calls that take a Display, so it
// needs neither AppKit nor a window. Each checkpoint is flushed before the call it announces, so the last line
// printed names the call that died. Prints X11-MIN-OK on success.
//
// Build it like tests/mldr/i386_x11.c, with cctools' ld64 because the SDK's Xlib.h is not needed:
//
//   N=$DESTDIR/usr/libexec/darling                       # the x86 root
//   clang -target i386-apple-macos10.9 -c tests/mldr/i386_x11_min.c -o i386_x11_min.o
//   ld -arch i386 -macosx_version_min 10.9 -e _main -syslibroot $N -o i386_x11_min i386_x11_min.o \
//     /usr/lib/libSystem.B.dylib /usr/lib/native/libX11.dylib
//
// Run it in Darling with an X server and DISPLAY set, e.g. DISPLAY=:99 i386_x11_min.
// Xlib.h is not in the i386 SDK here, so the few entry points used are declared by hand. Display is opaque on
// purpose: this program must not depend on the struct layout, which is exactly what the shadow provides.
// No libc headers: clang would take the host's Linux ones for an i386-apple-macos target. The three libSystem
// entry points used are declared by hand instead.
typedef struct __sFILE FILE;
extern int printf(const char* fmt, ...);
extern int fflush(FILE* stream);

typedef void Display;
extern Display* XOpenDisplay(const char* name);
extern unsigned long XDefaultRootWindow(Display* d);
extern int XSelectInput(Display* d, unsigned long w, long mask);
extern int XCloseDisplay(Display* d);

#define PROPERTY_CHANGE_MASK (1L << 22)

static void say(const char* s)
{
	printf("%s\n", s);
	fflush((FILE*)0);
}

int main(void)
{
	say("x11min: calling XOpenDisplay");
	Display* d = XOpenDisplay((const char*)0);
	printf("x11min: XOpenDisplay returned %p\n", (void*)d);
	fflush((FILE*)0);
	if (d == (Display*)0) {
		say("x11min: no display, cannot test (not a pass and not the fault under test)");
		return 2;
	}

	// First described call taking the Display. Before the fix this is where the host dereferences a host-layout
	// copy built from the guest's 32-bit bytes.
	say("x11min: calling XDefaultRootWindow");
	const unsigned long root = XDefaultRootWindow(d);
	printf("x11min: root window %lu\n", root);
	fflush((FILE*)0);

	// The call this issue was opened about.
	say("x11min: calling XSelectInput");
	const int rc = XSelectInput(d, root, PROPERTY_CHANGE_MASK);
	printf("x11min: XSelectInput returned %d\n", rc);
	fflush((FILE*)0);

	XCloseDisplay(d);
	say("X11-MIN-OK");
	return 0;
}
