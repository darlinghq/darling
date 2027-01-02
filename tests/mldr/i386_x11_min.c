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

// The smallest i386 reproduction of the XSelectInput fault of darling#4516. Where the host has no heap below 4 GiB
// the guest gets shadow copies of the Display, Screen and Visual, and the calls below convert them for the host
// library (src/startup/mldr/emu/emu_hostlib32.c). Each checkpoint is flushed before the call it announces, so the last
// line printed names the call that died; X11-MIN-OK ends a pass. Built as tests/mldr/i386_x11.c is
// (tests/ppc-hostlibs/build.sh builds it for ppc as ppc_x11_min):
//
//   mkdir inc; ln -s /usr/include/X11 inc/X11
//   N=$DESTDIR/usr/libexec/darling/usr/lib/native   # the installed wrappers
//   clang -target i386-apple-macos10.13 -isysroot $SDK -Iinc -o i386_x11_min tests/mldr/i386_x11_min.c $N/libX11.dylib
//
// Run it in Darling with an X server: i386_x11_min <display>, e.g. i386_x11_min :99.

#include <stdio.h>
#include <X11/Xlib.h>

static void say(const char* s)
{
	printf("%s\n", s);
	fflush(stdout);
}

int main(int argc, char** argv)
{
	say("x11min: calling XOpenDisplay");
	Display* d = XOpenDisplay(argc > 1 ? argv[1] : NULL);
	if (d == NULL) {
		say("x11min: no display, cannot test (not a pass and not the fault under test)");
		return 2;
	}

	say("x11min: calling XDefaultRootWindow");
	const Window root = XDefaultRootWindow(d);

	// The call this issue was opened about.
	say("x11min: calling XSelectInput");
	XSelectInput(d, root, PropertyChangeMask);

	// A Visual taken from the guest's Screen, as cocotron's CGSWindowX11 does.
	say("x11min: calling XVisualIDFromVisual");
	const VisualID id = XVisualIDFromVisual(DefaultVisual(d, 0));
	printf("x11min: root visual id 0x%lx\n", (unsigned long)id);
	fflush(stdout);
	if (id == 0 || id != XVisualIDFromVisual(XDefaultVisual(d, 0))) {
		say("x11min: FAIL, the root visual id differs from the host's own answer");
		return 1;
	}

	// The request counter is refreshed in the guest's Display after a call, which relative mouse grabs rely on.
	const unsigned long before = NextRequest(d);
	XSelectInput(d, root, PropertyChangeMask);
	if (NextRequest(d) <= before) {
		say("x11min: FAIL, NextRequest did not advance after a call");
		return 1;
	}

	XCloseDisplay(d);
	say("X11-MIN-OK");
	return 0;
}
