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
/*
 * Drag and drop of table rows and collection items.  A drag interaction on the
 * view asks the drag delegate for the items of the row under the pointer; a
 * drop interaction offers sessions to the drop delegate with a coordinator.
 * Drag previews are not drawn and a placeholder shows no row of its own.
 */
#import "UIKitListDragDrop.h"

@interface _UIKitListDropItem : NSObject <UITableViewDropItem, UICollectionViewDropItem> {
@public
	UIDragItem *item;
	NSIndexPath *source;
	CGSize size;
}
@end

@implementation _UIKitListDropItem
- (UIDragItem *)dragItem { return item; }
- (NSIndexPath *)sourceIndexPath { return source; }
- (CGSize)previewSize { return size; }
@end

/* Drop animations finish at once. */
@interface _UIKitListDragAnimator : NSObject <UIDragAnimating>
@end

@implementation _UIKitListDragAnimator
- (void)addAnimations:(void (^)(void))animations { [UIView animateWithDuration:0.2 animations:animations]; }
- (void)addCompletion:(void (^)(NSInteger))completion
{
	dispatch_async(dispatch_get_main_queue(), ^{
		completion(0);
	});
}
@end

@interface _UIKitListPlaceholderContext : _UIKitListDragAnimator <UITableViewDropPlaceholderContext, UICollectionViewDropPlaceholderContext> {
@public
	UIDragItem *item;
	NSIndexPath *path;
	__weak UIScrollView *view;
	BOOL done;
}
@end

@implementation _UIKitListPlaceholderContext

- (UIDragItem *)dragItem { return item; }

- (BOOL)commitInsertionWithDataSourceUpdates:(void (NS_NOESCAPE ^)(NSIndexPath *))updates
{
	if (done || view == nil || path == nil)
		return NO;
	done = YES;
	updates(path);
	if ([view isKindOfClass:[UITableView class]])
		[(UITableView *)view insertRowsAtIndexPaths:@[path] withRowAnimation:UITableViewRowAnimationAutomatic];
	else
		[(UICollectionView *)view insertItemsAtIndexPaths:@[path]];
	return YES;
}

- (BOOL)deletePlaceholder
{
	if (done)
		return NO;
	done = YES;
	return YES;
}

- (void)setNeedsCellUpdate {}

@end

@interface _UIKitListDropCoordinator : NSObject <UITableViewDropCoordinator, UICollectionViewDropCoordinator> {
@public
	NSArray<_UIKitListDropItem *> *items;
	NSIndexPath *destination;
	UIDropProposal *proposal;
	id<UIDropSession> session;
	__weak UIScrollView *view;
}
@end

@implementation _UIKitListDropCoordinator

- (NSArray *)items { return items; }
- (NSIndexPath *)destinationIndexPath { return destination; }
- (id)proposal { return proposal; }
- (id<UIDropSession>)session { return session; }

- (id)dropItem:(UIDragItem *)item toPlaceholder:(id)placeholder
{
	_UIKitListPlaceholderContext *context = [[_UIKitListPlaceholderContext alloc] init];
	context->item = item;
	context->view = view;
	context->path = [placeholder _insertionIndexPath];
	return context;
}

- (id<UIDragAnimating>)dropItem:(UIDragItem *)item toRowAtIndexPath:(NSIndexPath *)path { return [[_UIKitListDragAnimator alloc] init]; }
- (id<UIDragAnimating>)dropItem:(UIDragItem *)item toItemAtIndexPath:(NSIndexPath *)path { return [[_UIKitListDragAnimator alloc] init]; }
- (id<UIDragAnimating>)dropItem:(UIDragItem *)item intoRowAtIndexPath:(NSIndexPath *)path rect:(CGRect)rect { return [[_UIKitListDragAnimator alloc] init]; }
- (id<UIDragAnimating>)dropItem:(UIDragItem *)item intoItemAtIndexPath:(NSIndexPath *)path rect:(CGRect)rect { return [[_UIKitListDragAnimator alloc] init]; }
- (id<UIDragAnimating>)dropItem:(UIDragItem *)item toTarget:(UIDragPreviewTarget *)target { return [[_UIKitListDragAnimator alloc] init]; }

@end

@implementation UITableViewDropProposal {
	UITableViewDropIntent _intent;
}

- (instancetype)initWithDropOperation:(UIDropOperation)operation intent:(UITableViewDropIntent)intent
{
	if ((self = [super initWithDropOperation:operation]))
		_intent = intent;
	return self;
}

- (UITableViewDropIntent)intent { return _intent; }

@end

@implementation UITableViewPlaceholder {
	NSIndexPath *_insertionIndexPath;
}

@synthesize cellUpdateHandler = _cellUpdateHandler;

- (instancetype)initWithInsertionIndexPath:(NSIndexPath *)path reuseIdentifier:(NSString *)identifier rowHeight:(CGFloat)height
{
	if ((self = [super init]))
		_insertionIndexPath = [path copy];
	return self;
}

- (NSIndexPath *)_insertionIndexPath { return _insertionIndexPath; }

