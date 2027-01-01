// CFLAGS: -framework AppKit
//
// NSLayoutManager -_drawAttachment:atCharacterIndex:atPoint: must check
// _UIFoundationCurrentContextIsFlipped() rather than [textView isFlipped], and in
// flipped contexts positive cellBaselineOffset.y raises the attachment cell
// (decreasing frame.origin.y). Otherwise inline attachments drawn via
// NSStringDrawer / NSTextField (where textView is nil) draw downward from the
// baseline and are clipped out of single-line text fields, and flipped
// baselineOffset shifts the cell in the wrong vertical direction.
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(cond, ...)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            failures++;                                                        \
            printf("FAIL %s: ", #cond);                                        \
            printf(__VA_ARGS__);                                               \
            printf("\n");                                                      \
        }                                                                      \
    } while (0)

@interface ProbeAttachmentCell : NSTextAttachmentCell {
@public
    NSSize cellSizeValue;
    NSPoint baselineOffsetValue;
}
@end

@implementation ProbeAttachmentCell
- (NSSize)cellSize { return cellSizeValue; }
- (NSPoint)cellBaselineOffset { return baselineOffsetValue; }
- (void)drawWithFrame:(NSRect)cellFrame
               inView:(NSView *)view
       characterIndex:(NSUInteger)index
        layoutManager:(NSLayoutManager *)lm
{
}
@end

@interface RecordingLayoutManager : NSLayoutManager {
@public
    int shownCount;
    NSRect shownRect;
}
@end

@implementation RecordingLayoutManager
- (void)showAttachmentCell:(NSCell *)cell
                    inRect:(NSRect)rect
            characterIndex:(NSUInteger)attachmentIndex
{
    shownCount++;
    shownRect = rect;
    [super showAttachmentCell:cell inRect:rect characterIndex:attachmentIndex];
}
@end

static NSData *makeSolidRedPNGData(NSSize size)
{
    NSInteger w = (NSInteger)size.width;
    NSInteger h = (NSInteger)size.height;
    NSBitmapImageRep *rep = [[[NSBitmapImageRep alloc]
        initWithBitmapDataPlanes:NULL
                      pixelsWide:w
                      pixelsHigh:h
                   bitsPerSample:8
                 samplesPerPixel:4
                        hasAlpha:YES
                        isPlanar:NO
                  colorSpaceName:NSDeviceRGBColorSpace
                     bytesPerRow:w * 4
                    bitsPerPixel:32] autorelease];
    unsigned char *px = [rep bitmapData];
    NSInteger bpr = [rep bytesPerRow];
    for (NSInteger r = 0; r < h; r++) {
        for (NSInteger c = 0; c < w; c++) {
            unsigned char *p = px + r * bpr + c * 4;
            p[0] = 255;
            p[1] = 0;
            p[2] = 0;
            p[3] = 255;
        }
    }
    return [rep representationUsingType:NSPNGFileType properties:@{}];
}

