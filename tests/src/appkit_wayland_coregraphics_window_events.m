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

// A program can have windows made with CoreGraphics alone (the classic Window Manager does) and use AppKit as well,
// for a file panel. AppKit's Wayland display is then asked about every pointer event, also those of surfaces that
// are none of its windows, and must let them through to the program's event stream.
//
// Needs the Wayland backend (exit status 77 without it).
//
// Build in the guest: clang -o wlevents appkit_wayland_coregraphics_window_events.m -framework AppKit -framework ApplicationServices

#import <AppKit/AppKit.h>
#include <stdio.h>

// private: the field of an event that names the surface it happened on
#define kCGSEventNativeWindow ((CGEventField) 182)

@interface NSObject (PointerObserver)
- (BOOL) nativeConnectionWillPostWaylandPointerEvent: (CGEventRef) event;
+ (id) currentDisplay;
@end

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        id display = [NSClassFromString(@"NSDisplay") currentDisplay];

        if (![display respondsToSelector: @selector(nativeConnectionWillPostWaylandPointerEvent:)]) {
            printf("SKIP: no Wayland display\n");
            return 77;
        }

        static const struct {
            CGEventType type;
            const char *name;
        } events[] = {
                {kCGEventLeftMouseDown, "mouse down"},
                {kCGEventLeftMouseUp, "mouse up"},
                {kCGEventMouseMoved, "mouse moved"},
                {kCGEventLeftMouseDragged, "mouse dragged"},
        };
        int failures = 0;

        for (unsigned i = 0; i < sizeof(events) / sizeof(events[0]); i++) {
            CGEventRef event = CGEventCreateMouseEvent(NULL, events[i].type, CGPointMake(10, 10), kCGMouseButtonLeft);
            // the address of no surface of any NSWindow
            CGEventSetIntegerValueField(event, kCGSEventNativeWindow, 0x1000);
            if (![display nativeConnectionWillPostWaylandPointerEvent: event]) {
                printf("FAIL: %s of a surface that is no NSWindow's is refused\n", events[i].name);
                failures++;
            }
            CFRelease(event);
        }
        printf("%d failures\n", failures);
        return failures != 0;
    }
}
