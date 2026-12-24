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
#import <UIKit/UISearchBar.h>
#import <UIKit/UIButton.h>
#import "UIKitNibCoding.h"

/* The magnifying glass at the left of a search field. */
__attribute__((visibility("hidden")))
@interface _UISearchGlassView : UIView
@end

@implementation _UISearchGlassView

- (void)drawRect:(CGRect)rect
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	CGContextSetRGBStrokeColor(context, 0.55, 0.55, 0.55, 1);
	CGContextSetLineWidth(context, 1.5);
	CGContextStrokeEllipseInRect(context, CGRectMake(3, 3, 9, 9));
	CGContextMoveToPoint(context, 11, 11);
	CGContextAddLineToPoint(context, 15, 15);
	CGContextStrokePath(context);
}

@end

@implementation UISearchTextField

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		[self setBorderStyle:UITextBorderStyleRoundedRect];
		_UISearchGlassView *glass = [[_UISearchGlassView alloc] initWithFrame:CGRectMake(0, 0, 18, 18)];
		[glass setOpaque:NO];
		[glass setUserInteractionEnabled:NO];
		[self setLeftView:glass];
		[self setLeftViewMode:UITextFieldViewModeAlways];
		[self setClearButtonMode:UITextFieldViewModeAlways];
		[self setReturnKeyType:UIReturnKeySearch];
		[self setAutocapitalizationType:UITextAutocapitalizationTypeNone];
	}
	return self;
}

- (CGRect)leftViewRectForBounds:(CGRect)bounds
{
	CGRect rect = [super leftViewRectForBounds:bounds];
	rect.origin.x += 6;
	return rect;
}

@end

@interface UISearchBar () <UITextFieldDelegate>
@end

@implementation UISearchBar {
	UISearchTextField *_field;
	UIButton *_cancel;
	BOOL _showsCancelButton;
}

- (void)_searchBarInit
{
	_field = [[UISearchTextField alloc] initWithFrame:CGRectZero];
	[_field setDelegate:self];
	[_field addTarget:self action:@selector(_fieldChanged) forControlEvents:UIControlEventEditingChanged];
	[self addSubview:_field];
	[self setOpaque:NO];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self _searchBarInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _searchBarInit];
	if (self != nil)
		UINibDecodeSearchBar(self, coder);
	return self;
}

- (CGSize)intrinsicContentSize { return CGSizeMake(UIViewNoIntrinsicMetric, 54); }
- (CGSize)sizeThatFits:(CGSize)size { return CGSizeMake(size.width, 54); }

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGSize size = [self bounds].size;
	CGFloat cancel = _showsCancelButton ? 68 : 0;
	[_field setFrame:CGRectMake(8, floor((size.height - 34) / 2), MAX(0, size.width - 16 - cancel), 34)];
	[_cancel setFrame:CGRectMake(size.width - cancel - 4, floor((size.height - 34) / 2), cancel, 34)];
}

- (UISearchTextField *)searchTextField { return _field; }
- (NSString *)text { return [_field text]; }
- (void)setText:(NSString *)text { [_field setText:text]; }
- (NSString *)placeholder { return [_field placeholder]; }
- (void)setPlaceholder:(NSString *)placeholder { [_field setPlaceholder:placeholder]; }
- (BOOL)showsCancelButton { return _showsCancelButton; }

- (void)setShowsCancelButton:(BOOL)shows { [self setShowsCancelButton:shows animated:NO]; }

- (void)setShowsCancelButton:(BOOL)shows animated:(BOOL)animated
{
	_showsCancelButton = shows;
	if (shows && _cancel == nil) {
		_cancel = [UIButton buttonWithType:UIButtonTypeSystem];
		[_cancel setTitle:@"Cancel" forState:UIControlStateNormal];
		[_cancel addTarget:self action:@selector(_cancelled) forControlEvents:UIControlEventTouchUpInside];
		[self addSubview:_cancel];
	}
	[_cancel setHidden:!shows];
	[self setNeedsLayout];
}

- (BOOL)canBecomeFirstResponder { return [_field isEnabled]; }
- (BOOL)becomeFirstResponder { return [_field becomeFirstResponder]; }
- (BOOL)resignFirstResponder { return [_field resignFirstResponder]; }
- (BOOL)isFirstResponder { return [_field isFirstResponder]; }

- (void)_cancelled
{
	if ([_delegate respondsToSelector:@selector(searchBarCancelButtonClicked:)])
		[_delegate searchBarCancelButtonClicked:self];
}

- (void)_fieldChanged
{
	if ([_delegate respondsToSelector:@selector(searchBar:textDidChange:)])
		[_delegate searchBar:self textDidChange:[_field text]];
}

#pragma mark - UITextInputTraits, those of the search field

- (UITextAutocapitalizationType)autocapitalizationType { return [_field autocapitalizationType]; }
- (void)setAutocapitalizationType:(UITextAutocapitalizationType)value { [_field setAutocapitalizationType:value]; }
- (UITextAutocorrectionType)autocorrectionType { return [_field autocorrectionType]; }
- (void)setAutocorrectionType:(UITextAutocorrectionType)value { [_field setAutocorrectionType:value]; }
- (UIKeyboardType)keyboardType { return [_field keyboardType]; }
- (void)setKeyboardType:(UIKeyboardType)value { [_field setKeyboardType:value]; }
- (UIReturnKeyType)returnKeyType { return [_field returnKeyType]; }
- (void)setReturnKeyType:(UIReturnKeyType)value { [_field setReturnKeyType:value]; }

#pragma mark - UITextFieldDelegate

- (BOOL)textFieldShouldBeginEditing:(UITextField *)textField
{
	if ([_delegate respondsToSelector:@selector(searchBarShouldBeginEditing:)])
		return [_delegate searchBarShouldBeginEditing:self];
	return YES;
}

- (void)textFieldDidBeginEditing:(UITextField *)textField
{
	if ([_delegate respondsToSelector:@selector(searchBarTextDidBeginEditing:)])
		[_delegate searchBarTextDidBeginEditing:self];
}

- (BOOL)textFieldShouldEndEditing:(UITextField *)textField
{
	if ([_delegate respondsToSelector:@selector(searchBarShouldEndEditing:)])
		return [_delegate searchBarShouldEndEditing:self];
	return YES;
}

- (void)textFieldDidEndEditing:(UITextField *)textField
{
	if ([_delegate respondsToSelector:@selector(searchBarTextDidEndEditing:)])
		[_delegate searchBarTextDidEndEditing:self];
}

- (BOOL)textField:(UITextField *)textField shouldChangeCharactersInRange:(NSRange)range replacementString:(NSString *)string
{
	if ([_delegate respondsToSelector:@selector(searchBar:shouldChangeTextInRange:replacementText:)])
		return [_delegate searchBar:self shouldChangeTextInRange:range replacementText:string];
	return YES;
}

- (BOOL)textFieldShouldClear:(UITextField *)textField { return YES; }

- (BOOL)textFieldShouldReturn:(UITextField *)textField
{
	if ([_delegate respondsToSelector:@selector(searchBarSearchButtonClicked:)])
		[_delegate searchBarSearchButtonClicked:self];
	return YES;
}

@end
