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
#import "UIKitPrivate.h"
#import <UIKit/UITextInput.h>
#import <AppKit/NSLayoutManager.h>
#import <AppKit/NSTextContainer.h>
#import <AppKit/NSTextStorage.h>
#import <AppKit/NSParagraphStyle.h>

NS_ASSUME_NONNULL_BEGIN

__attribute__((visibility("hidden")))
@interface _UITextPosition : UITextPosition
@property (nonatomic, readonly) NSUInteger index;
+ (instancetype)positionWithIndex:(NSUInteger)index;
@end

__attribute__((visibility("hidden")))
@interface _UITextRange : UITextRange
@property (nonatomic, readonly) NSRange range;
+ (instancetype)rangeWithRange:(NSRange)range;
@end

/* What the editor asks and tells the view that owns it. */
@protocol _UITextEditorHost <NSObject>
/* Font, colour and paragraph style for text that carries none. */
- (NSDictionary *)_defaultTextAttributes;
- (BOOL)_shouldChangeTextInRange:(NSRange)range replacement:(NSString *)text;
- (void)_textDidChangeByUser;
- (void)_selectionDidChange;
- (void)_insertNewline;
- (BOOL)_isSecureText;
/* Width lines wrap at; a huge width keeps one line. */
- (CGFloat)_layoutWidth;
/* Where the laid out text's origin is, in the view's coordinates. */
- (CGPoint)_textOrigin;
@optional
/* Attributes for text typed next, instead of those of the text before it. */
- (nullable NSDictionary *)_typingAttributesOverride;
/* Adds attributes to the copy that is laid out, not to the text itself. */
- (void)_decorateShownText:(NSMutableAttributedString *)shown;
/* Backgrounds drawn under the text: dictionaries of "range" and "color". */
- (NSArray<NSDictionary *> *)_textHighlights;
/* The text storage was changed by someone other than the editor. */
- (void)_textStorageDidChangeExternally;
@end

/* The text, selection and layout shared by UITextField and UITextView.  Layout
 * is UIFoundation's text system, as on iOS and macOS. */
__attribute__((visibility("hidden")))
@interface _UITextEditor : NSObject
- (instancetype)initWithHost:(id<_UITextEditorHost>)host;
/* Adopts a caller's text system when the container has one. */
- (instancetype)initWithHost:(id<_UITextEditorHost>)host textContainer:(nullable NSTextContainer *)container;
/* Fills the text storage with the current text. */
- (void)ensureLayout;
@property (nonatomic, copy) NSAttributedString *attributedText;
@property (nonatomic, readonly) NSString *string;
@property (nonatomic) NSRange selectedRange;
/* location is NSNotFound when there is no marked text. */
@property (nonatomic, readonly) NSRange markedRange;
@property (nonatomic, readonly) NSTextStorage *textStorage;
@property (nonatomic, readonly) NSLayoutManager *layoutManager;
@property (nonatomic, readonly) NSTextContainer *textContainer;
- (void)invalidateLayout;
- (void)insertText:(NSString *)text;
- (void)deleteBackward;
- (void)replaceRange:(NSRange)range withString:(NSString *)text;
- (void)setMarkedText:(nullable NSString *)text selectedRange:(NSRange)selected;
- (void)unmarkText;
- (void)performCommand:(NSString *)command;
/* Ends the undo step that typing was growing. */
- (void)endUndoCoalescing;
- (void)selectAtIndex:(NSUInteger)index clicks:(NSUInteger)clicks extend:(BOOL)extend;
- (CGSize)usedSize;
- (CGRect)caretRectForIndex:(NSUInteger)index;
- (NSArray<NSValue *> *)rectsForRange:(NSRange)range;
- (NSUInteger)indexForPoint:(CGPoint)point;
/* Draws highlights and text, and the selection when caret is YES.  The
 * insertion point is the host's cursor view. */
- (void)drawWithCaret:(BOOL)caret;
/* The text's own attributes at index, for typing and toggling. */
- (NSDictionary *)attributesAtIndex:(NSUInteger)index;
/* Changes one attribute over range as a user edit. */
- (void)addAttribute:(NSAttributedStringKey)key value:(nullable id)value range:(NSRange)range;
@end

NS_ASSUME_NONNULL_END
