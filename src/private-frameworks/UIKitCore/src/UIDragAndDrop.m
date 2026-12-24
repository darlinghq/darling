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
 * Drag and drop within the application.  A drag starts when the pointer drags
 * a view with a UIDragInteraction; the views under it with a UIDropInteraction
 * are offered the session and the one below the pointer at release takes it.
 */

#import "UIKitPrivate.h"

@interface _UIKitDragSession : NSObject <UIDragSession, UIDropSession> {
@public
	NSArray<UIDragItem *> *items;
	UIWindow *window;
	CGPoint location;           /* window coordinates */
}
@property (nullable, nonatomic, strong) id localContext;
@end

@implementation _UIKitDragSession

- (NSArray<UIDragItem *> *)items { return items; }
- (CGPoint)locationInView:(UIView *)view { return [view convertPoint:location fromView:window]; }
- (BOOL)allowsMoveOperation { return YES; }
- (id<UIDragSession>)localDragSession { return self; }

- (BOOL)hasItemsConformingToTypeIdentifiers:(NSArray<NSString *> *)types
{
	for (UIDragItem *item in items)
		for (NSString *type in types)
			if ([[item itemProvider] hasItemConformingToTypeIdentifier:type])
				return YES;
	return NO;
}

- (BOOL)canLoadObjectsOfClass:(Class<NSItemProviderReading>)cls
{
	for (UIDragItem *item in items)
		if ([[item itemProvider] canLoadObjectOfClass:cls])
			return YES;
	return NO;
}

- (NSProgress *)loadObjectsOfClass:(Class<NSItemProviderReading>)cls
                        completion:(void (^)(NSArray<__kindof id<NSItemProviderReading>> *))completion
{
	NSMutableArray *objects = [NSMutableArray array];
	dispatch_group_t group = dispatch_group_create();
	NSProgress *progress = [NSProgress progressWithTotalUnitCount:(int64_t)[items count]];
	for (UIDragItem *item in items) {
		if (![[item itemProvider] canLoadObjectOfClass:cls])
			continue;
		dispatch_group_enter(group);
		[[item itemProvider] loadObjectOfClass:cls completionHandler:^(id object, NSError *error) {
			dispatch_async(dispatch_get_main_queue(), ^{
				if (object != nil)
					[objects addObject:object];
				dispatch_group_leave(group);
			});
		}];
	}
	dispatch_group_notify(group, dispatch_get_main_queue(), ^{
		[progress setCompletedUnitCount:[progress totalUnitCount]];
		completion(objects);
	});
	return progress;
}

@end

@implementation UIDragItem {
	NSItemProvider *_itemProvider;
}

@synthesize localObject = _localObject;

- (instancetype)initWithItemProvider:(NSItemProvider *)provider
{
	if ((self = [super init]))
		_itemProvider = provider;
	return self;
}

- (NSItemProvider *)itemProvider { return _itemProvider; }

@end

@implementation UIDropProposal {
	UIDropOperation _operation;
}

@synthesize prefersFullSizePreview = _prefersFullSizePreview;

- (instancetype)initWithDropOperation:(UIDropOperation)operation
{
	if ((self = [super init]))
		_operation = operation;
	return self;
}

- (UIDropOperation)operation { return _operation; }
- (id)copyWithZone:(NSZone *)zone { return self; }

@end

@implementation UIDropInteraction {
	__weak UIView *_view;
	__weak id<UIDropInteractionDelegate> _delegate;
}

- (instancetype)initWithDelegate:(id<UIDropInteractionDelegate>)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}

- (id<UIDropInteractionDelegate>)delegate { return _delegate; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }

@end

/* The first drop interaction, from the view under the point up, that can
 * handle the session. */
static UIDropInteraction *dropAt(_UIKitDragSession *session)
{
	UIWindow *window = session->window;
	UIView *hit = [window hitTest:[window convertPoint:session->location fromView:nil] withEvent:nil];
	for (UIView *view = hit; view != nil; view = [view superview]) {
		for (id<UIInteraction> each in [view interactions]) {
			if (![each isKindOfClass:[UIDropInteraction class]])
				continue;
			UIDropInteraction *drop = (UIDropInteraction *)each;
			id<UIDropInteractionDelegate> delegate = [drop delegate];
			if (![delegate respondsToSelector:@selector(dropInteraction:canHandleSession:)]
			    || [delegate dropInteraction:drop canHandleSession:session])
				return drop;
		}
	}
	return nil;
}

