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
#import <UIKit/UIImageExtras.h>

/* Draws a resizable image's caps and middle into rect; NO when the image is
 * not resizable. */
// An image with the given pixels, scale and orientation; an empty image (as init makes) when pixels is NULL.
UIImage *_UIKitImageWithPixels(CGImageRef _Nullable pixels, CGFloat scale, UIImageOrientation orientation) __attribute__((visibility("hidden")));
BOOL _UIKitDrawResizableImage(UIImage *image, CGContextRef context, CGRect rect) __attribute__((visibility("hidden")));
/* The part of a stretched image that stretches, in unit coordinates. */
CGRect _UIKitImageContentsCenter(UIImage *image) __attribute__((visibility("hidden")));
UIImageAsset * _Nullable _UIKitImageAsset(UIImage *image) __attribute__((visibility("hidden")));
