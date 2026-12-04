// Verifies -[NSLayoutManager glyphIndexForCharacterAtIndex:] maps character indices
// consistently with characterIndexForGlyphAtIndex: and glyphRangeForCharacterRange:.
// Built without ARC: clang -framework AppKit uifoundation-layoutmanager-glyph-index.m
#import <AppKit/AppKit.h>
#include <stdio.h>

@interface NSLayoutManager (GlyphIndexTest)
- (NSUInteger)glyphIndexForCharacterAtIndex:(NSUInteger)charIndex;
@end

static int g_failures;
#define EXPECT(cond) do { \
        if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } \
    } while (0)

int main(void) {
    @autoreleasepool {
        NSTextStorage *storage = [[[NSTextStorage alloc] initWithString:@"Hello Darling layout"] autorelease];
        NSLayoutManager *lm = [[[NSLayoutManager alloc] init] autorelease];
        NSTextContainer *tc = [[[NSTextContainer alloc] initWithContainerSize:NSMakeSize(200, 200)] autorelease];
        [lm addTextContainer:tc];
        [storage addLayoutManager:lm];

        EXPECT([lm respondsToSelector:@selector(glyphIndexForCharacterAtIndex:)]);
        for (NSUInteger i = 0; i < [storage length]; i++) {
            NSUInteger glyphIdx = [lm glyphIndexForCharacterAtIndex:i];
            EXPECT([lm characterIndexForGlyphAtIndex:glyphIdx] == i);
            NSRange glyphRange = [lm glyphRangeForCharacterRange:NSMakeRange(i, 1) actualCharacterRange:NULL];
            EXPECT(glyphIdx == glyphRange.location);
        }
    }
    if (g_failures) {
        fprintf(stderr, "FAIL: %d failure(s)\n", g_failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
