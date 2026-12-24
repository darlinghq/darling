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
#import <UIKit/UIVisualExtras.h>
#import <UIKit/UITraits.h>

@implementation UIVibrancyEffect (UIKitCoreStyle)
/* The style does not change what is drawn. */
+ (UIVibrancyEffect *)effectForBlurEffect:(UIBlurEffect *)blurEffect style:(UIVibrancyEffectStyle)style
{
	return [self effectForBlurEffect:blurEffect];
}
@end

@implementation UIBackgroundExtensionView

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		_automaticallyPlacesContentView = YES;
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		_automaticallyPlacesContentView = YES;
	return self;
}

- (void)setContentView:(UIView *)view
{
	if (view == _contentView)
		return;
	[_contentView removeFromSuperview];
	_contentView = view;
	if (view != nil)
		[self addSubview:view];
	[self setNeedsLayout];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	if (_automaticallyPlacesContentView)
		[_contentView setFrame:[self bounds]];
}

@end

