// CFLAGS: -framework AppKit
// Copyright (C) 2026 Darling contributors
//
// The extra line fragment of NSLayoutManager. Public documentation of extraLineFragmentRect: it is there for an empty text and
// after a trailing line break, and NSZeroRect otherwise.
// QUIRK: extraLineFragmentTextContainer is nil when there is no such rectangle (not documented). All checks pass on macOS 26.7.3.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
    else printf("PASS %s\n", what);
}

int main(void)
{
    @autoreleasepool {
        NSTextStorage *storage = [[NSTextStorage alloc] init];
        NSLayoutManager *manager = [[NSLayoutManager alloc] init];
        NSTextContainer *container = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(200, 1000)];
        [manager addTextContainer: container];
        [storage addLayoutManager: manager];
        NSDictionary *attributes = @{ NSFontAttributeName : [NSFont userFontOfSize: 12] };
        const struct { NSString *text; BOOL extra; const char *what; } steps[] = {
            { @"", YES, "empty text has an extra line fragment" },
            { @"ab", NO, "text without a trailing newline has none" },
            { @"ab\n", YES, "a trailing newline makes one" },
            { @"ab\ncd", NO, "text after the newline takes it away" },
            { @"", YES, "emptied text has one again" },
        };
        for (size_t i = 0; i < sizeof(steps) / sizeof(*steps); i++) {
            [storage setAttributedString: [[[NSAttributedString alloc] initWithString: steps[i].text attributes: attributes] autorelease]];
            [manager ensureLayoutForTextContainer: container];
            NSTextContainer *found = manager.extraLineFragmentTextContainer;
            BOOL ok = steps[i].extra ? found == container && manager.extraLineFragmentRect.size.height > 0
                                     : found == nil && NSIsEmptyRect(manager.extraLineFragmentRect);
            expect(ok, steps[i].what);
        }
        [storage setAttributedString: [[[NSAttributedString alloc] initWithString: @"ab\n" attributes: attributes] autorelease]];
        [manager ensureLayoutForTextContainer: container];
        expect(manager.extraLineFragmentRect.origin.y >= NSMaxY([manager lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL]),
               "the extra line lies below the last line");
    }
    return failures != 0;
}
