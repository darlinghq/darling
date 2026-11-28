// CFLAGS: -framework AppKit -fno-objc-arc
// Copyright (C) 2026 Lubos Dolezel
//
// The links of the key view loop (-nextKeyView, -previousKeyView) are not retained, so they must read nil once the
// view they link to has been deallocated, and a view whose key view was deallocated still hides: the key view that
// hiding the view with the focus asks for is not a dangling pointer. Before, the links kept pointing at the freed view
// and hiding the view with the focus sent a message to freed memory.
// Needs an X display or a Wayland compositor. Prints PASS/FAIL lines; exits 1 on a failure.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, NSString *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    if (!ok)
        failures++;
}

static NSView *newView(void)
{
    return [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)];
}

// Reading a link hands out an autoreleased reference, so it keeps the view alive until the pool is drained: the
// views are checked after the pools they were read in are gone.
int main(void)
{
    @autoreleasepool {
        setvbuf(stdout, NULL, _IONBF, 0);
        [NSApplication sharedApplication];

        // a -> b -> c -> a; b goes away
        NSView *a = newView(), *b = newView(), *c = newView();
        @autoreleasepool {
            [a setNextKeyView:b];
            [b setNextKeyView:c];
            [c setNextKeyView:a];
            expect([a nextKeyView] == b && [c previousKeyView] == b, @"the links are set");
        }
        [b release];
        @autoreleasepool {
            expect([a nextKeyView] == nil, @"the next key view of a view reads nil once that view is deallocated");
            expect([c previousKeyView] == nil, @"the previous key view of a view reads nil once that view is deallocated");
            expect([c nextKeyView] == a && [a previousKeyView] == c, @"the links to the views that remain are unchanged");
        }
        [c release];
        @autoreleasepool {
            expect([a nextKeyView] == nil && [a previousKeyView] == nil, @"no link is left once the others are deallocated");
        }
        [a release];

        // Two views link to the same next view (as a stale or rebuilt loop can leave them); it goes away
        NSView *d = newView(), *e = newView(), *f = newView();
        [d setNextKeyView:f];
        [e setNextKeyView:f];
        [f release];
        @autoreleasepool {
            expect([d nextKeyView] == nil && [e nextKeyView] == nil, @"every link to a deallocated view reads nil");
        }
        [d release];
        [e release];

        // A view that was re-pointed away from keeps no link to the view that links to others now
        NSView *g = newView(), *h = newView(), *i = newView();
        [g setNextKeyView:h];
        [g setNextKeyView:i];
        [g release];
        @autoreleasepool {
            expect([h previousKeyView] == nil && [i previousKeyView] == nil,
                   @"no previous key view is left once the view that linked to them is deallocated");
        }
        [h release];
        [i release];

        // Hiding the view with the focus when its next key view was deallocated
        NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 300, 200)
                                                       styleMask:NSWindowStyleMaskTitled
                                                         backing:NSBackingStoreBuffered
                                                           defer:NO];
        [window setReleasedWhenClosed:NO];
        [window setAutorecalculatesKeyViewLoop:NO];
        NSTextField *first = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 100, 22)];
        NSTextField *middle = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 30, 100, 22)];
        @autoreleasepool {
            for (NSView *view in @[ first, middle ])
                [[window contentView] addSubview:view];
            [first setNextKeyView:middle];
            [window makeKeyAndOrderFront:nil];
            [window makeFirstResponder:first];
            [middle removeFromSuperview];
        }
        [middle release];
        @autoreleasepool {
            [first setHidden:YES];
            expect([first isHidden] && [first nextKeyView] == nil, @"hiding a view whose next key view was deallocated works");
        }
        [window close];
        [window release];
        [first release];
    }
    return failures != 0;
}
