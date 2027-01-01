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

// A label with characters of another font is as tall as a Latin one and still shows all of them: what reaches past its
// bounds is drawn too, and is gone from the window when the label changes, moves, hides or is removed.

#import <AppKit/AppKit.h>
#include <stdio.h>

@interface White : NSView
@end
@implementation White
- (BOOL) isFlipped {
    return YES;
}
- (void) drawRect: (NSRect) rect {
    [[NSColor whiteColor] set];
    NSRectFill(rect);
}
@end

static int failures;

static void expect(const char *what, BOOL good) {
    if (!good) {
        failures++;
        printf("FAIL %s\n", what);
    }
}

// A window of macOS 26 cannot be read back this way; the view is then drawn anew, which cannot show what was left
// behind.
static BOOL windowCanBeRead = YES;

// The dark pixels of what the window shows of the view, all of them and those outside the rect.
static void ink(NSView *view, NSRect rect, int *all, int *outside) {
    NSBitmapImageRep *rep = nil;
    if (windowCanBeRead) {
        [[view window] displayIfNeeded];
        [view lockFocus];
        rep = [[[NSBitmapImageRep alloc] initWithFocusedViewRect: [view bounds]] autorelease];
        [view unlockFocus];
        // The board is white where nothing else is drawn.
        windowCanBeRead = rep != nil && [[[rep colorAtX: 1 y: 1] colorUsingColorSpace:
                [NSColorSpace deviceRGBColorSpace]] brightnessComponent] > 0.9;
    }
    if (!windowCanBeRead) {
        rep = [view bitmapImageRepForCachingDisplayInRect: [view bounds]];
        [view cacheDisplayInRect: [view bounds] toBitmapImageRep: rep];
    }
    CGFloat scale = [rep pixelsWide] / NSWidth([view bounds]);
    *all = *outside = 0;
    for (int y = 0; y < [rep pixelsHigh]; y++) {
        for (int x = 0; x < [rep pixelsWide]; x++) {
            NSColor *color = [[rep colorAtX: x y: y] colorUsingColorSpace: [NSColorSpace deviceRGBColorSpace]];
            if ([color brightnessComponent] < 0.9) {
                (*all)++;
                if (!NSPointInRect(NSMakePoint((x + 0.5) / scale, (y + 0.5) / scale), rect))
                    (*outside)++;
            }
        }
    }
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSString *thai = @"\u0E17\u0E35\u0E48\u0E19\u0E49\u0E33 \u0E0E\u0E39";
        NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(100, 100, 200, 120)
                                                       styleMask: NSTitledWindowMask
                                                         backing: NSBackingStoreBuffered
                                                           defer: NO];
        White *board = [[[White alloc] initWithFrame: NSMakeRect(0, 0, 200, 120)] autorelease];
        [window setContentView: board];
        [window orderFront: nil];

        NSTextField *label = [[[NSTextField alloc] initWithFrame: NSMakeRect(20, 40, 10, 10)] autorelease];
        [label setBezeled: NO];
        [label setDrawsBackground: NO];
        [label setEditable: NO];
        [label setFont: [NSFont systemFontOfSize: 18]];
        [label setStringValue: @"Latin"];
        [label sizeToFit];
        CGFloat latinHeight = NSHeight([label frame]);
        [label setStringValue: thai];
        [label sizeToFit];
        expect("a Thai label is as tall as a Latin one", NSHeight([label frame]) == latinHeight);
        NSRect frame = [label frame];

        // With room around it nothing of the text can be lost.
        int all, outside, whole, ignored;
        [board addSubview: label];
        [label setFrame: NSMakeRect(20, 30, NSWidth(frame), NSHeight(frame) + 30)];
        ink(board, frame, &whole, &ignored);
        expect("the text is drawn", whole > 0);
        [label setFrame: frame];
        ink(board, frame, &all, &outside);
        expect("all of the text of a label sized to fit is drawn", all == whole);

        [label setStringValue: @"a"];
        ink(board, frame, &all, &outside);
        expect("nothing is left outside after the text changed", all > 0 && outside == 0);

        [label setStringValue: thai];
        NSRect moved = NSOffsetRect(frame, 0, 40);
        ink(board, frame, &all, &outside);
        [label setFrameOrigin: moved.origin];
        ink(board, moved, &all, &outside);
        expect("the text moves with the label", all == whole);

        [label setHidden: YES];
        ink(board, moved, &all, &outside);
        expect("nothing is left after the label hid", all == 0);

        [label setHidden: NO];
        ink(board, moved, &all, &outside);
        expect("the text comes back with the label", all == whole);

        [label removeFromSuperview];
        ink(board, moved, &all, &outside);
        expect("nothing is left after the label was removed", all == 0);

        printf("%s\n", failures ? "FAIL" : "PASS");
        return failures != 0;
    }
}
