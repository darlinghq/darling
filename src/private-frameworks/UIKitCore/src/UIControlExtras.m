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
/* Content alignment, event handler enumeration, tooltips and the control's
 * own context menu. */
#import "UIKitPrivate.h"
#import <UIKit/UIControlExtras.h>
#import <UIKit/UIViewExtras.h>
#import <objc/runtime.h>

static const char menuKey, primaryKey;

@implementation UIControl (UIKitCoreExtras)

- (BOOL)isContextMenuInteractionEnabled { return objc_getAssociatedObject(self, &menuKey) != nil; }
- (UIContextMenuInteraction *)contextMenuInteraction { return objc_getAssociatedObject(self, &menuKey); }
- (void)setContextMenuInteractionEnabled:(BOOL)enabled
{
	UIContextMenuInteraction *interaction = [self contextMenuInteraction];
	if (enabled && interaction == nil) {
		interaction = [[UIContextMenuInteraction alloc] initWithDelegate:(id<UIContextMenuInteractionDelegate>)self];
		[self addInteraction:interaction];
		objc_setAssociatedObject(self, &menuKey, interaction, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	} else if (!enabled && interaction != nil) {
		[self removeInteraction:interaction];
		objc_setAssociatedObject(self, &menuKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
}

- (BOOL)showsMenuAsPrimaryAction { return [objc_getAssociatedObject(self, &primaryKey) boolValue]; }
- (void)setShowsMenuAsPrimaryAction:(BOOL)value
{
	objc_setAssociatedObject(self, &primaryKey, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (CGPoint)menuAttachmentPointForConfiguration:(UIContextMenuConfiguration *)configuration
{
	CGRect bounds = [self bounds];
	return CGPointMake(CGRectGetMinX(bounds), CGRectGetMaxY(bounds));
}

/* The control supplies no menu of its own; subclasses override. */
- (UIContextMenuConfiguration *)contextMenuInteraction:(UIContextMenuInteraction *)interaction configurationForMenuAtLocation:(CGPoint)location
{
	return nil;
}
- (UITargetedPreview *)contextMenuInteraction:(UIContextMenuInteraction *)interaction previewForHighlightingMenuWithConfiguration:(UIContextMenuConfiguration *)configuration
{
	return nil;
}
- (UITargetedPreview *)contextMenuInteraction:(UIContextMenuInteraction *)interaction previewForDismissingMenuWithConfiguration:(UIContextMenuConfiguration *)configuration
{
	return nil;
}
- (void)contextMenuInteraction:(UIContextMenuInteraction *)interaction willDisplayMenuForConfiguration:(UIContextMenuConfiguration *)configuration animator:(id)animator {}
- (void)contextMenuInteraction:(UIContextMenuInteraction *)interaction willEndForConfiguration:(UIContextMenuConfiguration *)configuration animator:(id)animator {}

@end
