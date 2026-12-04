// CFLAGS: -framework AppKit
// Guest test: a strikethrough is drawn in its own colour, else in the text's foreground colour.
// "Hello" is red with a strikethrough and no strikethrough colour; "world" is black with a strikethrough whose
// colour is blue. The line is drawn through a text view (a flipped context, where the line lands in the bitmap)
// and must run across each word in the expected colour. It used to take the colour of the underline attribute,
// which a strikethrough run does not carry, and so was always the default text colour.
//
// Needs an X display. Prints PASS or FAIL lines, then ALL PASSED or FAILED n.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *name)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

// The longest horizontal run of pixels, in the columns [x0, x1) of a 32-bit RGBA bitmap, that are clearly
// red (channel 0) or clearly blue (channel 2): that channel exceeds the other two by 60, so an antialiased
// line over white still counts.
static NSUInteger longestRun(NSBitmapImageRep *rep, NSInteger x0, NSInteger x1, int channel)
{
    NSUInteger longest = 0;
    const unsigned char *data = [rep bitmapData];
    NSInteger bpp = [rep bitsPerPixel] / 8, row = [rep bytesPerRow];
    for (NSInteger y = 0; y < [rep pixelsHigh]; y++) {
        NSUInteger run = 0;
        for (NSInteger x = x0; x < x1 && x < [rep pixelsWide]; x++) {
            const unsigned char *p = data + y * row + x * bpp;
            BOOL hit = p[3] > 128 && p[channel] > p[(channel + 1) % 3] + 60 && p[channel] > p[(channel + 2) % 3] + 60;
            run = hit ? run + 1 : 0;
            if (run > longest)
                longest = run;
        }
    }
    return longest;
}

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];

        NSFont *font = [NSFont systemFontOfSize: 16];
        NSMutableAttributedString *text = [[[NSMutableAttributedString alloc]
                initWithString: @"Hello world"
                    attributes: @{NSFontAttributeName: font, NSForegroundColorAttributeName: [NSColor redColor]}]
                autorelease];
        [text addAttribute: NSStrikethroughStyleAttributeName value: @(NSUnderlineStyleThick) range: NSMakeRange(0, 11)];
        [text addAttributes: @{NSForegroundColorAttributeName: [NSColor blackColor],
                               NSStrikethroughColorAttributeName: [NSColor blueColor]}
                      range: NSMakeRange(6, 5)];

        NSTextView *view = [[[NSTextView alloc] initWithFrame: NSMakeRect(0, 0, 240, 40)] autorelease];
        [[view textStorage] setAttributedString: text];
        [view setDrawsBackground: YES];
        [view setBackgroundColor: [NSColor whiteColor]];
        NSLayoutManager *manager = [view layoutManager];
        NSTextContainer *container = [view textContainer];
        [manager ensureLayoutForTextContainer: container];
        NSPoint origin = [view textContainerOrigin];
        NSRect hello = NSOffsetRect([manager boundingRectForGlyphRange: NSMakeRange(0, 5) inTextContainer: container],
                                    origin.x, origin.y);
        NSRect world = NSOffsetRect([manager boundingRectForGlyphRange: NSMakeRange(6, 5) inTextContainer: container],
                                    origin.x, origin.y);
        expect(NSWidth(hello) > 10 && NSMinX(world) > NSMaxX(hello), "layout of the two words");

        NSBitmapImageRep *rep = [view bitmapImageRepForCachingDisplayInRect: [view bounds]];
        [view cacheDisplayInRect: [view bounds] toBitmapImageRep: rep];

        NSUInteger red = longestRun(rep, NSMinX(hello), NSMaxX(hello), 0);
        expect(red * 10 >= NSWidth(hello) * 8, "no strikethrough colour: the line takes the red foreground colour");
        NSUInteger blue = longestRun(rep, NSMinX(world), NSMaxX(world), 2);
        expect(blue * 10 >= NSWidth(world) * 8, "a strikethrough colour: the line is blue over black text");
    }
    if (failures)
        printf("FAILED %d\n", failures);
    else
        printf("ALL PASSED\n");
    return failures != 0;
}
