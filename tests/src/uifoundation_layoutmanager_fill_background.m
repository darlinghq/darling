// CFLAGS: -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// NSLayoutManager: -fillBackgroundRectArray:count:forCharacterRange:color: fills the rectangles with the fill colour of the
// graphics state (drawing sets it to the colour before the call), and
// drawing the background of text with a background colour attribute goes through it once per run of that colour, so
// a layout manager subclass can change how backgrounds are painted.
#import <AppKit/AppKit.h>
#include <stdio.h>

// The method is declared by the AppKit header; this keeps the test building against an SDK that predates it.
@interface NSLayoutManager (FillBackgroundDeclaration)
- (void)fillBackgroundRectArray:(const NSRect *)rectArray count:(NSUInteger)rectCount forCharacterRange:(NSRange)charRange color:(NSColor *)color;
@end

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

@interface RecordingLayoutManager : NSLayoutManager {
@public
    int fills;
    NSRange range;
    NSUInteger rectCount;
    NSRect firstRect;
    NSColor *color;
    BOOL callSuper;
}
@end
@implementation RecordingLayoutManager
- (void)fillBackgroundRectArray:(const NSRect *)rects count:(NSUInteger)count forCharacterRange:(NSRange)charRange color:(NSColor *)c {
    fills++;
    range = charRange;
    rectCount = count;
    if (count > 0)
        firstRect = rects[0];
    color = c;
    if (callSuper)
        [super fillBackgroundRectArray:rects count:count forCharacterRange:charRange color:c];
}
@end

static NSBitmapImageRep *newBitmap(void) {
    NSBitmapImageRep *bitmap = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:240 pixelsHigh:40 bitsPerSample:8
                                                                  samplesPerPixel:4 hasAlpha:YES isPlanar:NO
                                                                   colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:240 * 4
                                                                     bitsPerPixel:32];
    memset([bitmap bitmapData], 255, 240 * 4 * 40);
    return bitmap;
}

static NSUInteger redPixels(NSBitmapImageRep *bitmap) {
    NSUInteger count = 0;
    const unsigned char *data = [bitmap bitmapData];
    for (NSInteger y = 0; y < 40; y++)
        for (NSInteger x = 0; x < 240; x++) {
            const unsigned char *p = data + y * [bitmap bytesPerRow] + x * 4;
            if (p[0] > 200 && p[1] < 60 && p[2] < 60)
                count++;
        }
    return count;
}

static NSUInteger bluePixels(NSBitmapImageRep *bitmap) {
    NSUInteger count = 0;
    const unsigned char *data = [bitmap bitmapData];
    for (NSInteger y = 0; y < 40; y++)
        for (NSInteger x = 0; x < 240; x++) {
            const unsigned char *p = data + y * [bitmap bytesPerRow] + x * 4;
            if (p[2] > 200 && p[0] < 60 && p[1] < 60)
                count++;
        }
    return count;
}

