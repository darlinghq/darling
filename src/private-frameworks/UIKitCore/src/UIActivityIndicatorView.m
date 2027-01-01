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
/* A ring of spokes that turns, stepped by a timer. */
#import "UIKitPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import "UIKitNibCoding.h"
#include <math.h>

@implementation UIActivityIndicatorView {
	UIActivityIndicatorViewStyle _style;
	BOOL _staysWhenStopped;
	BOOL _animating;
	UIColor *_color;
	NSTimer *_timer;
	NSUInteger _phase;
}

static CGFloat sideOfStyle(UIActivityIndicatorViewStyle style)
{
	return style == UIActivityIndicatorViewStyleLarge || style == UIActivityIndicatorViewStyleWhiteLarge ? 37 : 20;
}

- (void)_indicatorInit:(UIActivityIndicatorViewStyle)style
{
	_style = style;
	[self setOpaque:NO];
	[self setUserInteractionEnabled:NO];
	[self setContentMode:UIViewContentModeRedraw];
	[self setHidden:YES];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self _indicatorInit:UIActivityIndicatorViewStyleMedium];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _indicatorInit:UIActivityIndicatorViewStyleMedium];
	if (self != nil)
		UINibDecodeActivityIndicatorView(self, coder);
	return self;
}

- (instancetype)initWithActivityIndicatorStyle:(UIActivityIndicatorViewStyle)style
{
	CGFloat side = sideOfStyle(style);
	if ((self = [super initWithFrame:CGRectMake(0, 0, side, side)]))
		[self _indicatorInit:style];
	return self;
}

- (void)dealloc { [_timer invalidate]; }

- (UIActivityIndicatorViewStyle)activityIndicatorViewStyle { return _style; }
- (void)setActivityIndicatorViewStyle:(UIActivityIndicatorViewStyle)style
{
	_style = style;
	[self invalidateIntrinsicContentSize];
	[self setNeedsDisplay];
}
- (BOOL)hidesWhenStopped { return !_staysWhenStopped; }
- (void)setHidesWhenStopped:(BOOL)hides
{
	_staysWhenStopped = !hides;
	if (!_animating)
		[self setHidden:hides];
}
- (UIColor *)color
{
	if (_color != nil)
		return _color;
	return _style == UIActivityIndicatorViewStyleWhite || _style == UIActivityIndicatorViewStyleWhiteLarge
		? [UIColor whiteColor] : [UIColor systemGrayColor];
}
- (void)setColor:(UIColor *)color { _color = color; [self setNeedsDisplay]; }
- (BOOL)isAnimating { return _animating; }

- (CGSize)intrinsicContentSize { return CGSizeMake(sideOfStyle(_style), sideOfStyle(_style)); }
- (CGSize)sizeThatFits:(CGSize)size { return [self intrinsicContentSize]; }

- (void)startAnimating
{
	if (_animating)
		return;
	_animating = YES;
	[self setHidden:NO];
	__weak UIActivityIndicatorView *weakSelf = self;
	_timer = [NSTimer timerWithTimeInterval:1.0 / 12 repeats:YES block:^(NSTimer *timer) {
		UIActivityIndicatorView *indicator = weakSelf;
		if (indicator == nil) {
			[timer invalidate];
			return;
		}
		indicator->_phase++;
		if ([indicator window] != nil)
			[indicator setNeedsDisplay];
	}];
	[[NSRunLoop mainRunLoop] addTimer:_timer forMode:NSRunLoopCommonModes];
}

- (void)stopAnimating
{
	_animating = NO;
	[_timer invalidate];
	_timer = nil;
	if (!_staysWhenStopped)
		[self setHidden:YES];
}

- (void)drawRect:(CGRect)rect
{
	CGRect bounds = [self bounds];
	CGFloat side = sideOfStyle(_style), outer = side / 2, inner = outer * 0.45;
	CGPoint middle = CGPointMake(CGRectGetMidX(bounds), CGRectGetMidY(bounds));
	for (NSUInteger i = 0; i < 8; i++) {
		CGFloat angle = i * M_PI / 4;
		UIBezierPath *spoke = [UIBezierPath bezierPath];
		[spoke moveToPoint:CGPointMake(middle.x + cos(angle) * inner, middle.y + sin(angle) * inner)];
		[spoke addLineToPoint:CGPointMake(middle.x + cos(angle) * (outer - 1), middle.y + sin(angle) * (outer - 1))];
		[spoke setLineWidth:side / 10];
		[spoke setLineCapStyle:kCGLineCapRound];
		[[self color] setStroke];
		[spoke strokeWithBlendMode:kCGBlendModeNormal alpha:0.25 + 0.75 * ((i + 8 - _phase % 8) % 8) / 7.0];
	}
}

@end
