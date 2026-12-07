// CFLAGS: -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// NSLayoutManager: -attachmentSizeForGlyphAtIndex: answers the size given by -setAttachmentSize:forGlyphRange:, or
// (-1, -1) when the glyph has none. Laying out an attachment sets its size to the size of its cell, and edits
// before the attachment move the size with it while an edit that removes the attachment drops it.
#import <AppKit/AppKit.h>
#include <stdio.h>

// The method is declared by the AppKit header; this keeps the test building against an SDK that predates it.
@interface NSLayoutManager (AttachmentSizeDeclaration)
- (NSSize)attachmentSizeForGlyphAtIndex:(NSUInteger)glyphIndex;
@end

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

@interface SizedCell : NSTextAttachmentCell
@end
@implementation SizedCell
- (NSSize)cellSize { return NSMakeSize(30, 14); }
@end

static BOOL sizeIs(NSSize size, CGFloat width, CGFloat height) {
    return size.width == width && size.height == height;
}

int main(void) {
    @autoreleasepool {
        NSFont *font = [NSFont fontWithName:@"Helvetica" size:14];
        NSDictionary *attributes = @{NSFontAttributeName: font};
        NSTextAttachment *attachment = [[[NSTextAttachment alloc] init] autorelease];
        [attachment setAttachmentCell:[[[SizedCell alloc] initTextCell:@""] autorelease]];

        NSMutableAttributedString *text = [[[NSMutableAttributedString alloc] initWithString:@"ab" attributes:attributes] autorelease];
        [text appendAttributedString:[NSAttributedString attributedStringWithAttachment:attachment]];
        [text appendAttributedString:[[[NSAttributedString alloc] initWithString:@"cd" attributes:attributes] autorelease]];
        NSTextStorage *storage = [[NSTextStorage alloc] initWithAttributedString:text];
        NSLayoutManager *lm = [[NSLayoutManager alloc] init];
        NSTextContainer *tc = [[NSTextContainer alloc] initWithContainerSize:NSMakeSize(400, 100)];
        [lm addTextContainer:tc];
        [storage addLayoutManager:lm];

        if (![lm respondsToSelector:@selector(attachmentSizeForGlyphAtIndex:)]) {
            failures++;
            printf("FAIL NSLayoutManager does not answer -attachmentSizeForGlyphAtIndex:\n");
        } else {
            NSSize none = [lm attachmentSizeForGlyphAtIndex:0];
            CHECK(sizeIs(none, -1, -1), "a glyph without a size reports %g x %g", none.width, none.height);

            // A size given directly, on a layout manager that has laid nothing out.
            NSTextStorage *other = [[NSTextStorage alloc] initWithString:@"abcd"];
            NSLayoutManager *bare = [[NSLayoutManager alloc] init];
            [other addLayoutManager:bare];
            [bare setAttachmentSize:NSMakeSize(7, 9) forGlyphRange:NSMakeRange(1, 2)];
            NSSize first = [bare attachmentSizeForGlyphAtIndex:1], second = [bare attachmentSizeForGlyphAtIndex:2];
            CHECK(sizeIs(first, 7, 9) && sizeIs(second, 7, 9), "glyphs 1 and 2 report %g x %g and %g x %g", first.width, first.height,
                  second.width, second.height);
            NSSize outside = [bare attachmentSizeForGlyphAtIndex:3];
            CHECK(sizeIs(outside, -1, -1), "glyph 3, outside the range, reports %g x %g", outside.width, outside.height);

            // Text inserted before them moves explicit sizes along without any layout in between.
            [other replaceCharactersInRange:NSMakeRange(0, 0) withString:@"XY"];
            NSSize movedFirst = [bare attachmentSizeForGlyphAtIndex:3], movedSecond = [bare attachmentSizeForGlyphAtIndex:4];
            CHECK(sizeIs(movedFirst, 7, 9) && sizeIs(movedSecond, 7, 9), "after an insertion glyphs 3 and 4 report %g x %g and %g x %g",
                  movedFirst.width, movedFirst.height, movedSecond.width, movedSecond.height);
            NSSize vacated = [bare attachmentSizeForGlyphAtIndex:1];
            CHECK(sizeIs(vacated, -1, -1), "after an insertion glyph 1 reports %g x %g", vacated.width, vacated.height);

            // A range that ends exactly at the last glyph is inside them.
            BOOL raisedAtEnd = NO;
            @try {
                [bare setAttachmentSize:NSMakeSize(2, 2) forGlyphRange:NSMakeRange(NSMaxRange(NSMakeRange(0, [bare numberOfGlyphs])) - 1, 1)];
                [bare setAttachmentSize:NSMakeSize(2, 2) forGlyphRange:NSMakeRange(0, [bare numberOfGlyphs])];
            } @catch (NSException *e) {
                raisedAtEnd = YES;
            }
            CHECK(!raisedAtEnd, "a range ending at the last glyph raised");

            // A range beyond the glyphs raises.
            BOOL raised = NO;
            @try {
                [bare setAttachmentSize:NSMakeSize(1, 1) forGlyphRange:NSMakeRange(5, 5)];
            } @catch (NSException *e) {
                raised = [[e name] isEqual:NSRangeException];
            }
            CHECK(raised, "a range beyond the glyphs did not raise NSRangeException");

            // Another text storage has other glyphs: the sizes are gone.
            NSTextStorage *replacement = [[NSTextStorage alloc] initWithString:@"1234567"];
            [bare replaceTextStorage:replacement];
            NSSize replaced = [bare attachmentSizeForGlyphAtIndex:3];
            CHECK(sizeIs(replaced, -1, -1), "after replacing the text storage glyph 3 reports %g x %g", replaced.width, replaced.height);
            [replacement release];
            [bare release];
            [other release];

            // Layout gives the attachment glyph the size of its cell.
            (void)[lm glyphRangeForTextContainer:tc];
            NSSize laidOut = [lm attachmentSizeForGlyphAtIndex:2];
            CHECK(sizeIs(laidOut, 30, 14), "the laid out attachment reports %g x %g", laidOut.width, laidOut.height);
            NSSize plain = [lm attachmentSizeForGlyphAtIndex:0];
            CHECK(sizeIs(plain, -1, -1), "a laid out text glyph reports %g x %g", plain.width, plain.height);

            // Text inserted before the attachment moves its size along; the old position has none.
            [storage replaceCharactersInRange:NSMakeRange(0, 0) withString:@"XY"];
            (void)[lm glyphRangeForTextContainer:tc];
            NSSize moved = [lm attachmentSizeForGlyphAtIndex:4], old = [lm attachmentSizeForGlyphAtIndex:2];
            CHECK(sizeIs(moved, 30, 14), "after an insertion the attachment at 4 reports %g x %g", moved.width, moved.height);
            CHECK(sizeIs(old, -1, -1), "after an insertion glyph 2 reports %g x %g", old.width, old.height);

            // Removing the attachment drops its size.
            [storage replaceCharactersInRange:NSMakeRange(4, 1) withString:@""];
            (void)[lm glyphRangeForTextContainer:tc];
            for (NSUInteger i = 0; i < [lm numberOfGlyphs]; i++) {
                NSSize s = [lm attachmentSizeForGlyphAtIndex:i];
                CHECK(sizeIs(s, -1, -1), "after removing the attachment glyph %lu reports %g x %g", (unsigned long)i, s.width, s.height);
            }
        }
        [tc release];
        [lm release];
        [storage release];

        // Text that ends in an attachment lays out and gives the last glyph its size.
        NSMutableAttributedString *ending = [[[NSMutableAttributedString alloc] initWithString:@"ab" attributes:attributes] autorelease];
        [ending appendAttributedString:[NSAttributedString attributedStringWithAttachment:attachment]];
        NSTextStorage *endingStorage = [[NSTextStorage alloc] initWithAttributedString:ending];
        NSLayoutManager *endingManager = [[NSLayoutManager alloc] init];
        NSTextContainer *endingContainer = [[NSTextContainer alloc] initWithContainerSize:NSMakeSize(400, 100)];
        [endingManager addTextContainer:endingContainer];
        [endingStorage addLayoutManager:endingManager];
        BOOL raisedInLayout = NO;
        @try {
            (void)[endingManager glyphRangeForTextContainer:endingContainer];
        } @catch (NSException *e) {
            raisedInLayout = YES;
        }
        CHECK(!raisedInLayout, "laying out text that ends in an attachment raised");
        if ([endingManager respondsToSelector:@selector(attachmentSizeForGlyphAtIndex:)]) {
            NSSize last = [endingManager attachmentSizeForGlyphAtIndex:2];
            CHECK(sizeIs(last, 30, 14), "the attachment at the end reports %g x %g", last.width, last.height);
        }
        [endingContainer release];
        [endingManager release];
        [endingStorage release];
    }
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
