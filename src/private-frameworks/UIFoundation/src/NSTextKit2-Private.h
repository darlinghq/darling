/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <AppKit/NSTextContentManager.h>
#import <AppKit/NSTextSelection.h>
#import <AppKit/NSTextLayoutManager.h>
#import <AppKit/NSTextRange.h>
#import <UIFoundation/NSTextElement.h>
#import <UIFoundation/NSTextLayoutFragment.h>
#import <UIFoundation/NSTextViewportLayoutController.h>
#import "NSTextContainer-Private.h"

@class NSTextAttachment, NSTextAttachmentViewProvider, NSView;

// A character offset into an NSTextContentStorage.
@interface _NSTextOffsetLocation : NSObject <NSTextLocation, NSCopying> {
    NSUInteger _offset;
}
+ (instancetype) locationWithOffset: (NSUInteger) offset;
- (NSUInteger) offset;
@end

// The text range of a character range of a content storage.
NSTextRange *_NSTextRangeForCharacterRange(NSRange range);
// The character offset of a location, or NSNotFound when it is not one of ours.
NSUInteger _NSTextOffsetOfLocation(id<NSTextLocation> location);

@interface NSTextContentStorage (UIFoundationPrivate)
// The paragraph that starts at or contains the character offset (a new element each call); nil at the end of the text.
- (NSTextParagraph *) _paragraphElementAtOffset: (NSUInteger) offset;
@end

// The layout of the layout manager's content: one fragment per paragraph element, made in order and kept until an edit or a
// change of the container invalidates them. It is an object of its own, reached with TLM_LAYOUT(manager), rather than
// instance variables in a class extension: UIFoundation is built for i386 too, whose Objective-C ABI does not allow those,
// and the class's own variables are declared in AppKit's header. The layout manager's -dealloc releases the objects.
@interface _NSTextLayoutManagerLayout : NSObject {
@public
    NSMutableArray *_laidOutFragments;
    NSUInteger _laidOutLength;       // characters covered by _laidOutFragments
    CGFloat _laidOutBottom;          // bottom of the last fragment's frame
    CGFloat _laidOutBottomMargin;    // its bottom margin
    NSTextLayoutFragment *_extraLineFragment;
    CGFloat _layoutWidth;            // container width and padding the fragments were laid out for
    CGFloat _layoutPadding;
    NSTextStorage *_observedStorage;
    NSMutableAttributedString *_renderingAttributes; // one character per document character; rendering attributes only
    id _renderingAttributesValidator;
    BOOL _renderingAdjustedForEdit;  // the edit being processed is already applied to _renderingAttributes
    id _viewportLayoutController;
    void *_activeWalks;              // innermost running fragment enumeration (TextLayoutFragmentWalk)
    BOOL _adoptedLayoutManager;      // _layoutManager belongs to a text view
    id _delegate;                    // weak: objc_storeWeak / objc_loadWeak only
    NSMutableArray *_cachedAttachments;         // NSTextAttachment * (pointer identity)
    NSMutableArray *_cachedAttachmentProviders; // parallel NSTextAttachmentViewProvider *
}
@end

// The layout state of a layout manager, made on first use.
_NSTextLayoutManagerLayout *_NSTextLayoutManagerLayoutOf(NSTextLayoutManager *manager);
#define TLM_LAYOUT(manager) (_NSTextLayoutManagerLayoutOf(manager))

// A running fragment enumeration's position in the text, kept in step with edits its block makes.
typedef struct TextLayoutFragmentWalk {
    NSUInteger position;
    struct TextLayoutFragmentWalk *outer;
} TextLayoutFragmentWalk;

@interface NSTextLayoutManager (UIFoundationFragmentsPrivate)
- (void) _shiftWalksForEditAt: (NSUInteger) location editedLength: (NSUInteger) editedLength changeInLength: (NSInteger) delta;
// Drops the laid out fragments from the one that reaches the character offset on (all of them for 0).
- (void) _invalidateFragmentsFromOffset: (NSUInteger) offset;
- (NSTextAttachmentViewProvider *) _cachedAttachmentViewProviderForAttachment: (NSTextAttachment *) attachment
                                                                   parentView: (NSView *) parentView
                                                                     location: (id<NSTextLocation>) location
                                                                textContainer: (NSTextContainer *) textContainer
                                                           excludingProviders: (NSArray *) excludingProviders;
