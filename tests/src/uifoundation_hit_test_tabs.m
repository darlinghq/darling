// CFLAGS: -framework AppKit
//
// A point on a tab or on an attachment finds that character, not the end of the line. The expected values are those of macOS 26.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;

// A point in the left part of the character finds it with a fraction below a half, one in its right part with a fraction above.
static void expect(const char *what, NSLayoutManager *manager, NSUInteger index, CGFloat left, CGFloat right) {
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
        expect("a tab at the start of a line", manager, 0, 0, 100);
        expect("the first of two tabs", manager, 4, 0, 100);
        expect("the second of two tabs", manager, 5, 100, 200);
        expect("a tab in the last line", manager, 11, 10, 100);

        // One attachment 60 points wide, twice in a row, between letters.
        NSImage *image = [[[NSImage alloc] initWithSize: NSMakeSize(60, 20)] autorelease];
        NSTextAttachment *attachment = [[[NSTextAttachment alloc] init] autorelease];
        [attachment setAttachmentCell: [[[NSTextAttachmentCell alloc] initImageCell: image] autorelease]];
        unichar two[] = {NSAttachmentCharacter, NSAttachmentCharacter};
        NSString *string = [NSString stringWithFormat: @"i%@i\nabc", [NSString stringWithCharacters: two length: 2]];
        NSMutableAttributedString *text = [[[NSMutableAttributedString alloc] initWithString: string attributes: attributes] autorelease];
        [text addAttribute: NSAttachmentAttributeName value: attachment range: NSMakeRange(1, 2)];
        [storage setAttributedString: text];
        [manager glyphRangeForTextContainer: container];
        CGFloat letter = [@"i" sizeWithAttributes: attributes].width;
        expect("an image", manager, 1, letter, letter + 60);
        expect("a second image", manager, 2, letter + 60, letter + 120);
        for (NSUInteger i = 1; i <= 2; i++) {
            NSRect rect = [manager boundingRectForGlyphRange: NSMakeRange(i, 1) inTextContainer: container];
            CGFloat left = letter + (i == 1 ? 0 : 60), location = [manager locationForGlyphAtIndex: i].x;
            if (fabs(NSMinX(rect) - left) > 0.7 || fabs(NSWidth(rect) - 60) > 0.7 || fabs(location - left) > 0.7) {
                failures++;
                printf("FAIL image %lu: from %.2f, width %.2f, location %.2f\n", (unsigned long) i, NSMinX(rect), NSWidth(rect), location);
            }
        }

        // The line fragment padding after a tab that ends the text is not a part of it: the tab reaches from 20 to 120.
        [container setLineFragmentPadding: 20];
        [storage setAttributedString: [[[NSAttributedString alloc] initWithString: @"\t" attributes: attributes] autorelease]];
        [manager glyphRangeForTextContainer: container];
        CGFloat fraction = 0;
        [manager glyphIndexForPoint: NSMakePoint(60, 5) inTextContainer: container fractionOfDistanceThroughGlyph: &fraction];
        if (fabs(fraction - 0.4) > 0.03) {
            failures++;
            printf("FAIL a tab that ends the text: fraction %.3f, expected 0.4\n", fraction);
        }

        // Tab stops are measured from the end of the padding, whatever the indent.
        for (int i = 0; i < 4; i++) {
            NSMutableParagraphStyle *stops = [[style mutableCopy] autorelease];
            [stops setFirstLineHeadIndent: i % 2 ? 30 : 0];
            if (i >= 2)
                [stops setTabStops: [NSArray arrayWithObject: [[[NSTextTab alloc] initWithType: NSLeftTabStopType location: 150] autorelease]]];
            NSMutableAttributedString *tabbed = [[[NSMutableAttributedString alloc] initWithString: @"a\tb" attributes: attributes] autorelease];
            [tabbed addAttribute: NSParagraphStyleAttributeName value: stops range: NSMakeRange(0, 3)];
            [storage setAttributedString: tabbed];
            [manager glyphRangeForTextContainer: container];
            CGFloat location = [manager locationForGlyphAtIndex: 2].x, stop = i >= 2 ? 170 : 120;
            if (fabs(location - stop) > 0.5) {
                failures++;
                printf("FAIL tab stop %d: text at %.2f, expected %.0f\n", i, location, stop);
            }
        }

        // A tab that does not end its line, in a paragraph with space before it, reaches all the way to the tab stop.
        [style setParagraphSpacingBefore: 10];
        [storage setAttributedString: [[[NSAttributedString alloc] initWithString: @"x\n\tcd" attributes: attributes] autorelease]];
        [manager glyphRangeForTextContainer: container];
        NSRect after = [manager boundingRectForGlyphRange: NSMakeRange(3, 1) inTextContainer: container];
        NSUInteger found = [manager glyphIndexForPoint: NSMakePoint(NSMinX(after) - 3, NSMidY(after)) inTextContainer: container
                        fractionOfDistanceThroughGlyph: &fraction];
        if (found != 2 || fraction < 0.9) {
            failures++;
            printf("FAIL the end of a tab after paragraph spacing: glyph %lu, fraction %.3f\n", (unsigned long) found, fraction);
        }
    }
    if (failures == 0)
        printf("PASS\n");
    else
        printf("%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
