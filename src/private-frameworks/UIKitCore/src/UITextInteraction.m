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

#import "UITextSupport.h"
#import <UIKit/UITextInteraction.h>
#import <UIKit/UITextSelectionDisplayInteraction.h>
#import <QuartzCore/QuartzCore.h>

#pragma mark - UITextInteraction

@implementation UITextInteraction {
	__weak UIView *_view;
	NSArray<UIGestureRecognizer *> *_gestures;
	UITextPosition *_anchor;
}

+ (instancetype)textInteractionForMode:(UITextInteractionMode)mode
{
	UITextInteraction *interaction = [[self alloc] init];
	interaction->_textInteractionMode = mode;
	return interaction;
}

- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view
{
	for (UIGestureRecognizer *gesture in _gestures)
		[[gesture view] removeGestureRecognizer:gesture];
}

- (void)didMoveToView:(UIView *)view
{
	_view = view;
	if (view == nil)
		return;
	UITapGestureRecognizer *single = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(_tap:)];
	UITapGestureRecognizer *twice = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(_doubleTap:)];
	[twice setNumberOfTapsRequired:2];
	UITapGestureRecognizer *thrice = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(_tripleTap:)];
	[thrice setNumberOfTapsRequired:3];
	UIPanGestureRecognizer *drag = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(_drag:)];
	_gestures = @[ single, twice, thrice, drag ];
	for (UIGestureRecognizer *gesture in _gestures)
		[view addGestureRecognizer:gesture];
}

- (NSArray<UIGestureRecognizer *> *)gesturesForFailureRequirements { return _gestures ?: @[]; }

- (UIResponder<UITextInput> *)_input
{
	if (_textInput != nil)
		return _textInput;
	return [_view conformsToProtocol:@protocol(UITextInput)] ? (UIResponder<UITextInput> *)_view : nil;
}

- (CGPoint)_point:(UIGestureRecognizer *)gesture
{
	id input = [self _input];
	return [gesture locationInView:[input isKindOfClass:[UIView class]] ? input : _view];
}

- (BOOL)_beginAt:(CGPoint)point
{
	if ([self _input] == nil)
		return NO;
	if ([_delegate respondsToSelector:@selector(interactionShouldBegin:atPoint:)]
	    && ![_delegate interactionShouldBegin:self atPoint:point])
		return NO;
	if ([_delegate respondsToSelector:@selector(interactionWillBegin:)])
		[_delegate interactionWillBegin:self];
	if (_textInteractionMode == UITextInteractionModeEditable)
		[[self _input] becomeFirstResponder];
	return YES;
}

- (void)_end
{
	if ([_delegate respondsToSelector:@selector(interactionDidEnd:)])
		[_delegate interactionDidEnd:self];
}

- (void)_select:(UITextRange *)range
{
	UIResponder<UITextInput> *input = [self _input];
	if (range == nil)
		return;
	[[input inputDelegate] selectionWillChange:input];
	[input setSelectedTextRange:range];
	[[input inputDelegate] selectionDidChange:input];
}

- (void)_tap:(UITapGestureRecognizer *)gesture
{
	CGPoint point = [self _point:gesture];
	if ([gesture state] != UIGestureRecognizerStateEnded || ![self _beginAt:point])
		return;
	UITextPosition *position = [[self _input] closestPositionToPoint:point];
	if (position != nil)
		[self _select:[[self _input] textRangeFromPosition:position toPosition:position]];
	[self _end];
}

- (void)_selectUnit:(UITextGranularity)granularity with:(UIGestureRecognizer *)gesture
{
	CGPoint point = [self _point:gesture];
	if (![self _beginAt:point])
		return;
	UIResponder<UITextInput> *input = [self _input];
	UITextPosition *position = [input closestPositionToPoint:point];
	if (position != nil) {
		UITextRange *range = [[input tokenizer] rangeEnclosingPosition:position withGranularity:granularity
								   inDirection:UITextStorageDirectionForward]
			?: [[input tokenizer] rangeEnclosingPosition:position withGranularity:granularity
							 inDirection:UITextStorageDirectionBackward];
		[self _select:range];
	}
	[self _end];
}

