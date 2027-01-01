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
/* A sliding switch: the track is filled with the on colour when on, and a tap
 * toggles it and sends Value Changed. */
#import "UIKitPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import "UIKitNibCoding.h"

/* The sizes a Mac Catalyst process on macOS 27.3 reports.  GUESS: on iOS 26 the same for the frame; with the design before
 * it the frame is 51 x 31 there (https://gist.github.com/scarlac/3c29b40484ae629d1cdf86e721c71c63), which this doesn't do. */
static const CGSize switchSize = { 63, 28 };
static const CGSize switchIntrinsicSize = { 61, 28 };

@implementation UISwitch {
	BOOL _on;
	UIColor *_onTintColor, *_thumbTintColor;
	UIImage *_onImage, *_offImage;
	NSString *_title;
	UISwitchStyle _preferredStyle;
}

static BOOL allowsUnsupportedMacIdiomBehavior;
+ (void)_setAllowsUnsupportedMacIdiomBehavior:(BOOL)allows { allowsUnsupportedMacIdiomBehavior = allows; }
+ (BOOL)_allowsUnsupportedMacIdiomBehavior { return allowsUnsupportedMacIdiomBehavior; }

/* The frame's size is ignored: a switch has one size. */
- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:CGRectMake(frame.origin.x, frame.origin.y, switchSize.width, switchSize.height)])) {
		[self setOpaque:NO];
		[self setContentMode:UIViewContentModeRedraw];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		[self setOpaque:NO];
		[self setBounds:CGRectMake(0, 0, switchSize.width, switchSize.height)];
	}
	if (self != nil)
		UINibDecodeSwitch(self, coder);
	return self;
}

- (CGSize)intrinsicContentSize { return switchIntrinsicSize; }
- (CGSize)sizeThatFits:(CGSize)size { return switchSize; }

- (BOOL)isOn { return _on; }
- (void)setOn:(BOOL)on { [self setOn:on animated:NO]; }
/* A change made in code sends no event. */
- (void)setOn:(BOOL)on animated:(BOOL)animated { _on = on; [self setNeedsDisplay]; }

- (UIColor *)onTintColor { return _onTintColor; }
- (void)setOnTintColor:(UIColor *)color { _onTintColor = color; [self setNeedsDisplay]; }
- (UIColor *)thumbTintColor { return _thumbTintColor; }
- (void)setThumbTintColor:(UIColor *)color { _thumbTintColor = color; [self setNeedsDisplay]; }
- (UIImage *)onImage { return _onImage; }
- (void)setOnImage:(UIImage *)image { _onImage = image; }
- (UIImage *)offImage { return _offImage; }
- (void)setOffImage:(UIImage *)image { _offImage = image; }
- (NSString *)title { return _title; }
- (void)setTitle:(NSString *)title { _title = [title copy]; }
- (UISwitchStyle)preferredStyle { return _preferredStyle; }
- (void)setPreferredStyle:(UISwitchStyle)style { _preferredStyle = style; }
/* Only the sliding switch is drawn. */
- (UISwitchStyle)style { return UISwitchStyleSliding; }

- (void)tintColorDidChange { [super tintColorDidChange]; [self setNeedsDisplay]; }

- (void)drawRect:(CGRect)rect
{
	CGRect bounds = [self bounds];
	CGFloat alpha = [self isEnabled] ? 1 : 0.5;
	UIColor *track = _on ? (_onTintColor ?: [UIColor systemGreenColor]) : [UIColor systemFillColor];
	[track setFill];
	[[UIBezierPath bezierPathWithRoundedRect:bounds cornerRadius:bounds.size.height / 2] fillWithBlendMode:kCGBlendModeNormal alpha:alpha];
	CGFloat diameter = bounds.size.height - 4;
	CGFloat x = _on ? CGRectGetMaxX(bounds) - diameter - 2 : bounds.origin.x + 2;
	[(_thumbTintColor ?: [UIColor whiteColor]) setFill];
	[[UIBezierPath bezierPathWithOvalInRect:CGRectMake(x, bounds.origin.y + 2, diameter, diameter)]
		fillWithBlendMode:kCGBlendModeNormal alpha:alpha];
}

- (void)setEnabled:(BOOL)enabled { [super setEnabled:enabled]; [self setNeedsDisplay]; }

- (void)endTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
	if (![self isTouchInside])
		return;
	[self setOn:!_on animated:YES];
	[self sendActionsForControlEvents:UIControlEventValueChanged];
}

@end
