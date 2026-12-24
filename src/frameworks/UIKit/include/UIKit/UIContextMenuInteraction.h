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

#ifndef UIKIT_UICONTEXTMENUINTERACTION_H
#define UIKIT_UICONTEXTMENUINTERACTION_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIInteraction.h>

NS_ASSUME_NONNULL_BEGIN

@class UIContextMenuInteraction, UIContextMenuConfiguration, UIViewController, UIMenu, UIMenuElement;

typedef UIViewController * _Nullable (^UIContextMenuContentPreviewProvider)(void);
typedef UIMenu * _Nullable (^UIContextMenuActionProvider)(NSArray<UIMenuElement *> *suggestedActions);

@protocol UIContextMenuInteractionDelegate <NSObject>
- (nullable UIContextMenuConfiguration *)contextMenuInteraction:(UIContextMenuInteraction *)interaction
	configurationForMenuAtLocation:(CGPoint)location;
@optional
- (void)contextMenuInteraction:(UIContextMenuInteraction *)interaction
	willDisplayMenuForConfiguration:(UIContextMenuConfiguration *)configuration animator:(nullable id)animator;
- (void)contextMenuInteraction:(UIContextMenuInteraction *)interaction
	willEndForConfiguration:(UIContextMenuConfiguration *)configuration animator:(nullable id)animator;
@end

@interface UIContextMenuConfiguration : NSObject
+ (instancetype)configurationWithIdentifier:(nullable id<NSCopying>)identifier
	previewProvider:(nullable UIContextMenuContentPreviewProvider)previewProvider
	actionProvider:(nullable UIContextMenuActionProvider)actionProvider;
@property (nonatomic, readonly) id<NSCopying> identifier;
@end

@interface UIContextMenuInteraction : NSObject <UIInteraction>
- (instancetype)initWithDelegate:(id<UIContextMenuInteractionDelegate>)delegate;
@property (nonatomic, readonly, weak, nullable) id<UIContextMenuInteractionDelegate> delegate;
- (CGPoint)locationInView:(nullable UIView *)view;
- (void)dismissMenu;
@end

typedef NS_ENUM(NSInteger, UIContextMenuInteractionAppearance) {
	UIContextMenuInteractionAppearanceUnknown = 0,
	UIContextMenuInteractionAppearanceRich = 1,
	UIContextMenuInteractionAppearanceCompact = 2,
};

typedef NS_ENUM(NSInteger, UIContextMenuInteractionCommitStyle) {
	UIContextMenuInteractionCommitStyleDismiss = 0,
	UIContextMenuInteractionCommitStylePop = 1,
};

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UICONTEXTMENUINTERACTION_H */
