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

// TextKit 2 API (public, macOS 12 to 15) that AppKit's older class headers do not declare.

#import <AppKit/NSTextContentManager.h>
#import <AppKit/NSTextLayoutManager.h>
#import <AppKit/NSTextSelection.h>
#import <AppKit/NSTextStorage.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIFoundation/NSTextElement.h>
#import <UIFoundation/NSTextLayoutFragment.h>
#import <UIFoundation/NSTextLineFragment.h>
#import <UIFoundation/NSTextSelectionNavigation.h>

@interface NSTextElement (UIFoundationTree)
@property(readonly, copy) NSArray *childElements;
@property(readonly, assign) NSTextElement *parentElement;
@end

@protocol NSTextElementProvider <NSObject>
- (NSTextRange *) documentRange;
- (id<NSTextLocation>) enumerateTextElementsFromLocation: (id<NSTextLocation>) location
                                                 options: (NSTextContentManagerEnumerationOptions) options
                                              usingBlock: (BOOL (^)(NSTextElement *element)) block;
- (void) replaceContentsInRange: (NSTextRange *) range withTextElements: (NSArray *) textElements;
- (void) synchronizeToBackingStore: (void (^)(NSError *error)) completionHandler;
@optional
- (id<NSTextLocation>) locationFromLocation: (id<NSTextLocation>) location withOffset: (NSInteger) offset;
- (NSInteger) offsetFromLocation: (id<NSTextLocation>) from toLocation: (id<NSTextLocation>) to;
- (NSTextRange *) adjustedRangeFromRange: (NSTextRange *) textRange forEditingTextSelection: (BOOL) forEditing;
@end

@interface NSTextContentManager (UIFoundationEditing) <NSTextElementProvider>
- (instancetype) initWithCoder: (NSCoder *) coder;
- (void) synchronizeTextLayoutManagers: (void (^)(NSError *error)) completionHandler;
- (void) recordEditActionInRange: (NSTextRange *) originalTextRange newTextRange: (NSTextRange *) newTextRange;
@end

@interface NSTextContentStorage (UIFoundationElementStrings)
- (NSAttributedString *) attributedStringForTextElement: (NSTextElement *) textElement;
- (NSTextElement *) textElementForAttributedString: (NSAttributedString *) attributedString;
@end

@interface NSTextLayoutManager (UIFoundationAdditions)
@property BOOL usesFontLeading;
@property BOOL limitsLayoutForSuspiciousContents;
@property BOOL usesHyphenation;
@property BOOL resolvesNaturalAlignmentWithBaseWritingDirection;
@property(retain) NSOperationQueue *layoutQueue;
@property(retain) NSArray *textSelections;
@property(retain) NSTextSelectionNavigation *textSelectionNavigation;
+ (NSDictionary *) linkRenderingAttributes;
- (NSDictionary *) renderingAttributesForLink: (id) link atLocation: (id<NSTextLocation>) location;
- (void) ensureLayoutForBounds: (CGRect) bounds;
- (void) replaceContentsInRange: (NSTextRange *) range withTextElements: (NSArray *) textElements;
- (void) replaceContentsInRange: (NSTextRange *) range withAttributedString: (NSAttributedString *) attributedString;
@end

@interface NSTextLayoutFragment (UIFoundationLineQueries)
- (NSTextLineFragment *) textLineFragmentForVerticalOffset: (CGFloat) verticalOffset
                                        requiresExactMatch: (BOOL) requiresExactMatch;
- (NSTextLineFragment *) textLineFragmentForTextLocation: (id<NSTextLocation>) textLocation
                                      isUpstreamAffinity: (BOOL) isUpstreamAffinity;
@end