@end

@implementation UITableViewDropPlaceholder

@synthesize previewParametersProvider = _previewParametersProvider;

@end

@implementation UICollectionViewDropProposal {
	UICollectionViewDropIntent _intent;
}

- (instancetype)initWithDropOperation:(UIDropOperation)operation intent:(UICollectionViewDropIntent)intent
{
	if ((self = [super initWithDropOperation:operation]))
		_intent = intent;
	return self;
}

- (UICollectionViewDropIntent)intent { return _intent; }

@end

@implementation UICollectionViewPlaceholder {
	NSIndexPath *_insertionIndexPath;
}

@synthesize cellUpdateHandler = _cellUpdateHandler;

- (instancetype)initWithInsertionIndexPath:(NSIndexPath *)path reuseIdentifier:(NSString *)identifier
{
	if ((self = [super init]))
		_insertionIndexPath = [path copy];
	return self;
}

- (NSIndexPath *)_insertionIndexPath { return _insertionIndexPath; }

@end

@implementation UICollectionViewDropPlaceholder

@synthesize previewParametersProvider = _previewParametersProvider;

@end

@implementation _UIKitListDragDrop {
	__weak UIScrollView *_view;
	UIDragInteraction *_drag;
	UIDropInteraction *_drop;
	NSMapTable<UIDragItem *, NSIndexPath *> *_sources;
	UIDropProposal *_proposal;
	BOOL _disabled, _dragging, _dropping;
}

@synthesize dragDelegate = _dragDelegate, dropDelegate = _dropDelegate;

- (instancetype)initWithView:(UIScrollView *)view
{
	if ((self = [super init])) {
		_view = view;
		_sources = [NSMapTable strongToStrongObjectsMapTable];
	}
	return self;
}

- (BOOL)hasActiveDrag { return _dragging; }
- (BOOL)hasActiveDrop { return _dropping; }
- (BOOL)dragInteractionEnabled { return !_disabled; }

- (void)setDragInteractionEnabled:(BOOL)enabled
{
	_disabled = !enabled;
	[_drag setEnabled:enabled];
}

- (void)setDragDelegate:(id)delegate
{
	_dragDelegate = delegate;
	if (delegate != nil && _drag == nil) {
		_drag = [[UIDragInteraction alloc] initWithDelegate:self];
		[_drag setEnabled:!_disabled];
		[_view addInteraction:_drag];
	}
}

- (void)setDropDelegate:(id)delegate
{
	_dropDelegate = delegate;
	if (delegate != nil && _drop == nil) {
		_drop = [[UIDropInteraction alloc] initWithDelegate:self];
		[_view addInteraction:_drop];
	}
}

- (BOOL)_isTable { return [_view isKindOfClass:[UITableView class]]; }

- (NSIndexPath *)_pathAt:(CGPoint)point
{
	if ([self _isTable])
		return [(UITableView *)_view indexPathForRowAtPoint:point];
	return [(UICollectionView *)_view indexPathForItemAtPoint:point];
}

#pragma mark Dragging

- (NSArray<UIDragItem *> *)dragInteraction:(UIDragInteraction *)interaction itemsForBeginningSession:(id<UIDragSession>)session
{
	UIScrollView *view = _view;
	id delegate = _dragDelegate;
	NSIndexPath *path = [self _pathAt:[session locationInView:view]];
	if (path == nil)
		return @[];
	NSArray<UIDragItem *> *items = nil;
	if ([self _isTable])
		items = [delegate tableView:(UITableView *)view itemsForBeginningDragSession:session atIndexPath:path];
	else
		items = [delegate collectionView:(UICollectionView *)view itemsForBeginningDragSession:session atIndexPath:path];
	[_sources removeAllObjects];
	for (UIDragItem *item in items)
		[_sources setObject:path forKey:item];
	return items ?: @[];
}

- (void)dragInteraction:(UIDragInteraction *)interaction sessionWillBegin:(id<UIDragSession>)session
{
	_dragging = YES;
	id delegate = _dragDelegate;
	if ([self _isTable]) {
		for (UIDragItem *item in _sources)
			[[(UITableView *)_view cellForRowAtIndexPath:[_sources objectForKey:item]] dragStateDidChange:UITableViewCellDragStateDragging];
		if ([delegate respondsToSelector:@selector(tableView:dragSessionWillBegin:)])
			[delegate tableView:(UITableView *)_view dragSessionWillBegin:session];
	} else {
		for (UIDragItem *item in _sources)
			[[(UICollectionView *)_view cellForItemAtIndexPath:[_sources objectForKey:item]] dragStateDidChange:UICollectionViewCellDragStateDragging];
		if ([delegate respondsToSelector:@selector(collectionView:dragSessionWillBegin:)])
			[delegate collectionView:(UICollectionView *)_view dragSessionWillBegin:session];
	}
}

