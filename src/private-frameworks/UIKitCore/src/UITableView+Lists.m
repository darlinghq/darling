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
/* UITableView's editing, reordering, swipe actions, section index, prefetching,
 * reconfiguration and drag and drop. */
#import "UITableViewListsPrivate.h"
#import "UIKitListDragDrop.h"
#import "UIKitScrolling.h"
#import <objc/runtime.h>

static const CGFloat indexWidth = 15, indexCondensedLine = 23;

/* The titles stand closer on iOS: GUESS, not measured. */
static CGFloat indexLine(void) { return _UIKitIsIOS() ? 14 : 24; }

/* The titles at the right edge of a table, over its whole height inside the insets.
 * QUIRK: titles that fit at 24 points each stand in the middle.  When there is less room, fewer of them, evenly chosen from
 * the first to the last, stand 23 points apart with a dot in every second place.  The number of titles is the one that
 * matches the heights measured from 40 to 1000 points.  Not documented.  Evidence: black-box observation of Mac Catalyst
 * on macOS 26.7.3, both idioms (tier 2).  Test: tests/src/uikit_table_index_headings.m */
@interface _UISectionIndexView : UIView {
@public
	__weak UITableView *table;
	NSArray<NSString *> *titles;
	CGFloat laidOutHeight;
}
@end

@implementation _UISectionIndexView

- (BOOL)_isCondensed { return [titles count] > 2 && [titles count] * indexLine() > [self bounds].size.height; }

/* The number of titles with a place of their own. */
- (NSUInteger)_shownCount
{
	NSUInteger count = [titles count];
	if (![self _isCondensed])
		return count;
	NSUInteger room = floor(([self bounds].size.height + 30) / (2 * indexLine()));
	return MIN(MAX(room, 2), count);
}

/* The part of the view that the titles fill, dots included. */
- (CGRect)_titleArea
{
	NSUInteger shown = [self _shownCount];
	CGFloat height = [self _isCondensed] ? (2 * shown - 1) * MIN(indexCondensedLine, indexLine()) : shown * indexLine();
	CGRect bounds = [self bounds];
	return CGRectMake(0, (bounds.size.height - height) / 2, bounds.size.width, height);
}

- (void)_reload
{
	for (UIView *view in [[self subviews] copy])
		[view removeFromSuperview];
	laidOutHeight = [self bounds].size.height;
	NSUInteger shown = [self _shownCount];
	BOOL condensed = [self _isCondensed];
	for (NSUInteger i = 0; i < shown; i++) {
		if (i > 0 && condensed)
			[self _addLabel:@"\u2022"];
		NSUInteger index = condensed ? lround((double)i * ([titles count] - 1) / (shown - 1)) : i;
		NSString *title = titles[index];
		[self _addLabel:[title isEqualToString:UITableViewIndexSearch] ? @"\u2315" : title];
	}
	[self setNeedsLayout];
}

- (void)_addLabel:(NSString *)text
{
	UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
	[label setFont:[UIFont boldSystemFontOfSize:11]];
	[label setTextAlignment:NSTextAlignmentCenter];
	[label setText:text];
	[label setTextColor:[table sectionIndexColor] ?: [table tintColor]];
	[self addSubview:label];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	if (laidOutHeight != [self bounds].size.height)
		[self _reload];
	NSArray *labels = [self subviews];
	CGRect area = [self _titleArea];
	CGFloat each = [labels count] > 0 ? area.size.height / [labels count] : 0;
	for (NSUInteger i = 0; i < [labels count]; i++)
		[labels[i] setFrame:CGRectMake(0, area.origin.y + i * each, area.size.width, each)];
}

