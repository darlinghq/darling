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
/* A row of segments, each a label or an image view over a shared background;
 * a tap selects a segment and sends Value Changed. */
#import "UIKitPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import <AppKit/NSAttributedString.h>
#import <objc/runtime.h>

/* The attribute keys are the ones AppKit and UIKit share. */
#import "UIKitNibCoding.h"

@interface DarlingUISegment : NSObject {
	@public
	UILabel *label;
	UIImageView *imageView;
	CGFloat width;
	BOOL disabled;
}
@end
@implementation DarlingUISegment
@end

@implementation UISegmentedControl {
	NSMutableArray<DarlingUISegment *> *_segments;
	NSInteger _selected;
	BOOL _momentary, _apportions;
	UIColor *_selectedColor;
	NSMutableDictionary *_textAttributes;
}

- (void)_segmentedInit
{
	_segments = [NSMutableArray array];
	_selected = UISegmentedControlNoSegment;
	[self setOpaque:NO];
	[self setContentMode:UIViewContentModeRedraw];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self _segmentedInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _segmentedInit];
	if (self != nil)
		UINibDecodeSegmentedControl(self, coder);
	return self;
}

- (instancetype)initWithItems:(NSArray *)items
{
	if ((self = [super initWithFrame:CGRectZero])) {
		[self _segmentedInit];
		for (id item in items) {
			if ([item isKindOfClass:[UIImage class]])
				[self insertSegmentWithImage:item atIndex:[_segments count] animated:NO];
			else
				[self insertSegmentWithTitle:item atIndex:[_segments count] animated:NO];
		}
		[self sizeToFit];
	}
	return self;
}

- (NSUInteger)numberOfSegments { return [_segments count]; }

- (void)_insert:(DarlingUISegment *)segment atIndex:(NSUInteger)index
{
	index = MIN(index, [_segments count]);
	[_segments insertObject:segment atIndex:index];
	if (_selected != UISegmentedControlNoSegment && (NSInteger)index <= _selected)
		_selected++;
	[self _changed];
}

- (DarlingUISegment *)_segmentWithTitle:(NSString *)title image:(UIImage *)image
{
	DarlingUISegment *segment = [[DarlingUISegment alloc] init];
	[self _setTitle:title image:image ofSegment:segment];
	return segment;
}

- (void)_setTitle:(NSString *)title image:(UIImage *)image ofSegment:(DarlingUISegment *)segment
{
	[segment->label removeFromSuperview];
	[segment->imageView removeFromSuperview];
	segment->label = nil;
	segment->imageView = nil;
	if (image != nil) {
		segment->imageView = [[UIImageView alloc] initWithImage:image];
		[segment->imageView setContentMode:UIViewContentModeScaleAspectFit];
		[self addSubview:segment->imageView];
	} else {
		segment->label = [[UILabel alloc] initWithFrame:CGRectZero];
		[segment->label setText:title];
		[segment->label setTextAlignment:NSTextAlignmentCenter];
		[segment->label setFont:[UIFont systemFontOfSize:13]];
		[segment->label setTextColor:[UIColor labelColor]];
		[self addSubview:segment->label];
	}
}

- (void)_changed
{
	[self invalidateIntrinsicContentSize];
	[self setNeedsLayout];
	[self setNeedsDisplay];
}

- (void)insertSegmentWithTitle:(NSString *)title atIndex:(NSUInteger)index animated:(BOOL)animated
{
	[self _insert:[self _segmentWithTitle:title image:nil] atIndex:index];
}

- (void)insertSegmentWithImage:(UIImage *)image atIndex:(NSUInteger)index animated:(BOOL)animated
{
	[self _insert:[self _segmentWithTitle:nil image:image] atIndex:index];
}

/* An index past the end stands for the last segment, as for the other
 * segment methods. */
- (DarlingUISegment *)_segmentAt:(NSUInteger)index
{
	if ([_segments count] == 0)
		return nil;
	return _segments[MIN(index, [_segments count] - 1)];
}

- (void)removeSegmentAtIndex:(NSUInteger)index animated:(BOOL)animated
{
	DarlingUISegment *segment = [self _segmentAt:index];
	if (segment == nil)
		return;
	index = [_segments indexOfObjectIdenticalTo:segment];
	[self _setTitle:nil image:nil ofSegment:segment];
	[segment->label removeFromSuperview];
	[_segments removeObjectAtIndex:index];
	if (_selected == (NSInteger)index)
		_selected = UISegmentedControlNoSegment;
	else if (_selected > (NSInteger)index)
		_selected--;
	[self _changed];
}

