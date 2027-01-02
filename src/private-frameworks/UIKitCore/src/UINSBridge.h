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
/* What the AppKit side of UIKitCore (UINSToolbar.m) asks of the UIKit side.
 * AppKit and UIKit declare classes of the same names, so no file imports
 * both; this header imports neither. */
#ifndef UIKITCORE_UINSBRIDGE_H
#define UIKITCORE_UINSBRIDGE_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

@class CALayer, UIMHMenuItem;

#define UINS_PRIVATE __attribute__((visibility("hidden")))

NS_ASSUME_NONNULL_BEGIN

UINS_PRIVATE FOUNDATION_EXPORT NSString * _Nullable _UIKitBarItemTitle(id item);
UINS_PRIVATE FOUNDATION_EXPORT CGImageRef _Nullable _UIKitBarItemImage(id item);
UINS_PRIVATE FOUNDATION_EXPORT BOOL _UIKitBarItemEnabled(id item);
UINS_PRIVATE FOUNDATION_EXPORT void _UIKitBarItemPerform(id item);
UINS_PRIVATE FOUNDATION_EXPORT CALayer *_UIKitViewLayer(id view);
UINS_PRIVATE FOUNDATION_EXPORT CGSize _UIKitViewSize(id view);
UINS_PRIVATE FOUNDATION_EXPORT void _UIKitViewClicked(id view);
UINS_PRIVATE FOUNDATION_EXPORT NSArray<UIMHMenuItem *> *_UIKitMenuElementItems(NSArray *elements);

NS_ASSUME_NONNULL_END

#endif
