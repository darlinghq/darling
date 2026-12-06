// CFLAGS: -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// NSLayoutManager: -characterIndexForPoint:inTextContainer:fractionOfDistanceBetweenInsertionPoints: gives the
// character under a point in the container and how far through it the point is, and accepts NULL for the fraction.
#import <AppKit/AppKit.h>
#include <stdio.h>

// The method is declared by the AppKit header; this keeps the test building against an SDK that predates it.
@interface NSLayoutManager (CharacterIndexDeclaration)
- (NSUInteger)characterIndexForPoint:(NSPoint)point inTextContainer:(NSTextContainer *)container
    fractionOfDistanceBetweenInsertionPoints:(CGFloat *)partialFraction;
@end

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    @autoreleasepool {
        NSFont *font = [NSFont fontWithName:@"Helvetica" size:14];
        NSTextStorage *storage = [[NSTextStorage alloc] initWithString:@"Hello world, hello glyphs"
                                                            attributes:@{NSFontAttributeName: font}];
        NSLayoutManager *lm = [[NSLayoutManager alloc] init];
        NSTextContainer *tc = [[NSTextContainer alloc] initWithContainerSize:NSMakeSize(400, 100)];
        [lm addTextContainer:tc];
        [storage addLayoutManager:lm];
        (void)[lm glyphRangeForTextContainer:tc];

        if (![lm respondsToSelector:@selector(characterIndexForPoint:inTextContainer:fractionOfDistanceBetweenInsertionPoints:)]) {
            failures++;
            printf("FAIL NSLayoutManager does not answer -characterIndexForPoint:inTextContainer:fractionOfDistanceBetweenInsertionPoints:\n");
        } else {
            // Points a quarter, half and three quarters of the way through each of the first characters.
            for (NSUInteger i = 0; i < 11; i++) {
                NSRect box = [lm boundingRectForGlyphRange:NSMakeRange(i, 1) inTextContainer:tc];
                if (box.size.width < 2)
                    continue;
                static const CGFloat steps[] = {0.25, 0.5, 0.75};
                for (int s = 0; s < 3; s++) {
                    NSPoint point = NSMakePoint(box.origin.x + steps[s] * box.size.width, NSMidY(box));
                    CGFloat fraction = -1;
                    NSUInteger index = [lm characterIndexForPoint:point inTextContainer:tc fractionOfDistanceBetweenInsertionPoints:&fraction];
                    CHECK(index == i, "point %.2f through character %lu gave character %lu", steps[s], (unsigned long)i, (unsigned long)index);
                    CHECK(fraction > steps[s] - 0.15 && fraction < steps[s] + 0.15, "point %.2f through character %lu gave fraction %f",
                          steps[s], (unsigned long)i, (double)fraction);
                    CGFloat glyphFraction = -1;
                    NSUInteger glyph = [lm glyphIndexForPoint:point inTextContainer:tc fractionOfDistanceThroughGlyph:&glyphFraction];
                    CHECK(glyph == index && glyphFraction == fraction, "character %lu / %f differs from glyph %lu / %f", (unsigned long)index,
                          (double)fraction, (unsigned long)glyph, (double)glyphFraction);
                }
            }
            NSRect third = [lm boundingRectForGlyphRange:NSMakeRange(2, 1) inTextContainer:tc];
            NSPoint inThird = NSMakePoint(NSMidX(third), NSMidY(third));
            CHECK([lm characterIndexForPoint:inThird inTextContainer:tc fractionOfDistanceBetweenInsertionPoints:NULL] == 2,
                  "a NULL fraction changed the character");
            NSUInteger left = [lm characterIndexForPoint:NSMakePoint(-20, 5) inTextContainer:tc fractionOfDistanceBetweenInsertionPoints:NULL];
            CHECK(left == 0, "a point left of the line gave character %lu", (unsigned long)left);

            // Points after the last line and after the end of it give the last character, not the character count.
            CGFloat fraction = -1;
            NSUInteger below = [lm characterIndexForPoint:NSMakePoint(30, 90) inTextContainer:tc fractionOfDistanceBetweenInsertionPoints:&fraction];
            CHECK(below == [storage length] - 1 && fraction == 1, "a point below the text gave character %lu of %lu, fraction %f", (unsigned long)below,
                  (unsigned long)[storage length], (double)fraction);
            NSUInteger after = [lm characterIndexForPoint:NSMakePoint(390, 5) inTextContainer:tc fractionOfDistanceBetweenInsertionPoints:&fraction];
            CHECK(after == [storage length] - 1 && fraction == 1, "a point after the end of the line gave character %lu, fraction %f", (unsigned long)after,
                  (double)fraction);

            // Without text there is no character to find.
            NSTextStorage *empty = [[NSTextStorage alloc] initWithString:@""];
            NSLayoutManager *emptyManager = [[NSLayoutManager alloc] init];
            NSTextContainer *emptyContainer = [[NSTextContainer alloc] initWithContainerSize:NSMakeSize(400, 100)];
            [emptyManager addTextContainer:emptyContainer];
            [empty addLayoutManager:emptyManager];
            NSUInteger none = [emptyManager characterIndexForPoint:NSMakePoint(5, 5) inTextContainer:emptyContainer fractionOfDistanceBetweenInsertionPoints:NULL];
            CHECK(none == 0, "a point in an empty text gave character %lu", (unsigned long)none);
            [emptyContainer release];
            [emptyManager release];
            [empty release];
        }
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