- (void)removeAllSegments
{
	while ([_segments count] > 0)
		[self removeSegmentAtIndex:[_segments count] - 1 animated:NO];
}

- (void)setTitle:(NSString *)title forSegmentAtIndex:(NSUInteger)index
{
	DarlingUISegment *segment = [self _segmentAt:index];
	if (segment != nil)
		[self _setTitle:title image:nil ofSegment:segment];
	[self _changed];
}
- (NSString *)titleForSegmentAtIndex:(NSUInteger)index { return [[self _segmentAt:index]->label text]; }
- (void)setImage:(UIImage *)image forSegmentAtIndex:(NSUInteger)index
{
	DarlingUISegment *segment = [self _segmentAt:index];
	if (segment != nil)
		[self _setTitle:nil image:image ofSegment:segment];
	[self _changed];
}
- (UIImage *)imageForSegmentAtIndex:(NSUInteger)index
{
	DarlingUISegment *segment = [self _segmentAt:index];
	return segment != nil ? [segment->imageView image] : nil;
}
- (void)setWidth:(CGFloat)width forSegmentAtIndex:(NSUInteger)index
{
	DarlingUISegment *segment = [self _segmentAt:index];
	if (segment != nil)
		segment->width = width;
	[self _changed];
}
- (CGFloat)widthForSegmentAtIndex:(NSUInteger)index
{
	DarlingUISegment *segment = [self _segmentAt:index];
	return segment != nil ? segment->width : 0;
}
- (void)setEnabled:(BOOL)enabled forSegmentAtIndex:(NSUInteger)index
{
	DarlingUISegment *segment = [self _segmentAt:index];
	if (segment == nil)
		return;
	segment->disabled = !enabled;
	[segment->label setEnabled:enabled];
	[segment->imageView setAlpha:enabled ? 1 : 0.4];
}
- (BOOL)isEnabledForSegmentAtIndex:(NSUInteger)index
{
	DarlingUISegment *segment = [self _segmentAt:index];
	return segment != nil && !segment->disabled;
}

- (void)setTitleTextAttributes:(NSDictionary *)attributes forState:(UIControlState)state
{
	if (_textAttributes == nil)
		_textAttributes = [NSMutableDictionary dictionary];
	if (attributes != nil)
		_textAttributes[@(state)] = [attributes copy];
	else
		[_textAttributes removeObjectForKey:@(state)];
	[self setNeedsLayout];
}
- (NSDictionary *)titleTextAttributesForState:(UIControlState)state { return _textAttributes[@(state)]; }

- (NSInteger)selectedSegmentIndex { return _selected; }
- (void)setSelectedSegmentIndex:(NSInteger)index
{
	_selected = index >= 0 && index < (NSInteger)[_segments count] ? index : UISegmentedControlNoSegment;
	[self setNeedsLayout];
	[self setNeedsDisplay];
}
- (BOOL)isMomentary { return _momentary; }
- (void)setMomentary:(BOOL)momentary { _momentary = momentary; [self setNeedsDisplay]; }
- (BOOL)apportionsSegmentWidthsByContent { return _apportions; }
- (void)setApportionsSegmentWidthsByContent:(BOOL)value { _apportions = value; [self _changed]; }
- (UIColor *)selectedSegmentTintColor { return _selectedColor; }
- (void)setSelectedSegmentTintColor:(UIColor *)color { _selectedColor = color; [self setNeedsDisplay]; }

- (CGFloat)_contentWidthOfSegment:(DarlingUISegment *)segment
{
	UIView *content = segment->label != nil ? (UIView *)segment->label : (UIView *)segment->imageView;
	return ceil(MAX([content intrinsicContentSize].width, 0)) + 24;
}

/* Fixed widths are taken as given; the rest of the width is shared equally,
 * or in proportion to the content. */
