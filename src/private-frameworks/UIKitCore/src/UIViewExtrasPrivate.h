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

/* Whether the view's effective tint adjustment mode is dimmed. */
BOOL _UIKitViewTintIsDimmed(UIView *view) __attribute__((visibility("hidden")));
/* The gray of the same lightness. */
UIColor *_UIKitDimmedColor(UIColor *color) __attribute__((visibility("hidden")));
/* traits with the content size category clamped to the view's limits. */
UITraitCollection *_UIKitViewLimitedTraits(UIView *view, UITraitCollection *traits) __attribute__((visibility("hidden")));
/* The view's layer tree rendered into a UIKit (top-left origin) context. */
void _UIKitRenderView(UIView *view, CGContextRef context) __attribute__((visibility("hidden")));

NS_ASSUME_NONNULL_END
