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

@implementation NSDiffableDataSourceSectionSnapshotReference

- (instancetype)initWithValue:(id)value
{
	if ((self = [super init]) != nil)
		_value = value;
	return self;
}

@end

@implementation UIView (UIPopoverSourceItem)

- (CGRect)frameInView:(UIView *)referenceView
{
	return [self convertRect:self.bounds toView:referenceView];
}

@end

@implementation UIBarButtonItem (UIPopoverSourceItem)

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

