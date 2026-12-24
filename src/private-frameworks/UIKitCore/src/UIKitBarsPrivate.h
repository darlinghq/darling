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
#ifndef UIKIT_UIKITBARSPRIVATE_H
#define UIKIT_UIKITBARSPRIVATE_H

#import "UIKitPrivate.h"

@interface UIBarItem (UIKitCoreChanged)
- (void)_changed;
@end

@interface UIBarButtonItem (UIKitCoreBars)
/* Colours the item's view as the bar's appearance says, under the item's own
 * settings. */
- (void)_styleView:(UIView *)view appearance:(nullable UIBarButtonItemAppearance *)appearance;
/* The image a system item is drawn with; nil for those shown as text. */
- (nullable UIImage *)_systemImage;
- (NSInteger)_systemItem;
- (void)_setSystemItem:(NSInteger)item;
/* Runs the primary action, else the target's action, else shows the menu. */
- (void)_activateFromView:(nullable UIView *)view;
@end

@interface UINavigationBar (UIKitCoreBars)
/* The height the bar's items need. */
- (CGFloat)_contentHeight;
@end

/* Shows a menu below a view. */
FOUNDATION_EXPORT void _UIKitShowBarMenu(UIMenu * _Nonnull menu, UIView * _Nullable view) __attribute__((visibility("hidden")));

#endif