@implementation UIDragInteraction {
	__weak UIView *_view;
	__weak id<UIDragInteractionDelegate> _delegate;
	UIPanGestureRecognizer *_pan;
	_UIKitDragSession *_session;
	UIDropInteraction *_over;
	UIDropOperation _operation;
}

+ (BOOL)isEnabledByDefault { return YES; }

- (instancetype)initWithDelegate:(id<UIDragInteractionDelegate>)delegate
{
	if ((self = [super init])) {
		_delegate = delegate;
		_pan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(_dragged:)];
	}
	return self;
}

- (id<UIDragInteractionDelegate>)delegate { return _delegate; }
- (BOOL)isEnabled { return [_pan isEnabled]; }
- (void)setEnabled:(BOOL)enabled { [_pan setEnabled:enabled]; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view { [_view removeGestureRecognizer:_pan]; }

- (void)didMoveToView:(UIView *)view
{
	_view = view;
	[view addGestureRecognizer:_pan];
}

- (void)_track
{
	UIDropInteraction *drop = dropAt(_session);
	if (drop != _over) {
		if ([[_over delegate] respondsToSelector:@selector(dropInteraction:sessionDidExit:)])
			[[_over delegate] dropInteraction:_over sessionDidExit:_session];
		_over = drop;
		if ([[drop delegate] respondsToSelector:@selector(dropInteraction:sessionDidEnter:)])
			[[drop delegate] dropInteraction:drop sessionDidEnter:_session];
	}
	_operation = UIDropOperationCancel;
	if ([[drop delegate] respondsToSelector:@selector(dropInteraction:sessionDidUpdate:)])
		_operation = [[[drop delegate] dropInteraction:drop sessionDidUpdate:_session] operation];
}

- (void)_dragged:(UIPanGestureRecognizer *)pan
{
	id<UIDragInteractionDelegate> delegate = _delegate;
	if ([pan state] == UIGestureRecognizerStateBegan) {
		_session = [[_UIKitDragSession alloc] init];
		_session->window = [_view window];
		_session->location = [pan locationInView:nil];
		_session->items = [delegate dragInteraction:self itemsForBeginningSession:_session];
		if ([_session->items count] == 0) {
			_session = nil;
			return;
		}
		if ([delegate respondsToSelector:@selector(dragInteraction:sessionWillBegin:)])
			[delegate dragInteraction:self sessionWillBegin:_session];
	}
	if (_session == nil)
		return;
	_session->location = [pan locationInView:nil];
	if ([pan state] != UIGestureRecognizerStateCancelled) {
		[self _track];
		if ([delegate respondsToSelector:@selector(dragInteraction:sessionDidMove:)])
			[delegate dragInteraction:self sessionDidMove:_session];
	}
	if ([pan state] != UIGestureRecognizerStateEnded && [pan state] != UIGestureRecognizerStateCancelled)
		return;
	UIDropOperation operation = [pan state] == UIGestureRecognizerStateEnded ? _operation : UIDropOperationCancel;
	BOOL dropped = operation == UIDropOperationCopy || operation == UIDropOperationMove;
	id<UIDropInteractionDelegate> target = [_over delegate];
	if ([delegate respondsToSelector:@selector(dragInteraction:session:willEndWithOperation:)])
		[delegate dragInteraction:self session:_session willEndWithOperation:operation];
	if (dropped && [target respondsToSelector:@selector(dropInteraction:performDrop:)])
		[target dropInteraction:_over performDrop:_session];
	if (dropped && [target respondsToSelector:@selector(dropInteraction:concludeDrop:)])
		[target dropInteraction:_over concludeDrop:_session];
	if ([target respondsToSelector:@selector(dropInteraction:sessionDidEnd:)])
		[target dropInteraction:_over sessionDidEnd:_session];
	if ([delegate respondsToSelector:@selector(dragInteraction:session:didEndWithOperation:)])
		[delegate dragInteraction:self session:_session didEndWithOperation:operation];
	_session = nil;
	_over = nil;
}

@end
