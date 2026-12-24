/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// TextKit 2 over a multi-paragraph attributed string: layout fragment frames and line counts, text selection navigation,
// list elements and exclusion paths (public API). The navigation and list expectations are what macOS 27.3 printed for
// the same calls.
#import "uifoundation_textkit2.h"
#include <math.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}
static BOOL near(double a, double b) { return fabs(a - b) < 0.05; }

enum { Forward, Backward, Right, Left, Up, Down };
enum { Character, Word, Line, Sentence, Paragraph, Container, Document };

@interface NSTextSelectionNavigation : NSObject
- (instancetype)initWithDataSource:(id)dataSource;
- (NSTextSelection *)destinationSelectionForTextSelection:(NSTextSelection *)selection direction:(NSInteger)direction
    destination:(NSInteger)destination extending:(BOOL)extending confined:(BOOL)confined;
- (NSTextSelection *)textSelectionForSelectionGranularity:(NSTextSelectionGranularity)granularity
    enclosingTextSelection:(NSTextSelection *)selection;
- (NSArray *)deletionRangesForTextSelection:(NSTextSelection *)selection direction:(NSInteger)direction
    destination:(NSInteger)destination allowsDecomposition:(BOOL)allowsDecomposition;
- (NSArray *)textSelectionsInteractingAtPoint:(CGPoint)point inContainerAtLocation:(id<NSTextLocation>)location
    anchors:(NSArray *)anchors modifiers:(NSUInteger)modifiers selecting:(BOOL)selecting bounds:(CGRect)bounds;
@end

@interface NSTextLayoutManager (TestNavigation)
- (NSTextSelectionNavigation *)textSelectionNavigation;
@end

@interface NSTextListElement : NSTextParagraph
+ (instancetype)textListElementWithContents:(NSAttributedString *)contents markerAttributes:(NSDictionary *)attributes
    textList:(NSTextList *)textList childElements:(NSArray *)children;
@property(readonly) NSArray *childElements;
@property(readonly) NSTextListElement *parentElement;
@end

@interface NSTextContainer (TestExclusions)
@property(copy) NSArray *exclusionPaths;
@end

static NSTextContentStorage *storage;

// The TextKit 2 observer of a text storage (macOS 12): -processEditing reports each edit to it.
@interface NSTextStorage (TextStorageObserver)
@property (weak) id textStorageObserver;
@end

@interface EditCounter : NSObject {
@public
    int edits;
}
@end
@implementation EditCounter
- (void)processEditingForTextStorage:(NSTextStorage *)textStorage edited:(NSUInteger)editMask range:(NSRange)newCharRange
    changeInLength:(NSInteger)delta invalidatedRange:(NSRange)invalidatedCharRange
{
    edits++;
}
@end

static void testTextStorageObserver(void)
{
    NSTextStorage *text = [[[NSTextStorage alloc] initWithString:@"abc"] autorelease];
    expect([text textStorageObserver] == nil, "a new text storage has no observer");
    [text replaceCharactersInRange:NSMakeRange(0, 1) withString:@"x"];
    expect([[text string] isEqualToString:@"xbc"], "a text storage without an observer processes an edit");

    EditCounter *counter = [[EditCounter alloc] init];
    // Reading a weak reference autoreleases the object, so the pool ends before the observer is released.
    @autoreleasepool {
        [text setTextStorageObserver:counter];
        expect([text textStorageObserver] == counter, "the observer is kept");
        [text replaceCharactersInRange:NSMakeRange(1, 1) withString:@"y"];
        expect(counter->edits == 1, "the observer is told about the edit");
    }
    [counter release];
    expect([text textStorageObserver] == nil, "the observer is a weak reference");
    [text replaceCharactersInRange:NSMakeRange(2, 1) withString:@"z"];
    expect([[text string] isEqualToString:@"xyz"], "an edit after the observer is gone");
}

static void expectSelection(NSTextSelection *selection, NSUInteger from, NSUInteger length, const char *what)
{
    NSTextRange *range = [[selection textRanges] firstObject];
    NSUInteger start = testOffset(storage, [range location]);
    NSUInteger got = testOffset(storage, [range endLocation]) - start;
    if (selection == nil || start != from || got != length) {
        fprintf(stderr, "FAIL: %s: {%lu,%lu}, expected {%lu,%lu}\n", what, (unsigned long)start, (unsigned long)got,
                (unsigned long)from, (unsigned long)length);
        failures++;
    }
}

static NSTextSelection *caret(NSUInteger offset)
{
    return [[[NSTextSelection alloc] initWithLocation:[testRange(storage, offset, offset) location]
                                             affinity:NSTextSelectionAffinityDownstream] autorelease];
}