int main(void) {
    @autoreleasepool {
        NSColor *red = [NSColor colorWithCalibratedRed:1 green:0 blue:0 alpha:1];

        // Called directly: the default fills each rectangle with the colour.
        NSLayoutManager *direct = [[NSLayoutManager alloc] init];
        if (![direct respondsToSelector:@selector(fillBackgroundRectArray:count:forCharacterRange:color:)]) {
            failures++;
            printf("FAIL NSLayoutManager does not answer -fillBackgroundRectArray:count:forCharacterRange:color:\n");
        } else {
            NSRect rects[2] = {NSMakeRect(10, 5, 20, 10), NSMakeRect(60, 20, 10, 10)};
            NSBitmapImageRep *bitmap = newBitmap();
            [NSGraphicsContext saveGraphicsState];
            NSGraphicsContext *context = [NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
            [NSGraphicsContext setCurrentContext:context];
            // The fill colour of the graphics state is used; the colour argument is the one drawing has already set.
            [[NSColor colorWithCalibratedRed:0 green:0 blue:1 alpha:1] setFill];
            [direct fillBackgroundRectArray:rects count:2 forCharacterRange:NSMakeRange(0, 4) color:red];
            [context flushGraphics];
            [NSGraphicsContext restoreGraphicsState];
            NSUInteger red1 = redPixels(bitmap), blue1 = bluePixels(bitmap);
            CHECK(blue1 == 20 * 10 + 10 * 10 && red1 == 0, "the default implementation painted %lu blue and %lu red pixels, expected 300 and 0",
                  (unsigned long)blue1, (unsigned long)red1);
            [bitmap release];
        }
        [direct release];

        // Drawing the background of text with a background colour reaches the method for that run.
        NSFont *font = [NSFont fontWithName:@"Helvetica" size:14];
        NSMutableAttributedString *text = [[[NSMutableAttributedString alloc] initWithString:@"Hello\nworld"
                                                                                   attributes:@{NSFontAttributeName: font}] autorelease];
        [text addAttribute:NSBackgroundColorAttributeName value:red range:NSMakeRange(6, 5)];
        NSTextStorage *storage = [[NSTextStorage alloc] initWithAttributedString:text];
        RecordingLayoutManager *lm = [[RecordingLayoutManager alloc] init];
        lm->callSuper = YES;
        NSTextContainer *tc = [[NSTextContainer alloc] initWithContainerSize:NSMakeSize(400, 100)];
        [lm addTextContainer:tc];
        [storage addLayoutManager:lm];
        NSRange glyphs = [lm glyphRangeForTextContainer:tc];
        NSRect world = [lm boundingRectForGlyphRange:NSMakeRange(6, 5) inTextContainer:tc];

        NSBitmapImageRep *bitmap = newBitmap();
        [NSGraphicsContext saveGraphicsState];
        NSGraphicsContext *context = [NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
        [NSGraphicsContext setCurrentContext:context];
        [lm drawBackgroundForGlyphRange:glyphs atPoint:NSMakePoint(5, 12)];
        [context flushGraphics];
        [NSGraphicsContext restoreGraphicsState];

        CHECK(lm->fills == 1, "drawing the background filled %d times", lm->fills);
        CHECK(NSEqualRanges(lm->range, NSMakeRange(6, 5)), "the fill was for characters %s", [NSStringFromRange(lm->range) UTF8String]);
        CHECK(lm->color == red, "the fill used another colour");
        CHECK(lm->rectCount == 1, "the fill had %lu rectangles", (unsigned long)lm->rectCount);
        // The rectangle is in the context's coordinates: moved by the origin, and flipped for an unflipped context.
        CGFloat usedHeight = [lm usedRectForTextContainer:tc].size.height;
        NSRect expected = NSMakeRect(world.origin.x + 5, usedHeight - NSMaxY(world) + 12, world.size.width, world.size.height);
        CHECK(fabs(lm->firstRect.origin.x - expected.origin.x) <= 1 && fabs(lm->firstRect.size.width - expected.size.width) <= 1 &&
              fabs(lm->firstRect.origin.y - expected.origin.y) <= 1 && fabs(lm->firstRect.size.height - expected.size.height) <= 1,
              "the fill rectangle %s does not match the text %s moved to %s", [NSStringFromRect(lm->firstRect) UTF8String],
              [NSStringFromRect(world) UTF8String], [NSStringFromRect(expected) UTF8String]);
        CHECK(redPixels(bitmap) > 100, "the subclass called super and %lu red pixels were painted", (unsigned long)redPixels(bitmap));
        [bitmap release];

        // A subclass that does not call super decides alone: nothing is painted.
        lm->callSuper = NO;
        lm->fills = 0;
        bitmap = newBitmap();
        [NSGraphicsContext saveGraphicsState];
        context = [NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
        [NSGraphicsContext setCurrentContext:context];
        [lm drawBackgroundForGlyphRange:glyphs atPoint:NSZeroPoint];
        [context flushGraphics];
        [NSGraphicsContext restoreGraphicsState];
        CHECK(lm->fills == 1 && redPixels(bitmap) == 0, "without super: %d fills, %lu red pixels", lm->fills, (unsigned long)redPixels(bitmap));
        [bitmap release];

        [tc release];
        [lm release];
        [storage release];

        // The highlight of a selection is filled through the method too, for the selected range.
        NSTextStorage *selectedStorage = [[NSTextStorage alloc] initWithString:@"Hello world" attributes:@{NSFontAttributeName: font}];
        RecordingLayoutManager *selectedManager = [[RecordingLayoutManager alloc] init];
        selectedManager->callSuper = YES;
        NSTextContainer *selectedContainer = [[NSTextContainer alloc] initWithContainerSize:NSMakeSize(400, 100)];
        [selectedManager addTextContainer:selectedContainer];
        [selectedStorage addLayoutManager:selectedManager];
        NSTextView *view = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 400, 100) textContainer:selectedContainer];
        [view setSelectedRange:NSMakeRange(2, 4)];
        NSRange selectedGlyphs = [selectedManager glyphRangeForTextContainer:selectedContainer];
        bitmap = newBitmap();
        [NSGraphicsContext saveGraphicsState];
        context = [NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
        [NSGraphicsContext setCurrentContext:context];
        [selectedManager drawBackgroundForGlyphRange:selectedGlyphs atPoint:NSZeroPoint];
        [context flushGraphics];
        [NSGraphicsContext restoreGraphicsState];
        CHECK(selectedManager->fills == 1 && NSEqualRanges(selectedManager->range, NSMakeRange(2, 4)) && selectedManager->color != nil,
              "the selection was filled %d times, for %s", selectedManager->fills, [NSStringFromRange(selectedManager->range) UTF8String]);
        [bitmap release];
        [view release];
        [selectedContainer release];
        [selectedManager release];
        [selectedStorage release];
    }
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