- (void) _pruneCachedAttachmentProvidersInStorage: (NSTextStorage *) storage;
@end

@interface NSTextLayoutFragment (UIFoundationPrivate)
- (void) _setTextLayoutManager: (NSTextLayoutManager *) textLayoutManager;
// Typesets the element for a container of the given width and line fragment padding, and places the fragment's frame at
// (0, originY). The fragment's margins and lines are valid afterwards.
- (void) _layoutForContainerWidth: (CGFloat) width padding: (CGFloat) padding originY: (CGFloat) originY;
@end

@interface NSTextLayoutFragment (UIFoundationPrivate2)
// Moves the fragment's frame to (0, originY) without laying it out again.
- (void) _setOriginY: (CGFloat) originY;
@end

@interface NSTextLayoutManager (UIFoundationFragmentsPrivate2)
- (NSTextContentStorage *) _contentStorage;
- (NSUInteger) _textLength;
@end

@interface NSTextLayoutManager (UIFoundationRenderingPrivate)
// The rendering attributes the characters [from, to) of the document have, as runs: dictionaries and document ranges.
- (void) _enumerateRenderingRunsInRange: (NSRange) range
                             usingBlock: (void (^)(NSRange runRange, NSDictionary *attributes)) block;
- (void) _validateRenderingAttributesForFragment: (NSTextLayoutFragment *) fragment;
- (void) _adjustRenderingAttributesForEditedRange: (NSRange) editedRange changeInLength: (NSInteger) delta;
@end

@interface NSTextLayoutManager (UIFoundationAdoption)
- (void) _adoptLayoutManager: (NSLayoutManager *) layoutManager textContainer: (NSTextContainer *) container;
@end

@interface NSTextLayoutManager (UIFoundationUsagePrivate)
// Lays the fragments out through the end of the range; the whole text for nil.
- (void) _ensureFragmentsForRange: (NSTextRange *) range;
// The union of the lines of the fragments laid out so far, in container coordinates; zero when there are none.
- (NSRect) _usageBoundsOfLaidOutFragments;
@end

@interface NSTextLayoutManager (UIFoundationClientStack)
// The TextKit 1 layout manager this one lays out with.
- (NSLayoutManager *) _textKit1LayoutManager;
@end

@interface NSTextViewportLayoutController (UIFoundationRenderingSurfaceUpdater)
// macOS calls the block from -layoutViewport (probe P38); Darling only stores it. P38 shows that a heap block comes back as
// the same object; copying the block is Darling's choice.
- (void) setRenderingSurfaceUpdater: (void (^)(void)) updater;
- (void (^)(void)) renderingSurfaceUpdater;
@end

// The delegate of NSTextLayoutManager (public API, macOS 12), written from the public documentation. All methods are optional.
@protocol NSTextLayoutManagerDelegate <NSObject>
@optional
// The layout fragment to use for the text element; the layout manager makes the default fragment when this is not implemented.
- (NSTextLayoutFragment *) textLayoutManager: (NSTextLayoutManager *) textLayoutManager
               textLayoutFragmentForLocation: (id<NSTextLocation>) location
                               inTextElement: (NSTextElement *) textElement;
// Not used by Darling's layout yet: the typesetter decides where lines break.
- (BOOL) textLayoutManager: (NSTextLayoutManager *) textLayoutManager
        shouldBreakLineBeforeLocation: (id<NSTextLocation>) location
                          hyphenating: (BOOL) hyphenating;
// Not used by Darling's layout yet: links get the rendering attributes they were given.
- (NSDictionary *) textLayoutManager: (NSTextLayoutManager *) textLayoutManager
        renderingAttributesForLink: (id) link
                        atLocation: (id<NSTextLocation>) location
                 defaultAttributes: (NSDictionary *) renderingAttributes;
@end

@interface NSTextLayoutManager (UIFoundationDelegate)
// Weak, as documented (the runtime's objc_storeWeak, since this is MRR code).
- (id<NSTextLayoutManagerDelegate>) delegate;
- (void) setDelegate: (id<NSTextLayoutManagerDelegate>) delegate;
@end

// The delegates of NSTextContentManager and NSTextContentStorage (public API, macOS 12), written from the public
// documentation. All methods are optional.
@protocol NSTextContentManagerDelegate <NSObject>
@optional
// Not used by Darling yet: elements are made from the text only.
- (NSTextElement *) textContentManager: (NSTextContentManager *) textContentManager
                 textElementAtLocation: (id<NSTextLocation>) location;
