// NSLayoutManager lays text out lazily, and the geometry queries lineFragmentRectForGlyphAtIndex:effectiveRange:,
// lineFragmentUsedRectForGlyphAtIndex:effectiveRange: and locationForGlyphAtIndex: must perform the layout they need
// (public NSLayoutManager documentation, "Layout Management"). Before the fix they read whatever was laid out, so on a
// fresh layout manager they returned empty rectangles and after an attribute change they returned the stale line.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}

static NSLayoutManager *makeLayout(NSTextStorage *storage)
{
    NSLayoutManager *layout = [[[NSLayoutManager alloc] init] autorelease];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithContainerSize:NSMakeSize(400, 1e6)] autorelease];
    [layout addTextContainer:container];
    [storage addLayoutManager:layout];
    return layout;
}

int main(void)
{
    @autoreleasepool {
        NSFont *small = [NSFont fontWithName:@"Helvetica" size:12];
        NSFont *big = [NSFont fontWithName:@"Helvetica" size:48];
        NSDictionary *attrs = @{ NSFontAttributeName : small };

        NSTextStorage *storage = [[[NSTextStorage alloc] initWithString:@"first line\nsecond line" attributes:attrs] autorelease];
        NSLayoutManager *layout = makeLayout(storage);
        NSRect rect = [layout lineFragmentRectForGlyphAtIndex:0 effectiveRange:NULL];
        expect(rect.size.height > 0 && rect.size.width > 0, "lineFragmentRect lays out a fresh layout manager");

        storage = [[[NSTextStorage alloc] initWithString:@"first line\nsecond line" attributes:attrs] autorelease];
        layout = makeLayout(storage);
        NSRange effective;
        NSRect used = [layout lineFragmentUsedRectForGlyphAtIndex:12 effectiveRange:&effective];
        expect(used.size.width > 0 && used.origin.y > 0, "lineFragmentUsedRect lays out the line that holds the glyph");
        expect(effective.location == 11, "the effective range of the second line starts after the newline");

        storage = [[[NSTextStorage alloc] initWithString:@"first line\nsecond line" attributes:attrs] autorelease];
        layout = makeLayout(storage);
        NSPoint location = [layout locationForGlyphAtIndex:4];
        expect(location.x > 0, "locationForGlyphAtIndex lays out a fresh layout manager");

        // An attribute change is reflected by the next query, with no other call in between.
        CGFloat before = [layout lineFragmentRectForGlyphAtIndex:0 effectiveRange:NULL].size.height;
        [storage addAttribute:NSFontAttributeName value:big range:NSMakeRange(0, 5)];
        CGFloat after = [layout lineFragmentRectForGlyphAtIndex:0 effectiveRange:NULL].size.height;
        expect(after > before * 2, "a larger font in the line grows the line fragment on the next query");
    }
    return failures ? 1 : 0;
}