- (void)_doubleTap:(UIGestureRecognizer *)gesture { [self _selectUnit:UITextGranularityWord with:gesture]; }
- (void)_tripleTap:(UIGestureRecognizer *)gesture { [self _selectUnit:UITextGranularityParagraph with:gesture]; }

- (void)_drag:(UIPanGestureRecognizer *)gesture
{
	UIResponder<UITextInput> *input = [self _input];
	CGPoint point = [self _point:gesture];
	if ([gesture state] == UIGestureRecognizerStateBegan) {
		_anchor = [self _beginAt:point] ? [input closestPositionToPoint:point] : nil;
	} else if ([gesture state] == UIGestureRecognizerStateChanged && _anchor != nil) {
		UITextPosition *here = [input closestPositionToPoint:point];
		if (here != nil)
			[self _select:[input textRangeFromPosition:_anchor toPosition:here]];
	} else if (_anchor != nil) {
		_anchor = nil;
		[self _end];
	}
}

@end

#pragma mark - Cursor and highlight views

/* The blinking insertion point. */
@implementation UIStandardTextCursorView {
	BOOL _blinking;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		[self setUserInteractionEnabled:NO];
		[self setBackgroundColor:[UIColor colorWithRed:0 green:0.48 blue:1 alpha:1]];
		[self setBlinking:YES];
	}
	return self;
}

- (BOOL)isBlinking { return _blinking; }

- (void)setBlinking:(BOOL)blinking
{
	_blinking = blinking;
	[self resetBlinkAnimation];
}

- (void)resetBlinkAnimation
{
	[[self layer] removeAnimationForKey:@"_UITextCursorBlink"];
	if (!_blinking)
		return;
	CAKeyframeAnimation *blink = [CAKeyframeAnimation animationWithKeyPath:@"opacity"];
	[blink setValues:@[ @1, @0 ]];
	[blink setKeyTimes:@[ @0, @0.5, @1 ]];
	[blink setCalculationMode:kCAAnimationDiscrete];
	[blink setDuration:1.06];
	[blink setRepeatCount:HUGE_VALF];
	[[self layer] addAnimation:blink forKey:@"_UITextCursorBlink"];
}

@end

__attribute__((visibility("hidden")))
@interface _UITextSelectionHighlightView : UIView <UITextSelectionHighlightView>
@end

@implementation _UITextSelectionHighlightView {
	NSArray<UITextSelectionRect *> *_rects;
}

- (NSArray<UITextSelectionRect *> *)selectionRects { return _rects ?: @[]; }

- (void)setSelectionRects:(NSArray<UITextSelectionRect *> *)rects
{
	_rects = [rects copy];
	[self setNeedsDisplay];
}

- (void)drawRect:(CGRect)rect
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	CGContextSetRGBFillColor(context, 0, 0.48, 1, 0.3);
	for (UITextSelectionRect *selection in _rects)
		CGContextFillRect(context, [selection rect]);
}

@end

#pragma mark - UITextSelectionDisplayInteraction

@implementation UITextSelectionDisplayInteraction {
	__weak id<UITextInput> _textInput;
	__weak id<UITextSelectionDisplayInteractionDelegate> _delegate;
	__weak UIView *_view;
}

- (instancetype)initWithTextInput:(id<UITextInput>)textInput
			  delegate:(id<UITextSelectionDisplayInteractionDelegate>)delegate
{
	if ((self = [super init])) {
		_textInput = textInput;
		_delegate = delegate;
		_activated = YES;
		_cursorView = [[UIStandardTextCursorView alloc] initWithFrame:CGRectZero];
		_highlightView = [[_UITextSelectionHighlightView alloc] initWithFrame:CGRectZero];
		[_highlightView setOpaque:NO];
		[_highlightView setUserInteractionEnabled:NO];
		_handleViews = @[];
	}
	return self;
}

