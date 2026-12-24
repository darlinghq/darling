/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

#import <UIKit/UIKit.h>
#import <objc/runtime.h>

@implementation UICellConfigurationState
@end

@implementation UIViewConfigurationState
@end

@implementation UIButtonConfiguration
@end

@implementation NSDiffableDataSourceSectionSnapshotReference

- (instancetype)initWithValue:(id)value
{
	if ((self = [super init]) != nil)
		_value = value;
	return self;
}

@end

@interface DarlingUIBarActionTarget : NSObject {
	@public
	UIAction *_action;
	__unsafe_unretained UIBarButtonItem *_item;
}
@end

@implementation DarlingUIBarActionTarget
- (void)fire
{
	[_action performWithSender:_item target:nil];
}
@end

static const char barActionKey, barMenuKey;

@implementation UIBarButtonItem (UIBarButtonItemActions)

- (UIAction *)primaryAction
{
	DarlingUIBarActionTarget *trampoline = objc_getAssociatedObject(self, &barActionKey);
	return trampoline != nil ? trampoline->_action : nil;
}

- (void)setPrimaryAction:(UIAction *)action
{
	DarlingUIBarActionTarget *trampoline = nil;
	if (action != nil) {
		trampoline = [[DarlingUIBarActionTarget alloc] init];
		trampoline->_action = [action copy];
		trampoline->_item = self;
	}
	objc_setAssociatedObject(self, &barActionKey, trampoline, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	self.target = trampoline;
	self.action = trampoline != nil ? @selector(fire) : NULL;
}

- (UIMenu *)menu
{
	return objc_getAssociatedObject(self, &barMenuKey);
}

- (void)setMenu:(UIMenu *)menu
{
	objc_setAssociatedObject(self, &barMenuKey, menu, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

@end

@implementation UIView (UIViewFocusEnvironment)

- (id<UIFocusEnvironment>)parentFocusEnvironment
{
	return (id<UIFocusEnvironment>)self.nextResponder;
}

@end

@implementation UIViewController (UIViewControllerFocusEnvironment)

- (id<UIFocusEnvironment>)parentFocusEnvironment
{
	id next = self.nextResponder;
	return [next conformsToProtocol:@protocol(UIFocusEnvironment)] ? next : nil;
}

@end

@implementation UIFocusSystem
@end

@implementation UIView (UIViewPopoverSourceItem)

- (CGRect)frameInView:(UIView *)referenceView
{
	return [self convertRect:self.bounds toView:referenceView];
}

@end

@implementation UIBarButtonItem (UIBarButtonItemPopoverSourceItem)

- (CGRect)frameInView:(UIView *)referenceView
{
	UIView *view = self.customView;
	return view != nil ? [view convertRect:view.bounds toView:referenceView] : CGRectNull;
}

@end

@implementation UIPointerStyle (UIPointerStyleSwift)

/* The pointer keeps its native shape on a Mac, so the effect and shape are not used. */
+ (instancetype)styleWithDarlingEffect:(id)effect shape:(id)shape
{
	return [self systemPointerStyle];
}

@end

@implementation UIZoomTransitionOptions

- (id)copyWithZone:(NSZone *)zone
{
	UIZoomTransitionOptions *copy = [[[self class] alloc] init];
	copy.dimmingColor = _dimmingColor;
	return copy;
}

@end

@implementation UIZoomTransitionSourceViewProviderContext
@end

@implementation UIViewControllerTransition

+ (instancetype)darlingZoom
{
	return [[self alloc] init];
}

@end

static const char preferredTransitionKey;

@implementation UIViewController (UIViewControllerPreferredTransition)

- (UIViewControllerTransition *)preferredTransition
{
	return objc_getAssociatedObject(self, &preferredTransitionKey);
}

- (void)setPreferredTransition:(UIViewControllerTransition *)transition
{
	objc_setAssociatedObject(self, &preferredTransitionKey, transition, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end
