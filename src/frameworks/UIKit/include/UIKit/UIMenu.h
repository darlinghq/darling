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

#ifndef UIKIT_UIMENU_H
#define UIKIT_UIMENU_H

#import <UIKit/UIMenuElement.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *UIMenuIdentifier NS_TYPED_EXTENSIBLE_ENUM;

typedef NS_OPTIONS(NSUInteger, UIMenuOptions) {
	UIMenuOptionsDisplayInline = 1 << 0,
	UIMenuOptionsDestructive = 1 << 1,
	UIMenuOptionsSingleSelection = 1 << 5,
	UIMenuOptionsDisplayAsPalette = 1 << 7,
};

@interface UIMenu : UIMenuElement
+ (UIMenu *)menuWithTitle:(NSString *)title image:(nullable UIImage *)image identifier:(nullable UIMenuIdentifier)identifier
                  options:(UIMenuOptions)options children:(NSArray<UIMenuElement *> *)children NS_REFINED_FOR_SWIFT;
+ (UIMenu *)menuWithTitle:(NSString *)title children:(NSArray<UIMenuElement *> *)children;
+ (UIMenu *)menuWithChildren:(NSArray<UIMenuElement *> *)children;
@property (nonatomic, readonly) UIMenuIdentifier identifier;
@property (nonatomic, readonly) UIMenuOptions options;
@property (nonatomic, readonly) NSArray<UIMenuElement *> *children;
@property (nonatomic, readonly) NSArray<UIMenuElement *> *selectedElements;
- (UIMenu *)menuByReplacingChildren:(NSArray<UIMenuElement *> *)newChildren;
@end

UIKIT_EXTERN UIMenuIdentifier const UIMenuApplication;
UIKIT_EXTERN UIMenuIdentifier const UIMenuFile;
UIKIT_EXTERN UIMenuIdentifier const UIMenuEdit;
UIKIT_EXTERN UIMenuIdentifier const UIMenuView;
UIKIT_EXTERN UIMenuIdentifier const UIMenuWindow;
UIKIT_EXTERN UIMenuIdentifier const UIMenuHelp;
UIKIT_EXTERN UIMenuIdentifier const UIMenuAbout;
UIKIT_EXTERN UIMenuIdentifier const UIMenuPreferences;
UIKIT_EXTERN UIMenuIdentifier const UIMenuServices;
UIKIT_EXTERN UIMenuIdentifier const UIMenuHide;
UIKIT_EXTERN UIMenuIdentifier const UIMenuQuit;
UIKIT_EXTERN UIMenuIdentifier const UIMenuNewScene;
UIKIT_EXTERN UIMenuIdentifier const UIMenuOpenRecent;
UIKIT_EXTERN UIMenuIdentifier const UIMenuClose;
UIKIT_EXTERN UIMenuIdentifier const UIMenuPrint;
UIKIT_EXTERN UIMenuIdentifier const UIMenuUndoRedo;
UIKIT_EXTERN UIMenuIdentifier const UIMenuStandardEdit;
UIKIT_EXTERN UIMenuIdentifier const UIMenuFind;
UIKIT_EXTERN UIMenuIdentifier const UIMenuReplace;
UIKIT_EXTERN UIMenuIdentifier const UIMenuShare;
UIKIT_EXTERN UIMenuIdentifier const UIMenuTextStyle;
UIKIT_EXTERN UIMenuIdentifier const UIMenuSpelling;
UIKIT_EXTERN UIMenuIdentifier const UIMenuSpellingPanel;
UIKIT_EXTERN UIMenuIdentifier const UIMenuSpellingOptions;
UIKIT_EXTERN UIMenuIdentifier const UIMenuSubstitutions;
UIKIT_EXTERN UIMenuIdentifier const UIMenuSubstitutionsPanel;
UIKIT_EXTERN UIMenuIdentifier const UIMenuSubstitutionOptions;
UIKIT_EXTERN UIMenuIdentifier const UIMenuTransformations;
UIKIT_EXTERN UIMenuIdentifier const UIMenuSpeech;
UIKIT_EXTERN UIMenuIdentifier const UIMenuLookup;
UIKIT_EXTERN UIMenuIdentifier const UIMenuLearn;
UIKIT_EXTERN UIMenuIdentifier const UIMenuFormat;
UIKIT_EXTERN UIMenuIdentifier const UIMenuFont;
UIKIT_EXTERN UIMenuIdentifier const UIMenuTextSize;
UIKIT_EXTERN UIMenuIdentifier const UIMenuTextColor;
UIKIT_EXTERN UIMenuIdentifier const UIMenuTextStylePasteboard;
UIKIT_EXTERN UIMenuIdentifier const UIMenuText;
UIKIT_EXTERN UIMenuIdentifier const UIMenuWritingDirection;
UIKIT_EXTERN UIMenuIdentifier const UIMenuAlignment;
UIKIT_EXTERN UIMenuIdentifier const UIMenuToolbar;
UIKIT_EXTERN UIMenuIdentifier const UIMenuFullscreen;
UIKIT_EXTERN UIMenuIdentifier const UIMenuMinimizeAndZoom;
UIKIT_EXTERN UIMenuIdentifier const UIMenuBringAllToFront;
UIKIT_EXTERN UIMenuIdentifier const UIMenuSidebar;
UIKIT_EXTERN UIMenuIdentifier const UIMenuRoot;
UIKIT_EXTERN UIMenuIdentifier const UIMenuAutoFill;

typedef NS_ENUM(NSInteger, UIMenuElementSize) {
	UIMenuElementSizeSmall = 0,
	UIMenuElementSizeMedium = 1,
	UIMenuElementSizeLarge = 2,
	UIMenuElementSizeAutomatic = -1,
};

FOUNDATION_EXPORT UIMenuIdentifier const UIMenuDocument;
FOUNDATION_EXPORT UIMenuIdentifier const UIMenuFindPanel;
FOUNDATION_EXPORT UIMenuIdentifier const UIMenuNewItem;
FOUNDATION_EXPORT UIMenuIdentifier const UIMenuOpen;

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIMENU_H */
