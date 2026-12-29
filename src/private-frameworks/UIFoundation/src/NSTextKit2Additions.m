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

// The TextKit 2 members added after the classes' first implementation, written from the public documentation; default
// values and the link rendering attributes as observed through the public API on macOS 27.3.

#import <AppKit/NSAttributedString.h>
#import <AppKit/NSTextContainer.h>
#import <UIFoundation/NSTextKit2Additions.h>
#import <UIFoundation/NSTextLayoutManagerFragments.h>
#import "NSTextKit2-Private.h"
#import <objc/runtime.h>

@implementation NSTextElement (UIFoundationTree)

// Only list elements form a tree.
- (NSArray *) childElements {
    return [NSArray array];
}

- (NSTextElement *) parentElement {
    return nil;
}

@end

@implementation NSTextContentManager (UIFoundationEditing)

- (instancetype) initWithCoder: (NSCoder *) coder {
    return [self init];
}

// The layout managers follow the content as it changes, so there is nothing left to do.
- (void) synchronizeTextLayoutManagers: (void (^)(NSError *)) completionHandler {
    if (completionHandler != nil)
        completionHandler(nil);
}

- (void) synchronizeToBackingStore: (void (^)(NSError *)) completionHandler {
    if (completionHandler != nil)
        completionHandler(nil);
}

// The base class holds no content; a subclass replaces its own.
- (void) replaceContentsInRange: (NSTextRange *) range withTextElements: (NSArray *) textElements {
}

- (NSTextRange *) adjustedRangeFromRange: (NSTextRange *) textRange forEditingTextSelection: (BOOL) forEditing {
    return nil;
}

// For subclasses whose store is not an NSTextStorage (which reports its own edits): lay out again from the edit on.
- (void) recordEditActionInRange: (NSTextRange *) originalTextRange newTextRange: (NSTextRange *) newTextRange {
    for (NSTextLayoutManager *manager in [self textLayoutManagers])
        [manager invalidateLayoutForRange: originalTextRange];
}

@end

@implementation NSTextContentStorage (UIFoundationElementStrings)

- (NSAttributedString *) attributedStringForTextElement: (NSTextElement *) textElement {
    return [textElement isKindOfClass: [NSTextParagraph class]] ? [(NSTextParagraph *) textElement attributedString] : nil;
}

- (NSTextElement *) textElementForAttributedString: (NSAttributedString *) attributedString {
    NSTextParagraph *paragraph = [[[NSTextParagraph alloc] initWithAttributedString: attributedString] autorelease];
    [paragraph setTextContentManager: self];
    return paragraph;
}

- (void) replaceContentsInRange: (NSTextRange *) range withTextElements: (NSArray *) textElements {
    NSUInteger from = _NSTextOffsetOfLocation([range location]);
    NSUInteger to = _NSTextOffsetOfLocation([range endLocation]);
    if (from == NSNotFound || to == NSNotFound || to > [[[self textStorage] string] length])
        return;
    NSMutableAttributedString *text = [[[NSMutableAttributedString alloc] init] autorelease];
    for (NSTextElement *element in textElements) {
        NSAttributedString *piece = [self attributedStringForTextElement: element];
        if (piece != nil)
            [text appendAttributedString: piece];
    }
    [[self textStorage] replaceCharactersInRange: NSMakeRange(from, to - from) withAttributedString: text];
}

@end

// The properties of the layout manager kept beside it (the class's variables are declared in AppKit's header).
@interface _NSTextLayoutManagerOptions : NSObject {
@public
    BOOL _ignoresFontLeading, _limitsSuspicious, _usesHyphenation, _ignoresBaseDirection;
    NSOperationQueue *_layoutQueue;
    NSArray *_selections;
    NSTextSelectionNavigation *_navigation;
}
@end

@implementation _NSTextLayoutManagerOptions

- (void) dealloc {
    [_layoutQueue release];
    [_selections release];
    [_navigation release];
    [super dealloc];
}

@end

static const char optionsKey;

