// CFLAGS: -framework AppKit
// Underlines and strikethroughs leave out the white space at both ends of a line, not the space between words. All of it also
// holds on macOS 26.
#import <AppKit/AppKit.h>
#include <stdio.h>
#include <string.h>

static char under[32], strike[32];

static void mark(char *line, NSRange range) {
    for (NSUInteger i = range.location; i < NSMaxRange(range) && i < sizeof(under) - 1; i++)
        line[i] = '_';
}

@interface RecordingLayoutManager : NSLayoutManager
@end

@implementation RecordingLayoutManager
- (void) drawUnderlineForGlyphRange: (NSRange) range
                      underlineType: (NSUnderlineStyle) type
                     baselineOffset: (CGFloat) offset
                   lineFragmentRect: (NSRect) rect
             lineFragmentGlyphRange: (NSRange) line
                    containerOrigin: (NSPoint) origin {
    mark(under, range);
}
- (void) drawStrikethroughForGlyphRange: (NSRange) range
                      strikethroughType: (NSUnderlineStyle) type
                         baselineOffset: (CGFloat) offset
                       lineFragmentRect: (NSRect) rect
                 lineFragmentGlyphRange: (NSRange) line
                        containerOrigin: (NSPoint) origin {
    mark(strike, range);
}
@end

int main(void) {
    int failures = 0;
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSBitmapImageRep *bitmap = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes: NULL
                                                                            pixelsWide: 200
                                                                            pixelsHigh: 200
                                                                         bitsPerSample: 8
                                                                       samplesPerPixel: 4
                                                                              hasAlpha: YES
                                                                              isPlanar: NO
                                                                        colorSpaceName: NSCalibratedRGBColorSpace
                                                                           bytesPerRow: 0
                                                                          bitsPerPixel: 0] autorelease];
        [NSGraphicsContext setCurrentContext: [NSGraphicsContext graphicsContextWithBitmapImageRep: bitmap]];
        NSTextStorage *storage = [[[NSTextStorage alloc] init] autorelease];
        NSLayoutManager *manager = [[[RecordingLayoutManager alloc] init] autorelease];
        [storage addLayoutManager: manager];
        NSTextContainer *container = [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(1000, 10000)] autorelease];
        [manager addTextContainer: container];

        // The decorated range, a range in another colour (it divides the drawing), and the glyphs that get a line.
        struct {
            NSString *text;
            NSRange decorated, red;
            const char *expected;
        } cases[] = {
                {@"WW WW", {0, 5}, {0, 0}, "_____"},      {@"WW WW", {0, 3}, {0, 0}, "___.."},
                {@"WW WW", {2, 3}, {0, 0}, "..___"},      {@"WW WW", {2, 1}, {0, 0}, ".._.."},
                {@"WW WW", {0, 5}, {2, 1}, "_____"},      {@"WW  \nW", {0, 6}, {0, 0}, "__..._"},
                {@"WW  \nW", {0, 5}, {3, 1}, "__...."},   {@"WW  \nW", {0, 3}, {0, 0}, "__...."},
                {@"  WW", {0, 4}, {0, 0}, "..__"},        {@"  WW", {0, 4}, {0, 1}, "..__"},
                {@"  WW", {1, 3}, {0, 0}, "..__"},        {@"WW  ", {0, 4}, {0, 0}, "__.."},
                {@"W\tW", {0, 2}, {0, 0}, "__."},         {@"W\tW", {1, 2}, {0, 0}, ".__"},
                {@"W\t\nW", {0, 4}, {0, 0}, "_.._"},      {@"  \nW", {0, 3}, {0, 0}, "...."},
                {@"WW\u00A0", {0, 3}, {0, 0}, "___"},     {@"WW\u2003", {0, 3}, {0, 0}, "__."},
                {@"WW\u2028W", {0, 4}, {0, 0}, "__._"},
                {@"WW\u2007", {0, 3}, {0, 0}, "__."},     {@"WW\u202F", {0, 3}, {0, 0}, "__."},
                {@"WW\u200B", {0, 3}, {0, 0}, "__."},     {@"WW\u3000", {0, 3}, {0, 0}, "__."},
                {@"WW\u2060", {0, 3}, {0, 0}, "___"},     {@"WW\uFFFC", {0, 3}, {0, 0}, "___"},
        };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
            for (int kind = 0; kind < 2; kind++) {
                NSString *name = kind == 0 ? NSUnderlineStyleAttributeName : NSStrikethroughStyleAttributeName;
                [storage setAttributedString: [[[NSAttributedString alloc]
                                                      initWithString: cases[i].text
                                                          attributes: @{NSFontAttributeName: [NSFont systemFontOfSize: 20]}]
                                                      autorelease]];
                [storage addAttribute: name value: @(NSUnderlineStyleSingle) range: cases[i].decorated];
                if (cases[i].red.length > 0)
                    [storage addAttribute: NSForegroundColorAttributeName value: [NSColor redColor] range: cases[i].red];
                NSRange all = [manager glyphRangeForTextContainer: container];
                memset(under, 0, sizeof(under));
                memset(strike, 0, sizeof(strike));
                memset(under, '.', all.length);
                memset(strike, '.', all.length);
                [manager drawGlyphsForGlyphRange: all atPoint: NSZeroPoint];
                char *drawn = kind == 0 ? under : strike;
                if (strcmp(drawn, cases[i].expected) != 0) {
                    failures++;
                    printf("FAIL case %zu %s: %s, expected %s\n", i, kind == 0 ? "underline" : "strikethrough", drawn,
                           cases[i].expected);
                }
            }
        }
        printf(failures ? "%d checks failed\n" : "PASS\n", failures);
    }
    return failures ? 1 : 0;
}
