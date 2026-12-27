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
/* One column per component, showing the rows around the selected one; a tap
 * selects a row and a vertical drag steps through them. */
#import "UIKitPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import "UIKitNibCoding.h"

static const CGFloat defaultRowHeight = 32;

@implementation UIPickerView {
	__weak id<UIPickerViewDataSource> _dataSource;
	__weak id<UIPickerViewDelegate> _delegate;
	NSMutableArray<NSNumber *> *_selected;
	NSMutableDictionary<NSString *, UIView *> *_rowViews;
	BOOL _loaded;
	CGFloat _dragStartY;
	NSInteger _dragStartRow, _dragComponent;
}

- (void)_pickerInit
{
	_selected = [NSMutableArray array];
	_rowViews = [NSMutableDictionary dictionary];
	[self setClipsToBounds:YES];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:CGRectIsEmpty(frame) ? CGRectMake(frame.origin.x, frame.origin.y, 320, 216) : frame]))
		[self _pickerInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _pickerInit];
	if (self != nil)
		UINibDecodePickerView(self, coder);
	return self;
}

- (id<UIPickerViewDataSource>)dataSource { return _dataSource; }
- (void)setDataSource:(id<UIPickerViewDataSource>)dataSource { _dataSource = dataSource; [self reloadAllComponents]; }
- (id<UIPickerViewDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UIPickerViewDelegate>)delegate { _delegate = delegate; [self reloadAllComponents]; }

/* Without a data source there is one empty component, as observed on macOS 27.3. */
- (NSInteger)numberOfComponents { return _dataSource != nil ? [_dataSource numberOfComponentsInPickerView:self] : 1; }

- (NSInteger)numberOfRowsInComponent:(NSInteger)component
{
	if (component < 0 || component >= [self numberOfComponents])
		return 0;
	return [_dataSource pickerView:self numberOfRowsInComponent:component];
}

- (CGSize)intrinsicContentSize { return CGSizeMake(320, 216); }
- (CGSize)sizeThatFits:(CGSize)size { return [self intrinsicContentSize]; }

- (CGFloat)_rowHeight:(NSInteger)component
{
	if ([_delegate respondsToSelector:@selector(pickerView:rowHeightForComponent:)])
		return [_delegate pickerView:self rowHeightForComponent:component];
	return defaultRowHeight;
}

- (CGRect)_columnFrame:(NSInteger)component
{
	CGRect bounds = [self bounds];
	NSInteger count = [self numberOfComponents];
	CGFloat x = bounds.origin.x, width = 0;
	for (NSInteger i = 0; i <= component; i++) {
		x += width;
		width = [_delegate respondsToSelector:@selector(pickerView:widthForComponent:)]
			? [_delegate pickerView:self widthForComponent:i] : bounds.size.width / MAX(count, 1);
	}
	return CGRectMake(x, bounds.origin.y, width, bounds.size.height);
}

- (CGSize)rowSizeForComponent:(NSInteger)component
{
	return CGSizeMake([self _columnFrame:component].size.width, [self _rowHeight:component]);
}

- (void)_discardRowsOfComponent:(NSInteger)component
{
	for (NSString *key in [_rowViews allKeys]) {
		if (component >= 0 && ![key hasPrefix:[NSString stringWithFormat:@"%ld/", (long)component]])
			continue;
		[_rowViews[key] removeFromSuperview];
		[_rowViews removeObjectForKey:key];
	}
}

- (void)reloadAllComponents
{
	[self _discardRowsOfComponent:-1];
	NSInteger count = [self numberOfComponents];
	while ((NSInteger)[_selected count] < count)
		[_selected addObject:@(-1)];
	for (NSInteger i = 0; i < count; i++)
		[self _clampSelection:i];
	[self setNeedsLayout];
}

- (void)reloadComponent:(NSInteger)component
{
	[self _discardRowsOfComponent:component];
	if (component >= 0 && component < (NSInteger)[_selected count])
		[self _clampSelection:component];
	[self setNeedsLayout];
}

/* A selection past the last row moves to it; a component with no selection
 * keeps none. */
- (void)_clampSelection:(NSInteger)component
{
	NSInteger rows = [self numberOfRowsInComponent:component];
	if ([_selected[component] integerValue] >= rows)
		_selected[component] = @(rows - 1);
}