- (void)dragInteraction:(UIDragInteraction *)interaction session:(id<UIDragSession>)session
      didEndWithOperation:(UIDropOperation)operation
{
	_dragging = NO;
	id delegate = _dragDelegate;
	if ([self _isTable]) {
		for (UIDragItem *item in _sources)
			[[(UITableView *)_view cellForRowAtIndexPath:[_sources objectForKey:item]] dragStateDidChange:UITableViewCellDragStateNone];
		if ([delegate respondsToSelector:@selector(tableView:dragSessionDidEnd:)])
			[delegate tableView:(UITableView *)_view dragSessionDidEnd:session];
	} else {
		for (UIDragItem *item in _sources)
			[[(UICollectionView *)_view cellForItemAtIndexPath:[_sources objectForKey:item]] dragStateDidChange:UICollectionViewCellDragStateNone];
		if ([delegate respondsToSelector:@selector(collectionView:dragSessionDidEnd:)])
			[delegate collectionView:(UICollectionView *)_view dragSessionDidEnd:session];
	}
	[_sources removeAllObjects];
}

#pragma mark Dropping

- (BOOL)dropInteraction:(UIDropInteraction *)interaction canHandleSession:(id<UIDropSession>)session
{
	id delegate = _dropDelegate;
	if ([self _isTable])
		return ![delegate respondsToSelector:@selector(tableView:canHandleDropSession:)]
			|| [delegate tableView:(UITableView *)_view canHandleDropSession:session];
	return ![delegate respondsToSelector:@selector(collectionView:canHandleDropSession:)]
		|| [delegate collectionView:(UICollectionView *)_view canHandleDropSession:session];
}

#define UIKIT_FORWARD_SESSION(interactionName, tableName, collectionName) \
	- (void)dropInteraction:(UIDropInteraction *)interaction interactionName:(id<UIDropSession>)session \
	{ \
		id delegate = _dropDelegate; \
		if ([self _isTable]) { \
			if ([delegate respondsToSelector:@selector(tableView:tableName:)]) \
				[delegate tableView:(UITableView *)_view tableName:session]; \
		} else if ([delegate respondsToSelector:@selector(collectionView:collectionName:)]) { \
			[delegate collectionView:(UICollectionView *)_view collectionName:session]; \
		} \
	}

UIKIT_FORWARD_SESSION(sessionDidEnter, dropSessionDidEnter, dropSessionDidEnter)
UIKIT_FORWARD_SESSION(sessionDidExit, dropSessionDidExit, dropSessionDidExit)

- (UIDropProposal *)dropInteraction:(UIDropInteraction *)interaction sessionDidUpdate:(id<UIDropSession>)session
{
	id delegate = _dropDelegate;
	UIScrollView *view = _view;
	NSIndexPath *path = [self _pathAt:[session locationInView:view]];
	_dropping = YES;
	_proposal = nil;
	if ([self _isTable]) {
		if ([delegate respondsToSelector:@selector(tableView:dropSessionDidUpdate:withDestinationIndexPath:)])
			_proposal = [delegate tableView:(UITableView *)view dropSessionDidUpdate:session withDestinationIndexPath:path];
	} else if ([delegate respondsToSelector:@selector(collectionView:dropSessionDidUpdate:withDestinationIndexPath:)]) {
		_proposal = [delegate collectionView:(UICollectionView *)view dropSessionDidUpdate:session withDestinationIndexPath:path];
	}
	return _proposal ?: [[UIDropProposal alloc] initWithDropOperation:UIDropOperationCopy];
}

- (void)dropInteraction:(UIDropInteraction *)interaction performDrop:(id<UIDropSession>)session
{
	UIScrollView *view = _view;
	id delegate = _dropDelegate;
	_UIKitListDropCoordinator *coordinator = [[_UIKitListDropCoordinator alloc] init];
	coordinator->view = view;
	coordinator->session = session;
	coordinator->destination = [self _pathAt:[session locationInView:view]];
	coordinator->proposal = _proposal ?: [[UIDropProposal alloc] initWithDropOperation:UIDropOperationCopy];
	NSMutableArray *items = [NSMutableArray array];
	for (UIDragItem *item in [session items]) {
		_UIKitListDropItem *each = [[_UIKitListDropItem alloc] init];
		each->item = item;
		/* Only a drag from this view has a source path. */
		each->source = [_sources objectForKey:item];
		[items addObject:each];
	}
	coordinator->items = items;
	if ([self _isTable])
		[delegate tableView:(UITableView *)view performDropWithCoordinator:coordinator];
	else
		[delegate collectionView:(UICollectionView *)view performDropWithCoordinator:coordinator];
}

- (void)dropInteraction:(UIDropInteraction *)interaction sessionDidEnd:(id<UIDropSession>)session
{
	id delegate = _dropDelegate;
	_dropping = NO;
	_proposal = nil;
	if ([self _isTable]) {
		if ([delegate respondsToSelector:@selector(tableView:dropSessionDidEnd:)])
			[delegate tableView:(UITableView *)_view dropSessionDidEnd:session];
	} else if ([delegate respondsToSelector:@selector(collectionView:dropSessionDidEnd:)]) {
		[delegate collectionView:(UICollectionView *)_view dropSessionDidEnd:session];
	}
}

@end
