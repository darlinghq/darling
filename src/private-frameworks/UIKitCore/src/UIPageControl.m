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
/* A row of dots; a tap on either side of the current one moves a page. */
#import "UIKitPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import "UIKitNibCoding.h"

static const CGFloat dotDiameter = 8, dotSpacing = 10, controlHeight = 26, margin = 15;

@implementation UIPageControl {
	NSInteger _pages, _current, _shown;
	BOOL _hidesForSingle, _defers;
	UIColor *_pageColor, *_currentColor;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self setOpaque:NO], [self setContentMode:UIViewContentModeRedraw];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self setOpaque:NO], [self setContentMode:UIViewContentModeRedraw];
	if (self != nil)
		UINibDecodePageControl(self, coder);
	return self;
}

- (NSInteger)numberOfPages { return _pages; }
- (void)setNumberOfPages:(NSInteger)pages
{
	_pages = MAX(pages, 0);
	[self setCurrentPage:_current];
	[self invalidateIntrinsicContentSize];
}

- (NSInteger)currentPage { return _current; }
- (void)setCurrentPage:(NSInteger)page
{
	_current = MAX(0, MIN(page, _pages - 1));
	_shown = _current;
	[self setNeedsDisplay];
}

- (BOOL)hidesForSinglePage { return _hidesForSingle; }
- (void)setHidesForSinglePage:(BOOL)hides { _hidesForSingle = hides; [self setNeedsDisplay]; }
- (UIColor *)pageIndicatorTintColor { return _pageColor; }
- (void)setPageIndicatorTintColor:(UIColor *)color { _pageColor = color; [self setNeedsDisplay]; }
- (UIColor *)currentPageIndicatorTintColor { return _currentColor; }
- (void)setCurrentPageIndicatorTintColor:(UIColor *)color { _currentColor = color; [self setNeedsDisplay]; }
- (BOOL)defersCurrentPageDisplay { return _defers; }
- (void)setDefersCurrentPageDisplay:(BOOL)defers { _defers = defers; }
- (void)updateCurrentPageDisplay { _shown = _current; [self setNeedsDisplay]; }

- (CGSize)sizeForNumberOfPages:(NSInteger)count
{
	CGFloat width = count > 0 ? count * dotDiameter + (count - 1) * dotSpacing + 2 * margin : 0;
	return CGSizeMake(width, count > 0 ? controlHeight : 0);
}

- (CGSize)intrinsicContentSize { return [self sizeForNumberOfPages:_pages]; }
- (CGSize)sizeThatFits:(CGSize)size { return [self intrinsicContentSize]; }

- (CGFloat)_firstDotX
{
	CGRect bounds = [self bounds];
	return CGRectGetMidX(bounds) - (_pages * dotDiameter + (_pages - 1) * dotSpacing) / 2;
}

- (void)drawRect:(CGRect)rect
{
	if (_pages <= 0 || (_pages == 1 && _hidesForSingle))
		return;
	CGFloat x = [self _firstDotX], y = CGRectGetMidY([self bounds]) - dotDiameter / 2;
	for (NSInteger i = 0; i < _pages; i++, x += dotDiameter + dotSpacing) {
		UIColor *color = i == _shown ? (_currentColor ?: [UIColor labelColor])
		                             : (_pageColor ?: [UIColor tertiaryLabelColor]);
		[color setFill];
		[[UIBezierPath bezierPathWithOvalInRect:CGRectMake(x, y, dotDiameter, dotDiameter)] fill];
	}
}

- (void)endTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
	if (![self isTouchInside] || _pages < 2)
		return;
	CGFloat currentX = [self _firstDotX] + _current * (dotDiameter + dotSpacing) + dotDiameter / 2;
	NSInteger next = _current + ([touch locationInView:self].x < currentX ? -1 : 1);
	next = MAX(0, MIN(next, _pages - 1));
	if (next == _current)
		return;
	_current = next;
	if (!_defers)
		[self updateCurrentPageDisplay];
	[self sendActionsForControlEvents:UIControlEventValueChanged];
}

@end
