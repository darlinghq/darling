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

// Makes the NSEvents the runner's web views see from the client's input messages, and makes the
// runner's windows, which are never on screen, behave like the client's window.

#import <AppKit/AppKit.h>
#include "WKRInputWire.h"

// Gives the window a window number (so that events can name it) without ordering it in.
void WKRPrepareWindow(NSWindow *window);
// Whether the client's window is key: the runner's window reports that, and posts the
// notifications WebKit observes.
void WKRSetWindowKey(NSWindow *window, BOOL key);
// The window the pointer is in, for WebKit's cursor updates.
void WKRSetPointerWindow(NSWindow *window);

// A point of the proxy view (top left origin) in the coordinates of the window of view.
NSPoint WKRWindowPoint(NSView *view, double x, double y);

// nil when the input names no event type that can be made.
NSEvent *WKRMakeMouseEvent(NSWindow *window, NSView *view, const WKRMouseInput *input);
NSEvent *WKRMakeScrollEvent(NSWindow *window, NSView *view, const WKRScrollInput *input);
NSEvent *WKRMakeKeyEvent(NSWindow *window, const WKRKeyInput *input);
