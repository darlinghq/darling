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
/* Swipe actions: the buttons shown when a row is dragged sideways.  A table or
 * collection view holds one controller; the cell's content slides over the
 * buttons. */
#import "UIKitSwipeActions.h"

/* Widths are Darling's choices. */
static const CGFloat actionWidth = 74;

@interface _UIKitSwipeController () <UIGestureRecognizerDelegate>
@end

@implementation _UIKitSwipeController {
	__weak UIScrollView *_view;
	_UIKitSwipeProvider _provider;
	UIPanGestureRecognizer *_pan;
	NSIndexPath *_path;
	UIView *_cell;
	UIView *_buttons;
	UISwipeActionsConfiguration *_configuration;
	BOOL _leading;
	CGFloat _offset, _start;
}

@synthesize willBegin = _willBegin, didEnd = _didEnd;

- (instancetype)initWithView:(UIScrollView *)view provider:(_UIKitSwipeProvider)provider
{
	if ((self = [super init])) {
		_view = view;
		_provider = [provider copy];
		_pan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(_panned:)];
		[_pan setDelegate:self];
		[view addGestureRecognizer:_pan];
	}
	return self;
}

- (NSIndexPath *)openIndexPath { return _path; }

- (NSIndexPath *)_pathAt:(CGPoint)point
{
	UIScrollView *view = _view;
	if ([view isKindOfClass:[UITableView class]])
		return [(UITableView *)view indexPathForRowAtPoint:point];
	return [(UICollectionView *)view indexPathForItemAtPoint:point];
}

- (UIView *)_cellAt:(NSIndexPath *)path
{
	UIScrollView *view = _view;
	if ([view isKindOfClass:[UITableView class]])
		return [(UITableView *)view cellForRowAtIndexPath:path];
	return [(UICollectionView *)view cellForItemAtIndexPath:path];
}

/* Only a sideways drag is a swipe; a vertical one scrolls. */
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)recognizer
{
	CGPoint translation = [_pan translationInView:_view];
	return fabs(translation.x) > fabs(translation.y);
}

- (void)_setOffset:(CGFloat)offset
{
	_offset = offset;
	UIView *content = [(id)_cell contentView];
	[content setTransform:CGAffineTransformMakeTranslation(offset, 0)];
	CGSize size = [_cell bounds].size;
	[_buttons setFrame:CGRectMake(offset > 0 ? 0 : size.width + offset, 0, fabs(offset), size.height)];
	NSUInteger count = [[_configuration actions] count], i = 0;
	CGFloat each = count > 0 ? fabs(offset) / count : 0;
	for (UIView *button in [_buttons subviews]) {
		/* The first action is at the outer edge. */
		NSUInteger slot = _leading ? i : count - 1 - i;
		[button setFrame:CGRectMake(slot * each, 0, each, size.height)];
		i++;
	}
}

- (CGFloat)_openWidth
{
	return MIN(actionWidth * [[_configuration actions] count], [_cell bounds].size.width * 0.8);
}