- (void)_pick:(NSSet<UITouch *> *)touches
{
	NSUInteger count = [titles count];
	CGRect area = [self _titleArea];
	if (count == 0 || area.size.height <= 0)
		return;
	CGFloat y = [[touches anyObject] locationInView:self].y - area.origin.y;
	NSInteger index = MIN(MAX((NSInteger)(y / area.size.height * count), 0), (NSInteger)count - 1);
	NSString *title = titles[index];
	UITableView *view = table;
	id<UITableViewDataSource> source = [view dataSource];
	NSInteger section = index;
	if ([source respondsToSelector:@selector(tableView:sectionForSectionIndexTitle:atIndex:)])
		section = [source tableView:view sectionForSectionIndexTitle:title atIndex:index];
	if (section >= 0 && section < [view numberOfSections]) {
		CGRect rect = [view rectForSection:section];
		[view setContentOffset:[view _clampOffset:CGPointMake(0, rect.origin.y - [view adjustedContentInset].top)] animated:NO];
	}
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	[self setBackgroundColor:[table sectionIndexTrackingBackgroundColor] ?: [table sectionIndexBackgroundColor]];
	[self _pick:touches];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { [self _pick:touches]; }

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	[self setBackgroundColor:[table sectionIndexBackgroundColor]];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	[self touchesEnded:touches withEvent:event];
}

@end

/* What a table keeps beyond the classic display state. */
@interface _UITableExtras : NSObject {
@public
	UITableViewCell *reconfiguring;
	NSIndexPath *reconfiguringPath;
	_UIKitSwipeController *swipe;
	_UISectionIndexView *index;
	NSArray *indexTitles;
	BOOL indexLoaded;
	__weak id<UITableViewDataSourcePrefetching> prefetchDataSource;
	NSSet<NSIndexPath *> *prefetched;
	BOOL prefetchingDisabled;
	_UIKitListDragDrop *dragDrop;
	UITableViewCell *movingCell;
	NSIndexPath *movingFrom;
}
@end

@implementation _UITableExtras
@end

static char extrasKey;

@implementation UITableView (Lists)