- (UIView *)_viewForRow:(NSInteger)row component:(NSInteger)component
{
	NSString *key = [NSString stringWithFormat:@"%ld/%ld", (long)component, (long)row];
	UIView *view = _rowViews[key];
	if (view != nil)
		return view;
	if ([_delegate respondsToSelector:@selector(pickerView:viewForRow:forComponent:reusingView:)]) {
		view = [_delegate pickerView:self viewForRow:row forComponent:component reusingView:nil];
	} else {
		UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
		[label setTextAlignment:NSTextAlignmentCenter];
		[label setTextColor:[UIColor labelColor]];
		NSAttributedString *attributed = [_delegate respondsToSelector:@selector(pickerView:attributedTitleForRow:forComponent:)]
			? [_delegate pickerView:self attributedTitleForRow:row forComponent:component] : nil;
		if (attributed != nil)
			[label setText:[attributed string]];
		else if ([_delegate respondsToSelector:@selector(pickerView:titleForRow:forComponent:)])
			[label setText:[_delegate pickerView:self titleForRow:row forComponent:component]];
		view = label;
	}
	if (view != nil)
		_rowViews[key] = view;
	return view;
}

/* Only the views of rows currently shown are available. */
- (UIView *)viewForRow:(NSInteger)row forComponent:(NSInteger)component
{
	return _rowViews[[NSString stringWithFormat:@"%ld/%ld", (long)component, (long)row]];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	NSMutableSet *shown = [NSMutableSet set];
	CGRect bounds = [self bounds];
	NSInteger count = [self numberOfComponents];
	for (NSInteger c = 0; c < count && c < (NSInteger)[_selected count]; c++) {
		CGRect column = [self _columnFrame:c];
		CGFloat height = [self _rowHeight:c];
		NSInteger rows = [self numberOfRowsInComponent:c];
		NSInteger selected = MAX([_selected[c] integerValue], 0);
		NSInteger reach = height > 0 ? (NSInteger)(bounds.size.height / height / 2) : 0;
		for (NSInteger row = MAX(0, selected - reach); row < MIN(rows, selected + reach + 1); row++) {
			UIView *view = [self _viewForRow:row component:c];
			if (view == nil)
				continue;
			[view setFrame:CGRectMake(column.origin.x, CGRectGetMidY(bounds) - height / 2 + (row - selected) * height,
			                          column.size.width, height)];
			[view setAlpha:row == selected ? 1 : 0.4];
			if ([view superview] != self)
				[self addSubview:view];
			[shown addObject:view];
		}
	}
	for (NSString *key in [_rowViews allKeys]) {
		if (![shown containsObject:_rowViews[key]]) {
			[_rowViews[key] removeFromSuperview];
			[_rowViews removeObjectForKey:key];
		}
	}
}

- (void)selectRow:(NSInteger)row inComponent:(NSInteger)component animated:(BOOL)animated
{
	if (component < 0 || component >= (NSInteger)[_selected count])
		return;
	NSInteger rows = [self numberOfRowsInComponent:component];
	_selected[component] = @(MAX(-1, MIN(row, rows - 1)));
	[self setNeedsLayout];
}

- (NSInteger)selectedRowInComponent:(NSInteger)component
{
	if (component < 0 || component >= (NSInteger)[_selected count])
		return -1;
	return [_selected[component] integerValue];
}

/* The picker takes the touches of its row views. */
- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event
{
	return [super hitTest:point withEvent:event] != nil ? self : nil;
}

- (NSInteger)_componentAt:(CGPoint)point
{
	for (NSInteger c = 0; c < [self numberOfComponents]; c++)
		if (CGRectContainsPoint([self _columnFrame:c], point))
			return c;
	return -1;
}

- (void)_userSelectRow:(NSInteger)row component:(NSInteger)component
{
	NSInteger rows = [self numberOfRowsInComponent:component];
	row = MAX(0, MIN(row, rows - 1));
	if (rows == 0 || row == [self selectedRowInComponent:component])
		return;
	[self selectRow:row inComponent:component animated:YES];
	if ([_delegate respondsToSelector:@selector(pickerView:didSelectRow:inComponent:)])
		[_delegate pickerView:self didSelectRow:row inComponent:component];
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	CGPoint point = [[touches anyObject] locationInView:self];
	_dragStartY = point.y;
	_dragComponent = [self _componentAt:point];
	_dragStartRow = MAX([self selectedRowInComponent:_dragComponent], 0);
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	if (_dragComponent < 0)
		return;
	CGPoint point = [[touches anyObject] locationInView:self];
	CGFloat height = [self _rowHeight:_dragComponent];
	CGFloat moved = _dragStartY - point.y;
	NSInteger steps = fabs(moved) >= height / 2
		? (NSInteger)round(moved / height)
		: (NSInteger)round((point.y - CGRectGetMidY([self bounds])) / height);
	[self _userSelectRow:_dragStartRow + steps component:_dragComponent];
}

@end