static _NSTextLayoutManagerOptions *optionsOf(NSTextLayoutManager *manager) {
    _NSTextLayoutManagerOptions *options = objc_getAssociatedObject(manager, &optionsKey);
    if (options == nil) {
        options = [[_NSTextLayoutManagerOptions alloc] init];
        objc_setAssociatedObject(manager, &optionsKey, options, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [options release];
    }
    return options;
}

@implementation NSTextLayoutManager (UIFoundationAdditions)

- (instancetype) initWithCoder: (NSCoder *) coder {
    return [self init];
}

// The container's exclusion paths changed: every line may move.
- (void) _darlingContainerChanged {
    [self invalidateLayoutForRange: [self documentRange]];
}

// Stored only: line heights come from CoreText with the font's leading, and there is no hyphenation.
- (BOOL) usesFontLeading {
    return !optionsOf(self)->_ignoresFontLeading;
}

- (void) setUsesFontLeading: (BOOL) flag {
    optionsOf(self)->_ignoresFontLeading = !flag;
}

- (BOOL) limitsLayoutForSuspiciousContents {
    return optionsOf(self)->_limitsSuspicious;
}

- (void) setLimitsLayoutForSuspiciousContents: (BOOL) flag {
    optionsOf(self)->_limitsSuspicious = flag;
}

- (BOOL) usesHyphenation {
    return optionsOf(self)->_usesHyphenation;
}

- (void) setUsesHyphenation: (BOOL) flag {
    optionsOf(self)->_usesHyphenation = flag;
}

- (BOOL) resolvesNaturalAlignmentWithBaseWritingDirection {
    return !optionsOf(self)->_ignoresBaseDirection;
}

- (void) setResolvesNaturalAlignmentWithBaseWritingDirection: (BOOL) flag {
    optionsOf(self)->_ignoresBaseDirection = !flag;
}

// Stored only: layout happens when it is asked for.
- (NSOperationQueue *) layoutQueue {
    return optionsOf(self)->_layoutQueue;
}

- (void) setLayoutQueue: (NSOperationQueue *) queue {
    [queue retain];
    [optionsOf(self)->_layoutQueue release];
    optionsOf(self)->_layoutQueue = queue;
}

- (NSArray *) textSelections {
    return optionsOf(self)->_selections ?: [NSArray array];
}

- (void) setTextSelections: (NSArray *) selections {
    NSArray *copy = [selections copy];
    [optionsOf(self)->_selections release];
    optionsOf(self)->_selections = copy;
}

- (NSTextSelectionNavigation *) textSelectionNavigation {
    _NSTextLayoutManagerOptions *options = optionsOf(self);
    if (options->_navigation == nil)
        options->_navigation = [[NSTextSelectionNavigation alloc] initWithDataSource: self];
    return options->_navigation;
}

- (void) setTextSelectionNavigation: (NSTextSelectionNavigation *) navigation {
    [navigation retain];
    [optionsOf(self)->_navigation release];
    optionsOf(self)->_navigation = navigation;
}

+ (NSDictionary *) linkRenderingAttributes {
    // NSColor is AppKit's, above this framework: looked up by name.
    Class color = objc_getClass("NSColor");
    NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithObject: [NSNumber numberWithInteger: 1]
                                                                          forKey: NSUnderlineStyleAttributeName];
    if ([color respondsToSelector: @selector(linkColor)])
        [attributes setObject: [color performSelector: @selector(linkColor)] forKey: NSForegroundColorAttributeName];
    return attributes;
}

// The query only: drawing does not apply link attributes yet.
- (NSDictionary *) renderingAttributesForLink: (id) link atLocation: (id<NSTextLocation>) location {
    NSDictionary *defaults = [[self class] linkRenderingAttributes];
    id<NSTextLayoutManagerDelegate> delegate = [self delegate];
    if ([delegate respondsToSelector: @selector(textLayoutManager:renderingAttributesForLink:atLocation:defaultAttributes:)])
        return [delegate textLayoutManager: self renderingAttributesForLink: link atLocation: location
                        defaultAttributes: defaults] ?: defaults;
    return defaults;
}

- (void) ensureLayoutForBounds: (CGRect) bounds {
    [self enumerateTextLayoutFragmentsFromLocation: nil
                                           options: NSTextLayoutFragmentEnumerationOptionsEnsuresLayout
                                        usingBlock: ^BOOL (NSTextLayoutFragment *fragment) {
        return CGRectGetMaxY([fragment layoutFragmentFrame]) < CGRectGetMaxY(bounds);
    }];
}

- (void) replaceContentsInRange: (NSTextRange *) range withTextElements: (NSArray *) textElements {
    NSTextContentManager *manager = [self textContentManager];
    [manager performEditingTransactionUsingBlock: ^{
        [manager replaceContentsInRange: range withTextElements: textElements];
    }];
}

- (void) replaceContentsInRange: (NSTextRange *) range withAttributedString: (NSAttributedString *) attributedString {
    NSTextParagraph *paragraph = [[[NSTextParagraph alloc] initWithAttributedString: attributedString] autorelease];
    [self replaceContentsInRange: range withTextElements: [NSArray arrayWithObject: paragraph]];
}

@end

@implementation NSTextLayoutFragment (UIFoundationLineQueries)

- (instancetype) initWithCoder: (NSCoder *) coder {
    [self release];
    return nil;
}

// The offset is in the fragment's coordinates. Without an exact match, the next line below it, else the last line.
- (NSTextLineFragment *) textLineFragmentForVerticalOffset: (CGFloat) verticalOffset
                                        requiresExactMatch: (BOOL) requiresExactMatch
{
    for (NSTextLineFragment *line in [self textLineFragments]) {
        CGRect bounds = [line typographicBounds];
        if (verticalOffset >= CGRectGetMinY(bounds) && verticalOffset < CGRectGetMaxY(bounds))
            return line;
        if (!requiresExactMatch && verticalOffset < CGRectGetMinY(bounds))
            return line;
    }
    return requiresExactMatch ? nil : [[self textLineFragments] lastObject];
}

- (NSTextLineFragment *) textLineFragmentForTextLocation: (id<NSTextLocation>) textLocation
                                      isUpstreamAffinity: (BOOL) isUpstreamAffinity
{
    NSUInteger offset = _NSTextOffsetOfLocation(textLocation);
    NSUInteger start = _NSTextOffsetOfLocation([[[self textElement] elementRange] location]);
    if (offset == NSNotFound || start == NSNotFound || offset < start)
        return nil;
    offset -= start;
    for (NSTextLineFragment *line in [self textLineFragments]) {
        NSRange range = [line characterRange];
        if (isUpstreamAffinity ? offset > range.location && offset <= NSMaxRange(range)
                               : NSLocationInRange(offset, range))
            return line;
    }
    return nil;
}

@end

@implementation NSTextLineFragment (UIFoundationCoding)

- (instancetype) initWithCoder: (NSCoder *) coder {
    [self release];
    return nil;
}

@end
