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
#import "UIKitPrivate.h"

NS_ASSUME_NONNULL_BEGIN

@interface UIButton (UIKitCoreContent)
- (nullable UILabel *)_existingTitleLabel;
- (nullable UIImageView *)_existingImageView;
- (void)_updateContent;
@end

/* The button's content, size and layout, with or without a configuration. */
void _UIKitButtonUpdate(UIButton *button) __attribute__((visibility("hidden")));
CGSize _UIKitButtonSize(UIButton *button, CGFloat width) __attribute__((visibility("hidden")));
BOOL _UIKitButtonWraps(UIButton *button) __attribute__((visibility("hidden")));
void _UIKitButtonLayout(UIButton *button) __attribute__((visibility("hidden")));
/* A touch ended inside: selection toggle and menu as primary action. */
void _UIKitButtonPrimaryAction(UIButton *button) __attribute__((visibility("hidden")));

NS_ASSUME_NONNULL_END