- (NSArray<NSValue *> *)_segmentFrames
{
	CGRect bounds = [self bounds];
	CGFloat remaining = bounds.size.width, total = 0;
	for (DarlingUISegment *segment in _segments) {
		if (segment->width > 0)
			remaining -= segment->width;
		else
			total += _apportions ? [self _contentWidthOfSegment:segment] : 1;
	}
	NSMutableArray *frames = [NSMutableArray array];
	CGFloat x = bounds.origin.x;
	for (DarlingUISegment *segment in _segments) {
		CGFloat width = segment->width;
		if (width <= 0)
			width = MAX(0, remaining) * (_apportions ? [self _contentWidthOfSegment:segment] : 1) / total;
		[frames addObject:[NSValue valueWithRect:NSRectFromCGRect(CGRectMake(x, bounds.origin.y, width, bounds.size.height))]];
		x += width;
	}
	return frames;
}

- (CGSize)intrinsicContentSize
{
	CGFloat widest = 0, fixed = 0, sum = 0;
	NSUInteger shared = 0;
	for (DarlingUISegment *segment in _segments) {
		if (segment->width > 0) {
			fixed += segment->width;
			continue;
		}
		CGFloat width = [self _contentWidthOfSegment:segment];
		widest = MAX(widest, width);
		sum += width;
		shared++;
	}
	return CGSizeMake(fixed + (_apportions ? sum : widest * shared), 31);
}

- (CGSize)sizeThatFits:(CGSize)size { return CGSizeMake([self intrinsicContentSize].width, 32); }

- (void)layoutSubviews
{
	[super layoutSubviews];
	NSArray<NSValue *> *frames = [self _segmentFrames];
	[_segments enumerateObjectsUsingBlock:^(DarlingUISegment *segment, NSUInteger i, BOOL *stop) {
		CGRect frame = NSRectToCGRect([frames[i] rectValue]);
		[segment->label setFrame:frame];
		[segment->imageView setFrame:CGRectInset(frame, 4, 4)];
		NSDictionary *attributes = [self titleTextAttributesForState:(NSInteger)i == self->_selected ? UIControlStateSelected : UIControlStateNormal];
		[segment->label setTextColor:attributes[NSForegroundColorAttributeName] ?: [UIColor labelColor]];
		[segment->label setFont:attributes[NSFontAttributeName] ?: [UIFont systemFontOfSize:13]];
	}];
}

- (void)drawRect:(CGRect)rect
{
	[[UIColor tertiarySystemFillColor] setFill];
	[[UIBezierPath bezierPathWithRoundedRect:[self bounds] cornerRadius:8] fill];
	if (_momentary || _selected == UISegmentedControlNoSegment)
		return;
	CGRect frame = NSRectToCGRect([[self _segmentFrames][_selected] rectValue]);
	UIColor *fill = _selectedColor;
	if (fill == nil)
		fill = [[self traitCollection] userInterfaceStyle] == UIUserInterfaceStyleDark ? [UIColor systemGray2Color] : [UIColor whiteColor];
	[fill setFill];
	[[UIBezierPath bezierPathWithRoundedRect:CGRectInset(frame, 2, 2) cornerRadius:7] fill];
}

/* The whole control takes the touch, not the segment's label. */
- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event
{
	return [super hitTest:point withEvent:event] != nil ? self : nil;
}

- (void)endTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
	CGPoint point = [touch locationInView:self];
	NSArray<NSValue *> *frames = [self _segmentFrames];
	for (NSUInteger i = 0; i < [frames count]; i++) {
		if (!CGRectContainsPoint(NSRectToCGRect([frames[i] rectValue]), point) || _segments[i]->disabled)
			continue;
		if (!_momentary && (NSInteger)i == _selected)
			return;
		[self setSelectedSegmentIndex:i];
		[self sendActionsForControlEvents:UIControlEventValueChanged];
		if (_momentary)
			_selected = UISegmentedControlNoSegment;
		return;
	}
}

@end

static char actionsKey, offsetsKey, backgroundsKey, dividersKey, positionsKey, styleKey;