static void drawInBitmapContext(RecordingLayoutManager *lm,
                                NSRange glyphs,
                                NSPoint drawOrigin,
                                BOOL flipped,
                                CGFloat height)
{
    NSInteger w = 240;
    NSInteger h = (NSInteger)height;
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef cg = CGBitmapContextCreate(NULL, w, h, 8, w * 4, cs,
                                            kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    if (flipped) {
        CGContextTranslateCTM(cg, 0, height);
        CGContextScaleCTM(cg, 1, -1);
    }
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext *gc =
        [NSGraphicsContext graphicsContextWithGraphicsPort:cg flipped:flipped];
    [NSGraphicsContext setCurrentContext:gc];
    lm->shownCount = 0;
    // The offset of the cell counts when the text is laid out.
    [lm invalidateLayoutForCharacterRange:NSMakeRange(0, [[lm textStorage] length]) actualCharacterRange:NULL];
    [lm drawGlyphsForGlyphRange:glyphs atPoint:drawOrigin];
    [NSGraphicsContext restoreGraphicsState];
    CGContextRelease(cg);
}

static NSTextStorage *makeAttachmentStorage(ProbeAttachmentCell *cell, NSFont *font)
{
    NSDictionary *attrs = @{NSFontAttributeName: font};
    NSTextAttachment *att = [[[NSTextAttachment alloc] init] autorelease];
    [att setAttachmentCell:cell];
    NSMutableAttributedString *text =
        [[[NSMutableAttributedString alloc] initWithString:@"ab" attributes:attrs] autorelease];
    [text appendAttributedString:[NSAttributedString attributedStringWithAttachment:att]];
    [text appendAttributedString:[[[NSAttributedString alloc] initWithString:@"cd" attributes:attrs] autorelease]];
    return [[NSTextStorage alloc] initWithAttributedString:text];
}

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSFont *font = [NSFont fontWithName:@"Helvetica" size:14];
        CHECK(font != nil, "Helvetica 14 loaded");
        if (font == nil) {
            printf("%d failure(s)\n", failures);
            return 1;
        }

        // Cases 1 & 2: flipped context with no NSTextView (NSStringDrawer / NSTextField path).
        {
            ProbeAttachmentCell *cell = [[[ProbeAttachmentCell alloc] initTextCell:@""] autorelease];
            cell->cellSizeValue = NSMakeSize(12, 6); // lower than the text, so that an offset does not move the baseline
            cell->baselineOffsetValue = NSZeroPoint;

            NSTextStorage *storage = makeAttachmentStorage(cell, font);
            RecordingLayoutManager *lm = [[RecordingLayoutManager alloc] init];
            NSTextContainer *tc = [[NSTextContainer alloc] initWithContainerSize:NSMakeSize(400, 40)];
            [lm addTextContainer:tc];
            [storage addLayoutManager:lm];
            NSRange glyphs = [lm glyphRangeForTextContainer:tc];
            CGFloat baselineY = [lm locationForGlyphAtIndex:2].y;

            drawInBitmapContext(lm, glyphs, NSZeroPoint, YES, 40.0);
            NSRect plainRect = lm->shownRect;
            CHECK(lm->shownCount == 1, "case 1: shown once (got %d)", lm->shownCount);
            CHECK(fabs(plainRect.size.width - 12.0) < 0.5 && fabs(plainRect.size.height - 6.0) < 0.5,
                  "case 1: size is 12x6 (got %s)", [NSStringFromRect(plainRect) UTF8String]);
            CHECK(plainRect.origin.y < baselineY,
                  "case 1: attachment top sits above baseline (origin.y=%g baseline=%g)",
                  plainRect.origin.y, baselineY);
            CHECK(fabs(NSMaxY(plainRect) - baselineY) <= 1.0,
                  "case 1: attachment bottom rests on baseline (maxY=%g baseline=%g)",
                  NSMaxY(plainRect), baselineY);

            // Case 2a: positive baselineOffset.y (+2) raises cell (decreases origin.y in flipped coords).
            cell->baselineOffsetValue = NSMakePoint(3, 2);
            drawInBitmapContext(lm, glyphs, NSZeroPoint, YES, 40.0);
            CHECK(fabs((lm->shownRect.origin.x - plainRect.origin.x) - 3.0) < 0.01,
                  "case 2a: dx=+3 (got %g)", lm->shownRect.origin.x - plainRect.origin.x);
            CHECK(fabs((lm->shownRect.origin.y - plainRect.origin.y) - (-2.0)) < 0.01,
                  "case 2a: flipped dy=-2 for +2 baselineOffset (got %g)",
                  lm->shownRect.origin.y - plainRect.origin.y);

            // Case 2b: negative baselineOffset.y (-3) lowers cell (increases origin.y in flipped coords).
            cell->baselineOffsetValue = NSMakePoint(-1, -3);
            drawInBitmapContext(lm, glyphs, NSZeroPoint, YES, 40.0);
            CHECK(fabs((lm->shownRect.origin.x - plainRect.origin.x) - (-1.0)) < 0.01,
                  "case 2b: dx=-1 (got %g)", lm->shownRect.origin.x - plainRect.origin.x);
            CHECK(fabs((lm->shownRect.origin.y - plainRect.origin.y) - 3.0) < 0.01,
                  "case 2b: flipped dy=+3 for -3 baselineOffset (got %g)",
                  lm->shownRect.origin.y - plainRect.origin.y);

            [tc release];
            [lm release];
            [storage release];
        }

        // Cases 3 & 4: attached flipped NSTextView drawn into unflipped and flipped contexts.
        {
            ProbeAttachmentCell *cell = [[[ProbeAttachmentCell alloc] initTextCell:@""] autorelease];
            cell->cellSizeValue = NSMakeSize(12, 6); // lower than the text, so that an offset does not move the baseline
            cell->baselineOffsetValue = NSZeroPoint;

            NSTextStorage *storage = makeAttachmentStorage(cell, font);
            RecordingLayoutManager *lm = [[RecordingLayoutManager alloc] init];
            NSTextContainer *tc = [[NSTextContainer alloc] initWithContainerSize:NSMakeSize(400, 40)];
            NSTextView *tv = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 400, 40)];
            [tc setTextView:tv];
            [lm addTextContainer:tc];
            [storage addLayoutManager:lm];
            NSRange glyphs = [lm glyphRangeForTextContainer:tc];

            NSRect used = [lm usedRectForTextContainer:tc];
            CGFloat usedHeight = used.size.height;
            CGFloat unflippedBaselineY = usedHeight - [lm locationForGlyphAtIndex:2].y;

            // Case 3: unflipped context uses unflipped math even though tv.isFlipped == YES.
            drawInBitmapContext(lm, glyphs, NSZeroPoint, NO, 40.0);
            NSRect unflippedPlain = lm->shownRect;
            CHECK(fabs(unflippedPlain.origin.y - unflippedBaselineY) <= 1.0,
                  "case 3: unflipped context anchors origin.y at baseline %g (got %g)",
                  unflippedBaselineY, unflippedPlain.origin.y);

            cell->baselineOffsetValue = NSMakePoint(3, 2);
            drawInBitmapContext(lm, glyphs, NSZeroPoint, NO, 40.0);
            CHECK(fabs((lm->shownRect.origin.y - unflippedPlain.origin.y) - 2.0) < 0.01,
                  "case 3: unflipped +2 baselineOffset shifts dy=+2 (got %g)",
                  lm->shownRect.origin.y - unflippedPlain.origin.y);

            // Case 4: flipped NSTextView in flipped context respects baselineOffset sign.
            cell->baselineOffsetValue = NSZeroPoint;
            drawInBitmapContext(lm, glyphs, NSZeroPoint, YES, 40.0);
            NSRect flippedPlain = lm->shownRect;

            cell->baselineOffsetValue = NSMakePoint(0, -2);
            drawInBitmapContext(lm, glyphs, NSZeroPoint, YES, 40.0);
            CHECK(fabs((lm->shownRect.origin.y - flippedPlain.origin.y) - 2.0) < 0.01,
                  "case 4: flipped -2 baselineOffset shifts dy=+2 (got %g)",
                  lm->shownRect.origin.y - flippedPlain.origin.y);

            cell->baselineOffsetValue = NSMakePoint(0, 2);
            drawInBitmapContext(lm, glyphs, NSZeroPoint, YES, 40.0);
            CHECK(fabs((lm->shownRect.origin.y - flippedPlain.origin.y) - (-2.0)) < 0.01,
                  "case 4: flipped +2 baselineOffset shifts dy=-2 (got %g)",
                  lm->shownRect.origin.y - flippedPlain.origin.y);

            [tv release];
            [tc release];
            [lm release];
            [storage release];
        }

        // Case 5: real 16pt single-line NSTextField (isFlipped == YES) renders inline red attachment
        // above the baseline rather than clipping below the field bounds. Use encoded PNG contents
        // so Darling's NSTextAttachmentCell decodes the image even without attachment.image support.
        {
            NSData *png = makeSolidRedPNGData(NSMakeSize(12, 12));
            CHECK(png != nil && [png length] > 0, "case 5: PNG encoded");
            NSTextAttachment *att =
                [[[NSTextAttachment alloc] initWithData:png ofType:@"public.png"] autorelease];
            [att setBounds:NSMakeRect(0, 0, 12, 12)];

            NSDictionary *attrs = @{
                NSFontAttributeName: font,
                NSForegroundColorAttributeName: [NSColor blackColor]
            };
            NSMutableAttributedString *label =
                [[[NSMutableAttributedString alloc] initWithString:@"Click " attributes:attrs] autorelease];
            [label appendAttributedString:[NSAttributedString attributedStringWithAttachment:att]];
            [label appendAttributedString:[[[NSAttributedString alloc] initWithString:@" button" attributes:attrs] autorelease]];

            NSTextField *tf = [[[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 180, 16)] autorelease];
            [tf setEditable:NO];
            [tf setSelectable:NO];
            [tf setBezeled:NO];
            [tf setBordered:NO];
            [tf setDrawsBackground:NO];
            [tf setAttributedStringValue:label];

            NSBitmapImageRep *rep = [tf bitmapImageRepForCachingDisplayInRect:[tf bounds]];
            [tf cacheDisplayInRect:[tf bounds] toBitmapImageRep:rep];

            NSInteger w = [rep pixelsWide];
            NSInteger h = [rep pixelsHigh];
            NSInteger bpp = [rep bitsPerPixel] / 8;
            NSInteger bpr = [rep bytesPerRow];
            const unsigned char *px = [rep bitmapData];
            NSInteger redCount = 0;
            double rowSum = 0.0;
            for (NSInteger r = 0; r < h; r++) {
                for (NSInteger c = 0; c < w; c++) {
                    const unsigned char *p = px + r * bpr + c * bpp;
                    if (p[0] > 200 && p[1] < 60 && p[2] < 60 && p[3] > 200) {
                        redCount++;
                        rowSum += (double)r;
                    }
                }
            }
            double avgRow = redCount > 0 ? rowSum / (double)redCount : -1.0;
            CHECK(redCount >= 100,
                  "case 5: NSTextField inline attachment drew %ld red pixels (expected >= 100)",
                  (long)redCount);
            CHECK(avgRow >= 0.0 && avgRow < 10.0,
                  "case 5: NSTextField inline attachment sits above baseline (avgRow=%.2f)",
                  avgRow);
        }
    }

    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
