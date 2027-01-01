/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#include <pthread.h>
#import <AppKit/NSATSTypesetter.h>
#import <AppKit/NSTextContainer.h>
#import "NSTypesetter_concrete.h"

@implementation NSATSTypesetter

static NSATSTypesetter *sharedTypesetter = nil;

static void makeSharedTypesetter(void) {
    sharedTypesetter = [NSATSTypesetter new];
}

+ (NSATSTypesetter *) sharedSystemTypesetter {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, makeSharedTypesetter);
    return sharedTypesetter;
}

+ (NSATSTypesetter *) sharedTypesetter {
    return [self sharedSystemTypesetter];
}

- (NSRect) lineFragmentRectForProposedRect: (NSRect) proposedRect
                            remainingRect: (NSRect *) remainingRect
{
    NSRect fragment = NSZeroRect;
    NSTypesetter_concrete *engine = [NSTypesetter_concrete _activeEngineForTypesetter: self];
    [self getLineFragmentRect: &fragment usedRect: NULL remainingRect: remainingRect
       forStartingGlyphAtIndex: [engine _activeGlyphIndex] proposedRect: proposedRect lineSpacing: 0
         paragraphSpacingBefore: 0 paragraphSpacingAfter: 0];
    return fragment;
}

- (void) getLineFragmentRect: (NSRectPointer) lineFragmentRect
                       usedRect: (NSRectPointer) lineFragmentUsedRect
                  remainingRect: (NSRectPointer) remainingRect
        forStartingGlyphAtIndex: (NSUInteger) startingGlyphIndex
                   proposedRect: (NSRect) proposedRect
                    lineSpacing: (CGFloat) lineSpacing
         paragraphSpacingBefore: (CGFloat) paragraphSpacingBefore
          paragraphSpacingAfter: (CGFloat) paragraphSpacingAfter
{
    NSTypesetter_concrete *engine = [NSTypesetter_concrete _activeEngineForTypesetter: self];
    if (engine != nil) {
        [engine _computeLineFragmentRect: lineFragmentRect
                                usedRect: lineFragmentUsedRect
                           remainingRect: remainingRect
                 forStartingGlyphAtIndex: startingGlyphIndex
                            proposedRect: proposedRect
                             lineSpacing: lineSpacing
                  paragraphSpacingBefore: paragraphSpacingBefore
                   paragraphSpacingAfter: paragraphSpacingAfter];
        return;
    }

    NSLayoutManager *lm = [self layoutManager];
    NSUInteger charIndex = (lm != nil && startingGlyphIndex < [lm numberOfGlyphs])
            ? [lm characterIndexForGlyphAtIndex: startingGlyphIndex]
            : startingGlyphIndex;
    NSParagraphStyle *ps = [self currentParagraphStyle];
    NSWritingDirection dir = (ps != nil && [ps baseWritingDirection] == NSWritingDirectionRightToLeft)
            ? NSWritingDirectionRightToLeft
            : NSWritingDirectionLeftToRight;
    [NSTypesetter_concrete _computeLineFragmentRect: lineFragmentRect
                                           usedRect: lineFragmentUsedRect
                                      remainingRect: remainingRect
                                   forTextContainer: [self currentTextContainer]
                                       proposedRect: proposedRect
                                            atIndex: charIndex
                                   writingDirection: dir
                                        lineSpacing: lineSpacing
                             paragraphSpacingBefore: paragraphSpacingBefore
                              paragraphSpacingAfter: paragraphSpacingAfter];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [NSMethodSignature signatureWithObjCTypes: "v@:"];
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    NSLog(@"Stub called: %@ in %@", NSStringFromSelector([anInvocation selector]), [self class]);
}

@end