- (BOOL)_prepare:(UISwipeActionsConfiguration *)configuration atIndexPath:(NSIndexPath *)path leading:(BOOL)leading
{
	UIView *cell = [self _cellAt:path];
	if (cell == nil || [[configuration actions] count] == 0)
		return NO;
	[self close];
	_path = path;
	_cell = cell;
	_configuration = configuration;
	_leading = leading;
	_buttons = [[UIView alloc] initWithFrame:CGRectZero];
	[_buttons setClipsToBounds:YES];
	NSInteger tag = 0;
	for (UIContextualAction *action in [configuration actions]) {
		UIButton *button = [UIButton buttonWithType:UIButtonTypeCustom];
		[button setBackgroundColor:[action backgroundColor]];
		if ([action image] != nil)
			[button setImage:[action image] forState:UIControlStateNormal];
		else
			[button setTitle:[action title] forState:UIControlStateNormal];
		[button setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
		[button setTag:tag++];
		[button addTarget:self action:@selector(_performed:) forControlEvents:UIControlEventTouchUpInside];
		[_buttons addSubview:button];
	}
	[cell addSubview:_buttons];
	_UIKitSetCellFlags(cell, YES, NO);
	if (_willBegin != nil)
		_willBegin(path);
	return YES;
}

- (void)open:(UISwipeActionsConfiguration *)configuration atIndexPath:(NSIndexPath *)path leading:(BOOL)leading
{
	if ([self _prepare:configuration atIndexPath:path leading:leading]) {
		[UIView animateWithDuration:0.2 animations:^{
			[self _setOffset:leading ? [self _openWidth] : -[self _openWidth]];
		}];
	}
}

- (void)close
{
	if (_path == nil)
		return;
	NSIndexPath *path = _path;
	UIView *cell = _cell, *buttons = _buttons;
	_path = nil;
	_cell = nil;
	_buttons = nil;
	_configuration = nil;
	_offset = 0;
	[[(id)cell contentView] setTransform:CGAffineTransformIdentity];
	[buttons removeFromSuperview];
	_UIKitSetCellFlags(cell, NO, NO);
	if (_didEnd != nil)
		_didEnd(path);
}

- (void)_perform:(UIContextualAction *)action
{
	__weak _UIKitSwipeController *weakSelf = self;
	UIView *source = _cell;
	[action handler](action, source, ^(BOOL performed) {
		[weakSelf close];
	});
}

- (void)_performed:(UIButton *)button
{
	NSArray *actions = [_configuration actions];
	if ([button tag] >= 0 && [button tag] < (NSInteger)[actions count])
		[self _perform:actions[[button tag]]];
}

- (void)_panned:(UIPanGestureRecognizer *)pan
{
	UIScrollView *view = _view;
	CGFloat dx = [pan translationInView:view].x;
	switch ([pan state]) {
	case UIGestureRecognizerStateBegan: {
		CGPoint point = [pan locationInView:view];
		NSIndexPath *path = [self _pathAt:point];
		if (path == nil)
			return;
		_start = [path isEqual:_path] ? _offset : 0;
		if (![path isEqual:_path]) {
			BOOL leading = dx > 0;
			UISwipeActionsConfiguration *configuration = _provider(path, leading);
			if (configuration == nil || ![self _prepare:configuration atIndexPath:path leading:leading])
				[self close];
		}
		break;
	}
	case UIGestureRecognizerStateChanged: {
		if (_path == nil)
			return;
		CGFloat offset = _start + dx;
		offset = _leading ? MAX(0, offset) : MIN(0, offset);
		[self _setOffset:offset];
		break;
	}
	case UIGestureRecognizerStateEnded:
	case UIGestureRecognizerStateCancelled: {
		if (_path == nil)
			return;
		CGFloat width = [_cell bounds].size.width;
		if ([pan state] == UIGestureRecognizerStateEnded && [_configuration performsFirstActionWithFullSwipe]
		    && fabs(_offset) > width * 0.6) {
			[self _perform:[[_configuration actions] firstObject]];
		} else if (fabs(_offset) < [self _openWidth] / 2) {
			[self close];
		} else {
			[UIView animateWithDuration:0.2 animations:^{
				[self _setOffset:_leading ? [self _openWidth] : -[self _openWidth]];
			}];
		}
		break;
	}
	default:
		break;
	}
}

@end

@implementation UITableViewRowAction {
	UITableViewRowActionStyle _style;
	void (^_rowHandler)(UITableViewRowAction *, NSIndexPath *);
}

@synthesize title = _title, backgroundColor = _backgroundColor, backgroundEffect = _backgroundEffect;

+ (instancetype)rowActionWithStyle:(UITableViewRowActionStyle)style title:(NSString *)title
                           handler:(void (^)(UITableViewRowAction *, NSIndexPath *))handler
{
	UITableViewRowAction *action = [[self alloc] init];
	action->_style = style;
	action->_title = [title copy];
	action->_rowHandler = [handler copy];
	return action;
}

- (UITableViewRowActionStyle)style { return _style; }

- (void (^)(UITableViewRowAction *, NSIndexPath *))_rowHandler { return _rowHandler; }

- (id)copyWithZone:(NSZone *)zone
{
	UITableViewRowAction *copy = [[self class] rowActionWithStyle:_style title:_title handler:_rowHandler];
	copy.backgroundColor = _backgroundColor;
	copy.backgroundEffect = _backgroundEffect;
	return copy;
}

@end
