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
#ifndef UIKIT_UICONTROLEXTRAS_H
#define UIKIT_UICONTROLEXTRAS_H

#import <UIKit/UIKitMemberAdditions.h>
#import <UIKit/UIControl.h>
#import <UIKit/UIAction.h>
#import <UIKit/UIContextMenuInteraction.h>
#import <UIKit/UIToolTipInteraction.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIControl (UIKitCoreExtras)
@property (nullable, nonatomic, readonly, strong) UIContextMenuInteraction *contextMenuInteraction;
@property (nonatomic, getter=isContextMenuInteractionEnabled) BOOL contextMenuInteractionEnabled;
@property (nonatomic) BOOL showsMenuAsPrimaryAction;

- (CGPoint)menuAttachmentPointForConfiguration:(UIContextMenuConfiguration *)configuration;

/* The control is the delegate of its own context menu interaction. */
- (nullable UIContextMenuConfiguration *)contextMenuInteraction:(UIContextMenuInteraction *)interaction
                                  configurationForMenuAtLocation:(CGPoint)location;
- (nullable UITargetedPreview *)contextMenuInteraction:(UIContextMenuInteraction *)interaction
          previewForHighlightingMenuWithConfiguration:(UIContextMenuConfiguration *)configuration;
- (nullable UITargetedPreview *)contextMenuInteraction:(UIContextMenuInteraction *)interaction
              previewForDismissingMenuWithConfiguration:(UIContextMenuConfiguration *)configuration;
- (void)contextMenuInteraction:(UIContextMenuInteraction *)interaction
 willDisplayMenuForConfiguration:(UIContextMenuConfiguration *)configuration
                      animator:(nullable id)animator;
- (void)contextMenuInteraction:(UIContextMenuInteraction *)interaction
       willEndForConfiguration:(UIContextMenuConfiguration *)configuration animator:(nullable id)animator;
@end

NS_ASSUME_NONNULL_END

#endif