- (_UITableExtras *)_extras
{
	_UITableExtras *extras = objc_getAssociatedObject(self, &extrasKey);
	if (extras == nil) {
		extras = [[_UITableExtras alloc] init];
		objc_setAssociatedObject(self, &extrasKey, extras, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return extras;
}

#pragma mark Stored properties

#define UIKIT_TABLE_PROPERTY(type, getter, setter, fallback, box, unbox) \
	static char getter##Key; \
	- (type)getter { id value = objc_getAssociatedObject(self, &getter##Key); return value != nil ? unbox : fallback; } \
	- (void)setter:(type)value \
	{ \
		id old = objc_getAssociatedObject(self, &getter##Key), boxed = box; \
		if (old == boxed || [old isEqual:boxed]) \
			return; \
		objc_setAssociatedObject(self, &getter##Key, boxed, OBJC_ASSOCIATION_RETAIN_NONATOMIC); \
		[self setNeedsLayout]; \
	}

UIKIT_TABLE_PROPERTY(CGFloat, estimatedSectionHeaderHeight, setEstimatedSectionHeaderHeight, UITableViewAutomaticDimension, @(value), [value doubleValue])
UIKIT_TABLE_PROPERTY(CGFloat, estimatedSectionFooterHeight, setEstimatedSectionFooterHeight, UITableViewAutomaticDimension, @(value), [value doubleValue])
UIKIT_TABLE_PROPERTY(CGFloat, fillerRowHeight, setFillerRowHeight, 0, @(value), [value doubleValue])
UIKIT_TABLE_PROPERTY(UITableViewSeparatorInsetReference, separatorInsetReference, setSeparatorInsetReference, UITableViewSeparatorInsetFromCellEdges, @(value), [value integerValue])
UIKIT_TABLE_PROPERTY(UITableViewSelfSizingInvalidation, selfSizingInvalidation, setSelfSizingInvalidation, UITableViewSelfSizingInvalidationEnabled, @(value), [value integerValue])
UIKIT_TABLE_PROPERTY(BOOL, allowsMultipleSelectionDuringEditing, setAllowsMultipleSelectionDuringEditing, NO, @(value), [value boolValue])
UIKIT_TABLE_PROPERTY(NSInteger, sectionIndexMinimumDisplayRowCount, setSectionIndexMinimumDisplayRowCount, 0, @(value), [value integerValue])
UIKIT_TABLE_PROPERTY(UIColor *, sectionIndexColor, setSectionIndexColor, nil, value, value)
UIKIT_TABLE_PROPERTY(UIColor *, sectionIndexBackgroundColor, setSectionIndexBackgroundColor, nil, value, value)
UIKIT_TABLE_PROPERTY(UIColor *, sectionIndexTrackingBackgroundColor, setSectionIndexTrackingBackgroundColor, nil, value, value)
UIKIT_TABLE_PROPERTY(UIVisualEffect *, separatorEffect, setSeparatorEffect, nil, value, value)
UIKIT_TABLE_PROPERTY(BOOL, cellLayoutMarginsFollowReadableWidth, setCellLayoutMarginsFollowReadableWidth, NO, @(value), [value boolValue])
UIKIT_TABLE_PROPERTY(BOOL, insetsContentViewsToSafeArea, setInsetsContentViewsToSafeArea, YES, @(value), [value boolValue])
UIKIT_TABLE_PROPERTY(BOOL, remembersLastFocusedIndexPath, setRemembersLastFocusedIndexPath, NO, @(value), [value boolValue])
UIKIT_TABLE_PROPERTY(BOOL, selectionFollowsFocus, setSelectionFollowsFocus, NO, @(value), [value boolValue])
UIKIT_TABLE_PROPERTY(BOOL, allowsFocus, setAllowsFocus, YES, @(value), [value boolValue])
UIKIT_TABLE_PROPERTY(BOOL, allowsFocusDuringEditing, setAllowsFocusDuringEditing, NO, @(value), [value boolValue])
UIKIT_TABLE_PROPERTY(UITableViewContentHuggingElements, contentHuggingElements, setContentHuggingElements, UITableViewContentHuggingElementsNone, @(value), [value integerValue])

- (BOOL)hasUncommittedUpdates { return NO; }
- (UIContextMenuInteraction *)contextMenuInteraction { return nil; }

#pragma mark Reconfiguring

- (UITableViewCell *)_reconfiguringCellFor:(NSString *)identifier indexPath:(NSIndexPath *)path
{
	_UITableExtras *extras = [self _extras];
	if (extras->reconfiguring != nil && [extras->reconfiguringPath isEqual:path]
	    && [[extras->reconfiguring reuseIdentifier] isEqualToString:identifier])
		return extras->reconfiguring;
	return nil;
}

/* The data source configures the existing cell again. */
- (void)reconfigureRowsAtIndexPaths:(NSArray<NSIndexPath *> *)paths
{
	_UITableExtras *extras = [self _extras];
	for (NSIndexPath *path in paths) {
		UITableViewCell *cell = [self cellForRowAtIndexPath:path];
		if (cell == nil)
			continue;
		extras->reconfiguring = cell;
		extras->reconfiguringPath = path;
		UITableViewCell *again = [[self dataSource] tableView:self cellForRowAtIndexPath:path];
		extras->reconfiguring = nil;
		extras->reconfiguringPath = nil;
		if (again != cell)
			[NSException raise:NSInternalInconsistencyException
			            format:@"reconfiguring %@ must dequeue the existing cell", path];
	}
	[self setNeedsLayout];
}

- (void)scrollToNearestSelectedRowAtScrollPosition:(UITableViewScrollPosition)position animated:(BOOL)animated
{
	NSIndexPath *best = nil;
	CGFloat distance = CGFLOAT_MAX, middle = CGRectGetMidY([self bounds]);
	for (NSIndexPath *path in [self indexPathsForSelectedRows]) {
		CGFloat away = fabs(CGRectGetMidY([self rectForRowAtIndexPath:path]) - middle);
		if (away < distance) {
			best = path;
			distance = away;
		}
	}
	if (best != nil)
		[self scrollToRowAtIndexPath:best atScrollPosition:position animated:animated];
}

#pragma mark Editing

- (BOOL)_canEdit:(NSIndexPath *)path
{
	id<UITableViewDataSource> source = [self dataSource];
	return ![source respondsToSelector:@selector(tableView:canEditRowAtIndexPath:)]
		|| [source tableView:self canEditRowAtIndexPath:path];
}

- (UITableViewCellEditingStyle)_editingStyleFor:(NSIndexPath *)path
{
	if (![self _canEdit:path])
		return UITableViewCellEditingStyleNone;
	id<UITableViewDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(tableView:editingStyleForRowAtIndexPath:)])
		return [delegate tableView:self editingStyleForRowAtIndexPath:path];
	return UITableViewCellEditingStyleDelete;
}

- (BOOL)_canMove:(NSIndexPath *)path
{
	id<UITableViewDataSource> source = [self dataSource];
	if (![source respondsToSelector:@selector(tableView:moveRowAtIndexPath:toIndexPath:)])
		return NO;
	return ![source respondsToSelector:@selector(tableView:canMoveRowAtIndexPath:)]
		|| [source tableView:self canMoveRowAtIndexPath:path];
}

- (void)_configureCell:(UITableViewCell *)cell atIndexPath:(NSIndexPath *)path
{
	id<UITableViewDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(tableView:indentationLevelForRowAtIndexPath:)])
		[cell setIndentationLevel:[delegate tableView:self indentationLevelForRowAtIndexPath:path]];
	if ([self isEditing]) {
		BOOL indent = ![delegate respondsToSelector:@selector(tableView:shouldIndentWhileEditingRowAtIndexPath:)]
			|| [delegate tableView:self shouldIndentWhileEditingRowAtIndexPath:path];
		BOOL selecting = [self allowsMultipleSelectionDuringEditing];
		[cell _setEditingStyle:selecting ? UITableViewCellEditingStyleNone : [self _editingStyleFor:path]
		               reorder:[self _canMove:path] indent:indent && [cell shouldIndentWhileEditing] table:self];
	} else {
		[cell _setEditingStyle:UITableViewCellEditingStyleNone reorder:NO indent:NO table:nil];
	}
	[cell _updateConfigurationIfNeeded];
	_UIKitLayoutBackground(cell);
}

- (void)_editingChanged:(BOOL)animated
{
	[[self _extras]->swipe close];
	for (NSIndexPath *path in [self indexPathsForVisibleRows])
		[self _configureCell:[self cellForRowAtIndexPath:path] atIndexPath:path];
}

- (void)_commit:(UITableViewCellEditingStyle)style atIndexPath:(NSIndexPath *)path
{
	id<UITableViewDataSource> source = [self dataSource];
	if ([source respondsToSelector:@selector(tableView:commitEditingStyle:forRowAtIndexPath:)])
		[source tableView:self commitEditingStyle:style forRowAtIndexPath:path];
}

/* The actions of one side of a row: the delegate's configuration, its older
 * row actions, or a delete action. */
- (UISwipeActionsConfiguration *)_swipeConfigurationAt:(NSIndexPath *)path leading:(BOOL)leading
{
	id<UITableViewDelegate> delegate = [self delegate];
	if (leading) {
		if ([delegate respondsToSelector:@selector(tableView:leadingSwipeActionsConfigurationForRowAtIndexPath:)])
			return [delegate tableView:self leadingSwipeActionsConfigurationForRowAtIndexPath:path];
		return nil;
	}
	if ([delegate respondsToSelector:@selector(tableView:trailingSwipeActionsConfigurationForRowAtIndexPath:)])
		return [delegate tableView:self trailingSwipeActionsConfigurationForRowAtIndexPath:path];
	if (![self _canEdit:path])
		return nil;
	if ([delegate respondsToSelector:@selector(tableView:editActionsForRowAtIndexPath:)]) {
		NSMutableArray *actions = [NSMutableArray array];
		for (UITableViewRowAction *each in [delegate tableView:self editActionsForRowAtIndexPath:path]) {
			void (^handler)(UITableViewRowAction *, NSIndexPath *) = [each _rowHandler];
			UIContextualAction *action = [UIContextualAction
				contextualActionWithStyle:each.style == UITableViewRowActionStyleNormal ? UIContextualActionStyleNormal
				                                                                       : UIContextualActionStyleDestructive
				title:each.title handler:^(UIContextualAction *a, UIView *view, void (^done)(BOOL)) {
					handler(each, path);
					done(YES);
				}];
			if (each.backgroundColor != nil)
				action.backgroundColor = each.backgroundColor;
			[actions addObject:action];
		}
		return [actions count] > 0 ? [UISwipeActionsConfiguration configurationWithActions:actions] : nil;
	}
	if (![[self dataSource] respondsToSelector:@selector(tableView:commitEditingStyle:forRowAtIndexPath:)]
	    || [self _editingStyleFor:path] != UITableViewCellEditingStyleDelete)
		return nil;
	NSString *title = @"Delete";
	if ([delegate respondsToSelector:@selector(tableView:titleForDeleteConfirmationButtonForRowAtIndexPath:)])
		title = [delegate tableView:self titleForDeleteConfirmationButtonForRowAtIndexPath:path] ?: title;
	__weak UITableView *table = self;
	UIContextualAction *remove = [UIContextualAction contextualActionWithStyle:UIContextualActionStyleDestructive title:title
		handler:^(UIContextualAction *a, UIView *view, void (^done)(BOOL)) {
			done(YES);
			[table _commit:UITableViewCellEditingStyleDelete atIndexPath:path];
		}];
	return [UISwipeActionsConfiguration configurationWithActions:@[remove]];
}

- (_UIKitSwipeController *)_swipe
{
	_UITableExtras *extras = [self _extras];
	if (extras->swipe == nil) {
		__weak UITableView *table = self;
		extras->swipe = [[_UIKitSwipeController alloc] initWithView:self
			provider:^UISwipeActionsConfiguration *(NSIndexPath *path, BOOL leading) {
				return [table isEditing] ? nil : [table _swipeConfigurationAt:path leading:leading];
			}];
		extras->swipe.willBegin = ^(NSIndexPath *path) {
			if ([[table delegate] respondsToSelector:@selector(tableView:willBeginEditingRowAtIndexPath:)])
				[[table delegate] tableView:table willBeginEditingRowAtIndexPath:path];
		};
		extras->swipe.didEnd = ^(NSIndexPath *path) {
			if ([[table delegate] respondsToSelector:@selector(tableView:didEndEditingRowAtIndexPath:)])
				[[table delegate] tableView:table didEndEditingRowAtIndexPath:path];
		};
	}
	return extras->swipe;
}

/* The minus and plus controls of editing rows. */
- (void)_editControlTapped:(UIControl *)control
{
	UIView *cell = [control superview];
	NSIndexPath *path = [self indexPathForCell:(UITableViewCell *)cell];
	if (path == nil)
		return;
	UITableViewCellEditingStyle style = [self _editingStyleFor:path];
	if (style == UITableViewCellEditingStyleInsert) {
		[self _commit:UITableViewCellEditingStyleInsert atIndexPath:path];
		return;
	}
	/* Delete asks for confirmation with the row's trailing actions. */
	UISwipeActionsConfiguration *configuration = [self _swipeConfigurationAt:path leading:NO];
	if (configuration != nil)
		[[self _swipe] open:configuration atIndexPath:path leading:NO];
}

#pragma mark Reordering

- (void)_reorderPanned:(UIPanGestureRecognizer *)pan
{
	_UITableExtras *extras = [self _extras];
	CGPoint point = [pan locationInView:self];
	switch ([pan state]) {
	case UIGestureRecognizerStateBegan: {
		UITableViewCell *cell = (UITableViewCell *)[[pan view] superview];
		extras->movingFrom = [self indexPathForCell:cell];
		if (extras->movingFrom == nil)
			return;
		extras->movingCell = cell;
		[self bringSubviewToFront:cell];
		_UIKitSetCellFlags(cell, NO, YES);
		break;
	}
	case UIGestureRecognizerStateChanged: {
		if (extras->movingCell == nil)
			return;
		CGPoint center = [extras->movingCell center];
		center.y = point.y;
		[extras->movingCell setCenter:center];
		break;
	}
	case UIGestureRecognizerStateEnded:
	case UIGestureRecognizerStateCancelled: {
		UITableViewCell *cell = extras->movingCell;
		NSIndexPath *from = extras->movingFrom;
		if (cell == nil)
			return;
		extras->movingCell = nil;
		extras->movingFrom = nil;
		_UIKitSetCellFlags(cell, NO, NO);
		NSIndexPath *to = [pan state] == UIGestureRecognizerStateEnded
			? [self indexPathForRowAtPoint:CGPointMake([self bounds].size.width / 2, point.y)] : nil;
		id<UITableViewDelegate> delegate = [self delegate];
		if (to != nil && [delegate respondsToSelector:@selector(tableView:targetIndexPathForMoveFromRowAtIndexPath:toProposedIndexPath:)])
			to = [delegate tableView:self targetIndexPathForMoveFromRowAtIndexPath:from toProposedIndexPath:to];
		if (to != nil && ![to isEqual:from]) {
			[[self dataSource] tableView:self moveRowAtIndexPath:from toIndexPath:to];
			[self moveRowAtIndexPath:from toIndexPath:to];
		} else {
			[cell setFrame:[self rectForRowAtIndexPath:from]];
		}
		break;
	}
	default:
		break;
	}
}

#pragma mark Section index and prefetching

- (void)_layoutSectionIndex
{
	_UITableExtras *extras = [self _extras];
	if (!extras->indexLoaded) {
		extras->indexLoaded = YES;
		id<UITableViewDataSource> source = [self dataSource];
		extras->indexTitles = [source respondsToSelector:@selector(sectionIndexTitlesForTableView:)]
			? [source sectionIndexTitlesForTableView:self] : nil;
	}
	NSInteger rows = 0;
	if ([extras->indexTitles count] > 0)
		for (NSInteger s = 0; s < [self numberOfSections]; s++)
			rows += [self numberOfRowsInSection:s];
	if ([extras->indexTitles count] == 0 || rows < [self sectionIndexMinimumDisplayRowCount]) {
		[extras->index removeFromSuperview];
		return;
	}
	if (extras->index == nil) {
		extras->index = [[_UISectionIndexView alloc] initWithFrame:CGRectZero];
		extras->index->table = self;
	}
	if (extras->index->titles != extras->indexTitles) {
		extras->index->titles = extras->indexTitles;
		[extras->index _reload];
	}
	[extras->index setBackgroundColor:[self sectionIndexBackgroundColor]];
	CGRect bounds = [self bounds];
	UIEdgeInsets insets = [self adjustedContentInset];
	[extras->index setFrame:CGRectMake(CGRectGetMaxX(bounds) - indexWidth, bounds.origin.y + insets.top, indexWidth,
	                                   MAX(bounds.size.height - insets.top - insets.bottom, 0))];
	[self addSubview:extras->index];
}

- (void)reloadSectionIndexTitles
{
	[self _extras]->indexLoaded = NO;
	[self setNeedsLayout];
}

- (id<UITableViewDataSourcePrefetching>)prefetchDataSource { return [self _extras]->prefetchDataSource; }

- (void)setPrefetchDataSource:(id<UITableViewDataSourcePrefetching>)source
{
	[self _extras]->prefetchDataSource = source;
	[self setNeedsLayout];
}

- (BOOL)isPrefetchingEnabled { return ![self _extras]->prefetchingDisabled; }
- (void)setPrefetchingEnabled:(BOOL)enabled { [self _extras]->prefetchingDisabled = !enabled; }

/* Asks for the rows within a screen above and below the visible ones. */
- (void)_prefetch
{
	_UITableExtras *extras = [self _extras];
	id<UITableViewDataSourcePrefetching> source = extras->prefetchDataSource;
	if (source == nil || extras->prefetchingDisabled)
		return;
	CGRect bounds = [self bounds];
	/* QUIRK: only a scroll the user makes prefetches.  Not documented.  Evidence:
	 * black-box observation on macOS 26.7.3 (tier 2), where neither the first layout
	 * nor an offset set by the application made a call.
	 * Test: tests/src/uikit_input_prefetch.m */
	CGPoint direction = [self _userScrollDirection];
	if (direction.y == 0)
		return;
	CGRect around = CGRectUnion(bounds, CGRectOffset(bounds, 0, direction.y * bounds.size.height));
	NSMutableSet *wanted = [NSMutableSet setWithArray:[self indexPathsForRowsInRect:around]];
	for (NSIndexPath *path in [self indexPathsForRowsInRect:bounds])
		[wanted removeObject:path];
	NSMutableSet *added = [wanted mutableCopy];
	[added minusSet:extras->prefetched ?: [NSSet set]];
	NSMutableSet *gone = [extras->prefetched mutableCopy] ?: [NSMutableSet set];
	[gone minusSet:wanted];
	for (NSIndexPath *path in [self indexPathsForRowsInRect:bounds])
		[gone removeObject:path];
	extras->prefetched = wanted;
	if ([added count] > 0)
		[source tableView:self prefetchRowsAtIndexPaths:[[added allObjects] sortedArrayUsingSelector:@selector(compare:)]];
	if ([gone count] > 0 && [source respondsToSelector:@selector(tableView:cancelPrefetchingForRowsAtIndexPaths:)])
		[source tableView:self cancelPrefetchingForRowsAtIndexPaths:[gone allObjects]];
}

- (void)_layoutLists
{
	[self _swipe];
	[self _layoutSectionIndex];
	[self _prefetch];
}

#pragma mark Drag and drop

- (_UIKitListDragDrop *)_dragDrop
{
	_UITableExtras *extras = [self _extras];
	if (extras->dragDrop == nil)
		extras->dragDrop = [[_UIKitListDragDrop alloc] initWithView:self];
	return extras->dragDrop;
}

- (id<UITableViewDragDelegate>)dragDelegate { return (id)[[self _extras]->dragDrop dragDelegate]; }
- (void)setDragDelegate:(id<UITableViewDragDelegate>)delegate { [[self _dragDrop] setDragDelegate:delegate]; }
- (id<UITableViewDropDelegate>)dropDelegate { return (id)[[self _extras]->dragDrop dropDelegate]; }
- (void)setDropDelegate:(id<UITableViewDropDelegate>)delegate { [[self _dragDrop] setDropDelegate:delegate]; }
- (BOOL)dragInteractionEnabled { return [[self _dragDrop] dragInteractionEnabled]; }
- (void)setDragInteractionEnabled:(BOOL)enabled { [[self _dragDrop] setDragInteractionEnabled:enabled]; }
- (BOOL)hasActiveDrag { return [[self _extras]->dragDrop hasActiveDrag]; }
- (BOOL)hasActiveDrop { return [[self _extras]->dragDrop hasActiveDrop]; }

@end