int main(void)
{
    @autoreleasepool {
        NSFont *font = [NSFont userFixedPitchFontOfSize:14];
        storage = [[[NSTextContentStorage alloc] init] autorelease];
        [storage setAttributedString:[[[NSAttributedString alloc]
            initWithString:@"Hello world. Next one\nSecond line here\nThird" attributes:@{ NSFontAttributeName: font }] autorelease]];
        NSTextLayoutManager *manager = [[[NSTextLayoutManager alloc] init] autorelease];
        NSTextContainer *container = [[[NSTextContainer alloc] initWithSize:NSMakeSize(500, 0)] autorelease];
        [storage addTextLayoutManager:manager];
        [manager setTextContainer:container];
        [manager ensureLayoutForRange:[storage documentRange]];

        __block NSUInteger fragments = 0, lines = 0;
        __block CGFloat bottom = 0;
        [manager enumerateTextLayoutFragmentsFromLocation:nil options:NSTextLayoutFragmentEnumerationOptionsEnsuresLayout
                                               usingBlock:^BOOL(NSTextLayoutFragment *fragment) {
            CGRect frame = [fragment layoutFragmentFrame];
            expect(near(frame.origin.y, bottom) && frame.size.height > 0, "fragments follow each other");
            bottom = CGRectGetMaxY(frame);
            fragments++;
            lines += [[fragment textLineFragments] count];
            return YES;
        }];
        expect(fragments == 3 && lines == 3, "three paragraphs, one line each");

        NSTextSelectionNavigation *navigation = [manager textSelectionNavigation];
#define MOVE(o, d, t) [navigation destinationSelectionForTextSelection:caret(o) direction:d destination:t extending:NO confined:NO]
        expectSelection(MOVE(0, Forward, Character), 1, 0, "forward a character");
        expectSelection(MOVE(0, Forward, Word), 5, 0, "forward a word");
        expectSelection(MOVE(5, Right, Word), 11, 0, "right a word from between words");
        expectSelection(MOVE(0, Forward, Sentence), 13, 0, "forward a sentence");
        expectSelection(MOVE(0, Forward, Paragraph), 21, 0, "forward a paragraph");
        expectSelection(MOVE(21, Forward, Paragraph), 38, 0, "from a paragraph's end to the next one's");
        expectSelection(MOVE(0, Forward, Line), 21, 0, "forward to the line's end");
        expectSelection(MOVE(22, Backward, Line), 0, 0, "from a line's start to the previous one's");
        expectSelection(MOVE(43, Backward, Paragraph), 39, 0, "back to the paragraph's start");
        expectSelection(MOVE(0, Forward, Document), 44, 0, "to the end");
        expectSelection(MOVE(3, Down, Character), 25, 0, "down keeps the column");
        expectSelection(MOVE(43, Up, Character), 26, 0, "up keeps the column");
        expectSelection(MOVE(3, Up, Character), 0, 0, "up on the first line");
        expectSelection(MOVE(43, Down, Character), 44, 0, "down on the last line");

        NSTextSelection *extended = [navigation destinationSelectionForTextSelection:caret(5) direction:Forward
            destination:Character extending:YES confined:NO];
        expectSelection(extended, 5, 1, "extending forward");
        extended = [navigation destinationSelectionForTextSelection:extended direction:Backward destination:Character
            extending:YES confined:NO];
        expectSelection(extended, 5, 0, "shrinking");
        extended = [navigation destinationSelectionForTextSelection:extended direction:Backward destination:Character
            extending:YES confined:NO];
        expectSelection(extended, 4, 1, "extending backward past the anchor");
        expect([extended affinity] == NSTextSelectionAffinityUpstream, "its start is the moving end");

        expectSelection([navigation textSelectionForSelectionGranularity:NSTextSelectionGranularityWord
            enclosingTextSelection:caret(3)], 0, 5, "the word around a caret");
        expectSelection([navigation textSelectionForSelectionGranularity:NSTextSelectionGranularityParagraph
            enclosingTextSelection:caret(3)], 0, 22, "the paragraph with its separator");

        NSArray *deleted = [navigation deletionRangesForTextSelection:caret(8) direction:Backward destination:Word
            allowsDecomposition:NO];
        NSTextRange *range = [deleted firstObject];
        expect([deleted count] == 1 && testOffset(storage, [range location]) == 6 && testOffset(storage, [range endLocation]) == 8,
               "delete a word backward");

        CGFloat column = [@"m" sizeWithAttributes:@{ NSFontAttributeName: font }].width;
        NSArray *hit = [navigation textSelectionsInteractingAtPoint:CGPointMake(5 + 3.3 * column, bottom / 2)
            inContainerAtLocation:[[storage documentRange] location] anchors:@[] modifiers:0 selecting:NO bounds:CGRectZero];
        expectSelection([hit firstObject], 25, 0, "the caret nearest a point");

        // An exclusion at the left moves the first line right of it.
        NSBezierPath *path = [NSBezierPath bezierPathWithRect:NSMakeRect(0, 0, 50, 5)];
        [container setExclusionPaths:@[ path ]];
        [manager invalidateLayoutForRange:[storage documentRange]];
        NSTextLayoutFragment *first = [manager textLayoutFragmentForPosition:CGPointMake(60, 1)];
        [manager ensureLayoutForRange:[storage documentRange]];
        first = [manager textLayoutFragmentForLocation:[[storage documentRange] location]];
        expect([[[first textLineFragments] firstObject] typographicBounds].origin.x >= 50, "exclusion path");

        NSTextList *list = [[[NSTextList alloc] initWithMarkerFormat:NSTextListMarkerDecimal options:0] autorelease];
        NSTextListElement *child = [NSTextListElement textListElementWithContents:
            [[[NSAttributedString alloc] initWithString:@"child"] autorelease] markerAttributes:nil textList:list childElements:nil];
        NSTextListElement *parent = [NSTextListElement textListElementWithContents:
            [[[NSAttributedString alloc] initWithString:@"parent\n"] autorelease] markerAttributes:nil textList:list
            childElements:@[ child ]];
        expect([child parentElement] == parent && [[parent childElements] count] == 1, "list tree");
        expect([[[child attributedString] string] isEqualToString:@"\t1\tchild"], "marker and contents");
        NSParagraphStyle *style = [[child attributedString] attribute:NSParagraphStyleAttributeName atIndex:0 effectiveRange:NULL];
        expect(near([style headIndent], 72) && [[style textLists] count] == 2, "second level indent");
    }
    @autoreleasepool {
        testTextStorageObserver();
    }
    if (failures == 0)
        printf("PASS\n");
    return failures != 0;
}