// An element it answers NO for is skipped by the content storage's -enumerateTextElementsFromLocation:options:usingBlock:.
// Layout makes a fragment for every paragraph whatever this says (Darling's choice, not probed).
- (BOOL) textContentManager: (NSTextContentManager *) textContentManager
        shouldEnumerateTextElement: (NSTextElement *) textElement
                           options: (NSTextContentManagerEnumerationOptions) options;
@end

@protocol NSTextContentStorageDelegate <NSTextContentManagerDelegate>
@optional
// The paragraph element for the characters in the range, or nil for the default one. The content storage sets the element's
// content manager and range; its text must be the characters of the range.
- (NSTextParagraph *) textContentStorage: (NSTextContentStorage *) textContentStorage
                  textParagraphWithRange: (NSRange) range;
@end

// The delegate lives in an object of its own, since the class's variables are declared in AppKit's header. The box is
// released with the content manager; the weak reference is cleared with it.
@interface _NSTextContentManagerDelegateBox : NSObject {
@public
    id _delegate; // weak: objc_storeWeak / objc_loadWeak only
}
@end

@interface NSTextContentManager (UIFoundationDelegate)
// Weak, as documented (the runtime's objc_storeWeak, since this is MRR code).
- (id<NSTextContentManagerDelegate>) delegate;
- (void) setDelegate: (id<NSTextContentManagerDelegate>) delegate;
@end

@interface NSTextContentStorage (UIFoundationDelegate)
- (id<NSTextContentStorageDelegate>) delegate;
- (void) setDelegate: (id<NSTextContentStorageDelegate>) delegate;
@end

// The data source of text selection navigation (public API, macOS 12), written from the public documentation.
typedef NS_ENUM(NSInteger, NSTextSelectionNavigationWritingDirection) {
    NSTextSelectionNavigationWritingDirectionLeftToRight = 0,
    NSTextSelectionNavigationWritingDirectionRightToLeft = 1,
};

typedef NS_ENUM(NSInteger, NSTextSelectionNavigationLayoutOrientation) {
    NSTextSelectionNavigationLayoutOrientationHorizontal = 0,
    NSTextSelectionNavigationLayoutOrientationVertical = 1,
};

@protocol NSTextSelectionDataSource <NSObject>
- (NSTextRange *) documentRange;
- (void) enumerateSubstringsFromLocation: (id<NSTextLocation>) location
                                 options: (NSStringEnumerationOptions) options
                              usingBlock: (void (^)(NSString *substring, NSTextRange *substringRange,
                                                    NSTextRange *enclosingRange, BOOL *stop)) block;
- (NSTextRange *) textRangeForSelectionGranularity: (NSTextSelectionGranularity) selectionGranularity
                                 enclosingLocation: (id<NSTextLocation>) location;
- (id<NSTextLocation>) locationFromLocation: (id<NSTextLocation>) location withOffset: (NSInteger) offset;
- (NSInteger) offsetFromLocation: (id<NSTextLocation>) from toLocation: (id<NSTextLocation>) to;
- (NSTextSelectionNavigationWritingDirection) baseWritingDirectionAtLocation: (id<NSTextLocation>) location;
- (void) enumerateCaretOffsetsInLineFragmentAtLocation: (id<NSTextLocation>) location
                                            usingBlock: (void (^)(CGFloat caretOffset, id<NSTextLocation> location,
                                                                  BOOL leadingEdge, BOOL *stop)) block;
- (NSTextRange *) lineFragmentRangeForPoint: (CGPoint) point inContainerAtLocation: (id<NSTextLocation>) location;
@optional
- (void) enumerateContainerBoundariesFromLocation: (id<NSTextLocation>) location
                                          reverse: (BOOL) reverse
                                       usingBlock: (void (^)(id<NSTextLocation> boundaryLocation, BOOL *stop)) block;
- (NSTextSelectionNavigationLayoutOrientation) textLayoutOrientationAtLocation: (id<NSTextLocation>) location;
@end

// The layout manager is its own data source (NSTextLayoutManagerSelection.m).
@interface NSTextLayoutManager (UIFoundationSelectionDataSource) <NSTextSelectionDataSource>
@end