- (id<UITextInput>)textInput { return _textInput; }
- (id<UITextSelectionDisplayInteractionDelegate>)delegate { return _delegate; }
- (UIView *)view { return _view; }

- (void)willMoveToView:(UIView *)view
{
	[_cursorView removeFromSuperview];
	[_highlightView removeFromSuperview];
}

- (void)didMoveToView:(UIView *)view
{
	_view = view;
	if (view != nil)
		[self layoutManagedSubviews];
}

- (void)setActivated:(BOOL)activated
{
	_activated = activated;
	[self setNeedsSelectionUpdate];
}

- (void)setNeedsSelectionUpdate
{
	[_view setNeedsLayout];
	[self layoutManagedSubviews];
}

- (void)layoutManagedSubviews
{
	UIView *view = _view;
	id<UITextInput> input = _textInput;
	UITextRange *selected = [input selectedTextRange];
	if (view == nil)
		return;
	if (!_activated || selected == nil) {
		[_cursorView setHidden:YES];
		[_highlightView setHidden:YES];
		return;
	}
	UIView *below = nil;
	if ([_delegate respondsToSelector:@selector(selectionContainerViewBelowTextForSelectionDisplayInteraction:)])
		below = [_delegate selectionContainerViewBelowTextForSelectionDisplayInteraction:self];
	UIView *highlightHost = below ?: view;
	if ([_highlightView superview] != highlightHost)
		[highlightHost addSubview:_highlightView];
	if ([_cursorView superview] != view)
		[view addSubview:_cursorView];
	BOOL empty = [selected isEmpty];
	[_cursorView setHidden:!empty];
	[_highlightView setHidden:empty];
	if (empty) {
		[_cursorView setFrame:[input caretRectForPosition:[selected start]]];
	} else {
		[_highlightView setFrame:[highlightHost bounds]];
		[_highlightView setSelectionRects:[input selectionRectsForRange:selected]];
	}
}

@end

#pragma mark - Loupe

/* A Mac has no touch loupe, so no session can begin. */
@implementation UITextLoupeSession
+ (instancetype)beginLoupeSessionAtPoint:(CGPoint)point fromSelectionWidgetView:(UIView *)selectionWidget
				  inView:(UIView *)interactionView
{
	return nil;
}
- (void)moveToPoint:(CGPoint)point withCaretRect:(CGRect)caretRect trackingCaret:(BOOL)tracksCaret {}
- (void)invalidate {}
@end

@implementation UITextCursorDropPositionAnimator

- (instancetype)initWithTextCursorView:(UIView<UITextCursorView> *)cursorView textInput:(UIView<UITextInput> *)textInput
{
	if ((self = [super init])) {
		_cursorView = cursorView;
		_textInput = textInput;
	}
	return self;
}

- (void)setCursorVisible:(BOOL)visible animated:(BOOL)animated { [_cursorView setHidden:!visible]; }

- (void)placeCursorAtPosition:(UITextPosition *)position animated:(BOOL)animated
{
	[_cursorView setFrame:[_textInput caretRectForPosition:position]];
}

- (void)animateAlongsideChanges:(void (^)(void))animations completion:(void (^)(BOOL))completion
{
	animations();
	if (completion != nil)
		completion(YES);
}

@end

@implementation _UITextSelectionRect {
	CGRect _rect;
	BOOL _start, _end;
}

+ (instancetype)rectWithRect:(CGRect)rect start:(BOOL)start end:(BOOL)end
{
	_UITextSelectionRect *result = [[self alloc] init];
	result->_rect = rect;
	result->_start = start;
	result->_end = end;
	return result;
}

- (CGRect)rect { return _rect; }
- (BOOL)containsStart { return _start; }
- (BOOL)containsEnd { return _end; }
- (BOOL)isVertical { return NO; }
- (NSWritingDirection)writingDirection { return NSWritingDirectionNatural; }
- (CGAffineTransform)transform { return CGAffineTransformIdentity; }

@end
