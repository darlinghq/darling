// CFLAGS: -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// NSLayoutManager: -showAttachmentCell:inRect:characterIndex: draws the cell through the cell's
// -drawWithFrame:inView:characterIndex:layoutManager:, and drawing the glyphs of a line with an attachment goes
// through it, so a layout manager subclass can take over the drawing of attachments.
#import <AppKit/AppKit.h>
#include <stdio.h>

// The method is declared by the AppKit header; this keeps the test building against an SDK that predates it.
@interface NSLayoutManager (ShowAttachmentCellDeclaration)
- (void)showAttachmentCell:(NSCell *)cell inRect:(NSRect)rect characterIndex:(NSUInteger)attachmentIndex;
@end

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

@interface ProbeCell : NSTextAttachmentCell {
@public
    NSPoint baselineOffset;
    int draws;
    NSRect frame;
    NSUInteger characterIndex;
    NSLayoutManager *layoutManager;
}
@end
@implementation ProbeCell
- (NSSize)cellSize { return NSMakeSize(30, 14); }
- (NSPoint)cellBaselineOffset { return baselineOffset; }
- (void)drawWithFrame:(NSRect)cellFrame inView:(NSView *)view characterIndex:(NSUInteger)index layoutManager:(NSLayoutManager *)lm {
    draws++;
    frame = cellFrame;
    characterIndex = index;
    layoutManager = lm;
}
@end

@interface RecordingLayoutManager : NSLayoutManager {
@public
    int shown;
    NSCell *cell;
    NSRect rect;
    NSUInteger index;
}
@end
@implementation RecordingLayoutManager
- (void)showAttachmentCell:(NSCell *)c inRect:(NSRect)r characterIndex:(NSUInteger)i {
    shown++;
    cell = c;
    rect = r;
    index = i;
    [super showAttachmentCell:c inRect:r characterIndex:i];
}
@end

int main(void) {
    @autoreleasepool {
        ProbeCell *cell = [[[ProbeCell alloc] initTextCell:@""] autorelease];

        // Called directly: the cell is drawn in the rectangle, for the character, by this layout manager.
        NSLayoutManager *direct = [[NSLayoutManager alloc] init];
        if (![direct respondsToSelector:@selector(showAttachmentCell:inRect:characterIndex:)]) {
            failures++;
            printf("FAIL NSLayoutManager does not answer -showAttachmentCell:inRect:characterIndex:\n");
        } else {
            [direct showAttachmentCell:cell inRect:NSMakeRect(3, 4, 30, 14) characterIndex:7];
            CHECK(cell->draws == 1, "the cell was drawn %d times", cell->draws);
            CHECK(NSEqualRects(cell->frame, NSMakeRect(3, 4, 30, 14)), "the cell drew in %s", [NSStringFromRect(cell->frame) UTF8String]);
            CHECK(cell->characterIndex == 7, "the cell drew for character %lu", (unsigned long)cell->characterIndex);
            CHECK(cell->layoutManager == direct, "the cell drew for another layout manager");
        }
        [direct release];

        // Drawing a line with an attachment reaches the method, for the attachment's character and the cell's size.
        cell->draws = 0;
        NSFont *font = [NSFont fontWithName:@"Helvetica" size:14];
        NSDictionary *attributes = @{NSFontAttributeName: font};
        NSTextAttachment *attachment = [[[NSTextAttachment alloc] init] autorelease];
        [attachment setAttachmentCell:cell];
        NSMutableAttributedString *text = [[[NSMutableAttributedString alloc] initWithString:@"ab" attributes:attributes] autorelease];
        [text appendAttributedString:[NSAttributedString attributedStringWithAttachment:attachment]];
        [text appendAttributedString:[[[NSAttributedString alloc] initWithString:@"cd" attributes:attributes] autorelease]];
        NSTextStorage *storage = [[NSTextStorage alloc] initWithAttributedString:text];
        RecordingLayoutManager *lm = [[RecordingLayoutManager alloc] init];
        NSTextContainer *tc = [[NSTextContainer alloc] initWithContainerSize:NSMakeSize(400, 100)];
        [lm addTextContainer:tc];
        [storage addLayoutManager:lm];
        NSRange glyphs = [lm glyphRangeForTextContainer:tc];

        NSBitmapImageRep *bitmap = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:240 pixelsHigh:40 bitsPerSample:8
                                                                       samplesPerPixel:4 hasAlpha:YES isPlanar:NO
                                                                        colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:240 * 4
                                                                          bitsPerPixel:32] autorelease];
        memset([bitmap bitmapData], 255, 240 * 4 * 40);
        [NSGraphicsContext saveGraphicsState];
        NSGraphicsContext *context = [NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
        [NSGraphicsContext setCurrentContext:context];
        [lm drawGlyphsForGlyphRange:glyphs atPoint:NSZeroPoint];
        [context flushGraphics];
        [NSGraphicsContext restoreGraphicsState];

        CHECK(lm->shown == 1, "drawing the glyphs showed %d attachment cells", lm->shown);
        CHECK(lm->cell == cell, "the attachment cell shown is not the attachment's cell");
        CHECK(lm->index == 2, "the attachment cell was shown for character %lu", (unsigned long)lm->index);
        CHECK(lm->rect.size.width == 30 && lm->rect.size.height == 14, "the attachment cell was shown in %s", [NSStringFromRect(lm->rect) UTF8String]);
        NSRect box = [lm boundingRectForGlyphRange:NSMakeRange(2, 1) inTextContainer:tc];
        CHECK(fabs(lm->rect.origin.x - box.origin.x) <= 1, "the attachment cell was shown at x %g, its glyph is at x %g", lm->rect.origin.x, box.origin.x);
        CHECK(NSEqualRects(cell->frame, lm->rect), "the cell drew in %s, not in the rectangle shown", [NSStringFromRect(cell->frame) UTF8String]);
        CHECK(cell->draws == 1 && cell->characterIndex == 2, "the cell drew %d times, for character %lu", cell->draws, (unsigned long)cell->characterIndex);

        // The cell's baseline offset moves the frame it is shown in.
        NSRect plainRect = lm->rect;
        cell->baselineOffset = NSMakePoint(3, 2);
        [lm invalidateLayoutForCharacterRange:NSMakeRange(0, [storage length]) actualCharacterRange:NULL];
        memset([bitmap bitmapData], 255, 240 * 4 * 40);
        [NSGraphicsContext saveGraphicsState];
        context = [NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
        [NSGraphicsContext setCurrentContext:context];
        [lm drawGlyphsForGlyphRange:glyphs atPoint:NSZeroPoint];
        [context flushGraphics];
        [NSGraphicsContext restoreGraphicsState];
        CHECK(lm->rect.origin.x - plainRect.origin.x == 3 && lm->rect.origin.y - plainRect.origin.y == 2,
              "a baseline offset of (3, 2) moved the frame from %s to %s", [NSStringFromRect(plainRect) UTF8String],
              [NSStringFromRect(lm->rect) UTF8String]);

        [tc release];
        [lm release];
        [storage release];
    }
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
