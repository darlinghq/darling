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
@end

/* The text, selection and layout shared by UITextField and UITextView.  Layout
 * is UIFoundation's text system, as on iOS and macOS. */
__attribute__((visibility("hidden")))
@interface _UITextEditor : NSObject
- (instancetype)initWithHost:(id<_UITextEditorHost>)host;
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
- (CGSize)usedSize;
- (CGRect)caretRectForIndex:(NSUInteger)index;
- (NSArray<NSValue *> *)rectsForRange:(NSRange)range;
- (NSUInteger)indexForPoint:(CGPoint)point;
/* Draws selection, text and, when caret is YES, the insertion point. */
- (void)drawWithCaret:(BOOL)caret;
@end

NS_ASSUME_NONNULL_END
