// CFLAGS: -framework AppKit
//
// A point on a tab or on an attachment finds that character, not the end of the line. The expected values are those of macOS 26.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;

// A point in the left part of the character finds it with a fraction below a half, one in its right part with a fraction above.
static void check(const char *what, NSLayoutManager *manager, NSUInteger index, CGFloat left, CGFloat right) {
    NSTextContainer *container = [[manager textContainers] objectAtIndex: 0];
    NSRect line = [manager lineFragmentRectForGlyphAtIndex: index effectiveRange: NULL];
    for (int i = 0; i < 2; i++) {
        CGFloat fraction = -1, x = left + (right - left) * (i ? 0.8 : 0.2);
        NSUInteger found = [manager glyphIndexForPoint: NSMakePoint(x, NSMidY(line)) inTextContainer: container
                        fractionOfDistanceThroughGlyph: &fraction];
        if (found != index || (fraction >= 0.5) != i) {
            failures++;
            printf("FAIL %s, %s part: glyph %lu, fraction %.2f; expected glyph %lu\n", what, i ? "right" : "left",
                   (unsigned long) found, fraction, (unsigned long) index);
        }
    }
}

int main(void) {
    @autoreleasepool {
        NSTextStorage *storage = [[NSTextStorage alloc] init];
        NSLayoutManager *manager = [[NSLayoutManager alloc] init];
        NSTextContainer *container = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(400, 1000)];
        [container setLineFragmentPadding: 0];
        [storage addLayoutManager: manager];
        [manager addTextContainer: container];

        // Tab stops every 100 points: each tab reaches from the end of the text before it to the next one.
        NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
        [style setTabStops: [NSArray array]];
        [style setDefaultTabInterval: 100];
        NSDictionary *attributes = [NSDictionary dictionaryWithObjectsAndKeys: [NSFont fontWithName: @"Helvetica" size: 20],
                NSFontAttributeName, style, NSParagraphStyleAttributeName, nil];
        [storage setAttributedString: [[[NSAttributedString alloc] initWithString: @"\tcd\n\t\tef\nii\tx" attributes: attributes] autorelease]];
        [manager glyphRangeForTextContainer: container];
        check("a tab at the start of a line", manager, 0, 0, 100);
        check("the first of two tabs", manager, 4, 0, 100);
        check("the second of two tabs", manager, 5, 100, 200);
        check("a tab in the last line", manager, 11, 10, 100);

        // One attachment 60 points wide, twice in a row, between letters.
        NSImage *image = [[[NSImage alloc] initWithSize: NSMakeSize(60, 20)] autorelease];
        [image lockFocus];
        [[NSColor redColor] set];
        NSRectFill(NSMakeRect(0, 0, 60, 20));
        [image unlockFocus];
        NSTextAttachment *attachment = [[[NSTextAttachment alloc] init] autorelease];
        [attachment setAttachmentCell: [[[NSTextAttachmentCell alloc] initImageCell: image] autorelease]];
        unichar two[] = {NSAttachmentCharacter, NSAttachmentCharacter};
        NSString *string = [NSString stringWithFormat: @"i%@i\nabc", [NSString stringWithCharacters: two length: 2]];
        NSMutableAttributedString *text = [[[NSMutableAttributedString alloc] initWithString: string attributes: attributes] autorelease];
        [text addAttribute: NSAttachmentAttributeName value: attachment range: NSMakeRange(1, 2)];
        [storage setAttributedString: text];
        [manager glyphRangeForTextContainer: container];
        check("an image", manager, 1, 4.5, 64.5);
        check("a second image", manager, 2, 64.5, 124.5);
    }
    if (failures == 0)
        printf("PASS\n");
    else
        printf("%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