static NSMutableDictionary *segmentedTable(id control, const void *key)
{
	NSMutableDictionary *table = objc_getAssociatedObject(control, key);
	if (table == nil) {
		table = [NSMutableDictionary dictionary];
		objc_setAssociatedObject(control, key, table, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return table;
}

/* Actions belong to their segment, so they follow it when others are inserted
 * or removed.  Offsets, images and positions are stored, not drawn. */
@implementation UISegmentedControl (UIKitActions)

- (instancetype)initWithFrame:(CGRect)frame actions:(NSArray<UIAction *> *)actions
{
	if ((self = [self initWithFrame:frame])) {
		for (UIAction *action in actions)
			[self insertSegmentWithAction:action atIndex:self.numberOfSegments animated:NO];
	}
	return self;
}

- (void)_uiSelectedSegmentAction
{
	NSInteger index = self.selectedSegmentIndex;
	if (index >= 0 && (NSUInteger)index < [_segments count])
		[[self actionForSegmentAtIndex:index] performWithSender:self target:nil];
}

- (void)insertSegmentWithAction:(UIAction *)action atIndex:(NSUInteger)index animated:(BOOL)animated
{
	index = MIN(index, [_segments count]);
	if (action.image != nil)
		[self insertSegmentWithImage:action.image atIndex:index animated:animated];
	else
		[self insertSegmentWithTitle:action.title atIndex:index animated:animated];
	[self setAction:action forSegmentAtIndex:index];
}

- (void)setAction:(UIAction *)action forSegmentAtIndex:(NSUInteger)index
{
	DarlingUISegment *segment = [self _segmentAt:index];
	if (segment == nil)
		return;
	if (action.image != nil)
		[self _setTitle:nil image:action.image ofSegment:segment];
	else
		[self _setTitle:action.title image:nil ofSegment:segment];
	objc_setAssociatedObject(segment, &actionsKey, action, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[self removeTarget:self action:@selector(_uiSelectedSegmentAction) forControlEvents:UIControlEventValueChanged];
	[self addTarget:self action:@selector(_uiSelectedSegmentAction) forControlEvents:UIControlEventValueChanged];
	[self _changed];
}

- (UIAction *)actionForSegmentAtIndex:(NSUInteger)index
{
	return objc_getAssociatedObject([self _segmentAt:index], &actionsKey);
}

- (NSInteger)segmentIndexForActionIdentifier:(UIActionIdentifier)identifier
{
	for (NSUInteger i = 0; i < [_segments count]; i++) {
		if ([[self actionForSegmentAtIndex:i].identifier isEqualToString:identifier])
			return i;
	}
	return NSNotFound;
}

- (void)setContentOffset:(CGSize)offset forSegmentAtIndex:(NSUInteger)index
{
	segmentedTable(self, &offsetsKey)[@(index)] = [NSValue valueWithCGSize:offset];
}

- (CGSize)contentOffsetForSegmentAtIndex:(NSUInteger)index
{
	return [segmentedTable(self, &offsetsKey)[@(index)] CGSizeValue];
}

- (void)setBackgroundImage:(UIImage *)image forState:(UIControlState)state barMetrics:(UIBarMetrics)metrics
{
	segmentedTable(self, &backgroundsKey)[@[@(state), @(metrics)]] = image ?: (id)[NSNull null];
}

- (UIImage *)backgroundImageForState:(UIControlState)state barMetrics:(UIBarMetrics)metrics
{
	id image = segmentedTable(self, &backgroundsKey)[@[@(state), @(metrics)]];
	return image == [NSNull null] ? nil : image;
}

- (void)setDividerImage:(UIImage *)image forLeftSegmentState:(UIControlState)left rightSegmentState:(UIControlState)right barMetrics:(UIBarMetrics)metrics
{
	segmentedTable(self, &dividersKey)[@[@(left), @(right), @(metrics)]] = image ?: (id)[NSNull null];
}

- (UIImage *)dividerImageForLeftSegmentState:(UIControlState)left rightSegmentState:(UIControlState)right barMetrics:(UIBarMetrics)metrics
{
	id image = segmentedTable(self, &dividersKey)[@[@(left), @(right), @(metrics)]];
	return image == [NSNull null] ? nil : image;
}

- (void)setContentPositionAdjustment:(UIOffset)adjustment forSegmentType:(UISegmentedControlSegment)type barMetrics:(UIBarMetrics)metrics
{
	segmentedTable(self, &positionsKey)[@[@(type), @(metrics)]] = [NSValue valueWithUIOffset:adjustment];
}

- (UIOffset)contentPositionAdjustmentForSegmentType:(UISegmentedControlSegment)type barMetrics:(UIBarMetrics)metrics
{
	return [segmentedTable(self, &positionsKey)[@[@(type), @(metrics)]] UIOffsetValue];
}

- (UISegmentedControlStyle)segmentedControlStyle
{
	return [objc_getAssociatedObject(self, &styleKey) integerValue];
}

- (void)setSegmentedControlStyle:(UISegmentedControlStyle)style
{
	objc_setAssociatedObject(self, &styleKey, @(style), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end
