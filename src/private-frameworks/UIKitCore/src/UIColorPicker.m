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
/* UIColorPickerViewController and UIColorWell, over the shared colour panel. */
#import "UIKitPanelPrivate.h"
#import <UIKitMacHelper/UIMHPanels.h>

static void showColorPanel(UIColor *color, BOOL alpha, void (^changed)(UIColor *), void (^closed)(void))
{
	[UIMHPanels showColorPanelWithColor:[color CGColor] showsAlpha:alpha changed:^(CGColorRef picked) {
		changed([UIColor colorWithCGColor:picked]);
	} closed:closed];
}

@interface UIColorPickerViewController () <_UIPanelController>
@end

@implementation UIColorPickerViewController {
	__weak id<UIColorPickerViewControllerDelegate> _delegate;
	UIColor *_selectedColor;
	BOOL _supportsAlpha;
}

- (instancetype)initWithNibName:(NSString *)nibName bundle:(NSBundle *)bundle
{
	if ((self = [super initWithNibName:nibName bundle:bundle])) {
		_supportsAlpha = YES;
		_supportsEyedropper = YES;
		_maximumLinearExposure = 1;
		_selectedColor = [UIColor blackColor];
	}
	return self;
}

- (id<UIColorPickerViewControllerDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UIColorPickerViewControllerDelegate>)delegate { _delegate = delegate; }
- (UIColor *)selectedColor { return _selectedColor; }
- (void)setSelectedColor:(UIColor *)color { _selectedColor = color; }
- (BOOL)supportsAlpha { return _supportsAlpha; }
- (void)setSupportsAlpha:(BOOL)supports { _supportsAlpha = supports; }

- (UIPresentationController *)_builtInPresentationController
{
	return [[_UIPanelPresentationController alloc] _initWithPanelController:self];
}

- (void)_runPanel
{
	showColorPanel(_selectedColor, _supportsAlpha, ^(UIColor *color) {
		self->_selectedColor = color;
		id<UIColorPickerViewControllerDelegate> delegate = self->_delegate;
		if ([delegate respondsToSelector:@selector(colorPickerViewController:didSelectColor:continuously:)])
			[delegate colorPickerViewController:self didSelectColor:color continuously:NO];
		else if ([delegate respondsToSelector:@selector(colorPickerViewControllerDidSelectColor:)])
			[delegate colorPickerViewControllerDidSelectColor:self];
	}, ^{
		id<UIColorPickerViewControllerDelegate> delegate = self->_delegate;
		_UIKitDismissPanelController(self, ^{
			if ([delegate respondsToSelector:@selector(colorPickerViewControllerDidFinish:)])
				[delegate colorPickerViewControllerDidFinish:self];
		});
	});
}

- (void)_cancelPanel
{
	[UIMHPanels closeColorPanel];
}

@end

/* A well showing the selected colour; clicking it opens the colour panel. */
@implementation UIColorWell {
	NSString *_title;
	UIColor *_selectedColor;
	BOOL _supportsAlpha;
	CALayer *_swatch;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		_supportsAlpha = YES;
		_supportsEyedropper = YES;
		_maximumLinearExposure = 1;
		_swatch = [CALayer layer];
		[[self layer] addSublayer:_swatch];
		[self addTarget:self action:@selector(_openPanel) forControlEvents:UIControlEventTouchUpInside];
	}
	return self;
}

- (CGSize)intrinsicContentSize { return CGSizeMake(28, 28); }
- (CGSize)sizeThatFits:(CGSize)size { return [self intrinsicContentSize]; }

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGRect bounds = [self bounds];
	CGFloat side = MIN(bounds.size.width, bounds.size.height);
	[_swatch setFrame:CGRectMake((bounds.size.width - side) / 2, (bounds.size.height - side) / 2, side, side)];
	[_swatch setCornerRadius:side / 2];
	[_swatch setBorderWidth:2];
	[_swatch setBorderColor:[[UIColor grayColor] CGColor]];
}

- (NSString *)title { return _title; }
- (void)setTitle:(NSString *)title { _title = [title copy]; }
- (BOOL)supportsAlpha { return _supportsAlpha; }
- (void)setSupportsAlpha:(BOOL)supports { _supportsAlpha = supports; }
- (UIColor *)selectedColor { return _selectedColor; }

- (void)setSelectedColor:(UIColor *)color
{
	_selectedColor = color;
	[_swatch setBackgroundColor:[color CGColor]];
	[self setNeedsLayout];
}

- (void)_openPanel
{
	__weak UIColorWell *weakSelf = self;
	showColorPanel(_selectedColor ?: [UIColor blackColor], _supportsAlpha, ^(UIColor *color) {
		[weakSelf setSelectedColor:color];
		[weakSelf sendActionsForControlEvents:UIControlEventValueChanged];
	}, ^{});
}

@end
