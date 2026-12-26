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

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

/* The color of the name in the bundle's asset catalog (the main bundle's for
 * nil); nil if it has none.  A color with a dark value is dynamic. */
UIColor * _Nullable _UIKitCatalogColor(NSString *name, NSBundle * _Nullable bundle) __attribute__((visibility("hidden")));

/* The image of the name in the bundle's asset catalog for the traits' style
 * and scale (the current traits for nil); nil if it has none.  Its imageAsset
 * gives the image for other traits. */
UIImage * _Nullable _UIKitCatalogImage(NSString *name, NSBundle * _Nullable bundle,
                                       UITraitCollection * _Nullable traits) __attribute__((visibility("hidden")));

/* The catalog asset an image came from, if it came from a catalog. */
UIImageAsset * _Nullable _UIKitCatalogImageAssetOf(UIImage *image) __attribute__((visibility("hidden")));

/* The image, derived from one that came from a catalog, keeping its asset. */
UIImage *_UIKitImageKeepingCatalogAsset(UIImage *image, UIImage *source) __attribute__((visibility("hidden")));

NS_ASSUME_NONNULL_END
