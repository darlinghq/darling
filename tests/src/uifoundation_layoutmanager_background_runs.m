// CFLAGS: -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// -[NSLayoutManager drawBackgroundForGlyphRange:atPoint:] colours the characters asked for and no others, with a
// temporary background colour over the one of the text, however long the runs of the attributes are (public
// documentation of NSLayoutManager and its temporary attributes).
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
        failures++;
}

@interface Recorder : NSLayoutManager {
@public
    NSMutableIndexSet *red, *yellow;
}
@end

@implementation Recorder
- (void) fillBackgroundRectArray: (const NSRect *) rects
                           count: (NSUInteger) count
               forCharacterRange: (NSRange) range
                           color: (NSColor *) color {
    [[color isEqual: [NSColor redColor]] ? red : yellow addIndexesInRange: range];
}
@end

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSMutableString *text = [NSMutableString string];
        while ([text length] < 100000)
            [text appendString: @"one two three four five six seven eight\n"];
        NSTextStorage *storage = [[NSTextStorage alloc] initWithString: text];
        [storage addAttribute: NSBackgroundColorAttributeName value: [NSColor yellowColor]
                        range: NSMakeRange(0, [text length])];
        Recorder *manager = [[Recorder alloc] init];
        manager->red = [[NSMutableIndexSet alloc] init];
        manager->yellow = [[NSMutableIndexSet alloc] init];
        NSTextContainer *container = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(500, 1e7)];
        [manager addTextContainer: container];
        [storage addLayoutManager: manager];
        [manager addTemporaryAttribute: NSBackgroundColorAttributeName value: [NSColor redColor]
                     forCharacterRange: NSMakeRange(44, 3)];
        [manager addTemporaryAttribute: NSBackgroundColorAttributeName value: [NSColor redColor]
                     forCharacterRange: NSMakeRange(90, 200)];
        [manager ensureLayoutForTextContainer: container];

        NSImage *image = [[NSImage alloc] initWithSize: NSMakeSize(500, 100)];
        [image lockFocus];
        [manager drawBackgroundForGlyphRange: NSMakeRange(40, 80) atPoint: NSZeroPoint];
        [image unlockFocus];

        NSMutableIndexSet *wanted = [NSMutableIndexSet indexSetWithIndexesInRange: NSMakeRange(44, 3)];
        [wanted addIndexesInRange: NSMakeRange(90, 30)];
        expect([manager->red isEqualToIndexSet: wanted], "the temporary colour is on its characters");
        NSMutableIndexSet *rest = [NSMutableIndexSet indexSetWithIndexesInRange: NSMakeRange(40, 80)];
        [rest removeIndexes: wanted];
        expect([manager->yellow isEqualToIndexSet: rest], "the colour of the text is on the others drawn");
    }
    printf("%s\n", failures == 0 ? "ALL PASSED" : "FAILED");
    return failures ? 1 : 0;
}
