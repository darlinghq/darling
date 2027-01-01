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

#pragma once

#import <UIKit/UIKitDefines.h>
#import <Foundation/Foundation.h>
#import <CoreGraphics/CGGeometry.h>

typedef NS_ENUM(NSInteger, UIBarStyle) {
	UIBarStyleDefault = 0,
	UIBarStyleBlack = 1,
	UIBarStyleBlackOpaque = 1,
	UIBarStyleBlackTranslucent = 2,
};

typedef NS_ENUM(NSInteger, UIHDRHeadroomUsageLimit) {
	UIHDRHeadroomUsageLimitUnspecified = -1,
	UIHDRHeadroomUsageLimitActive = 0,
	UIHDRHeadroomUsageLimitInactive = 1,
};

typedef NS_ENUM(NSInteger, UIImageDynamicRange) {
	UIImageDynamicRangeUnspecified = -1,
	UIImageDynamicRangeStandard = 0,
	UIImageDynamicRangeConstrainedHigh = 1,
	UIImageDynamicRangeHigh = 2,
};

typedef NS_ENUM(NSInteger, UILegibilityWeight) {
	UILegibilityWeightUnspecified = -1,
	UILegibilityWeightRegular = 0,
	UILegibilityWeightBold = 1,
};

typedef NS_ENUM(NSInteger, UINSToolbarItemPresentationSize) {
	UINSToolbarItemPresentationSizeUnspecified = -1,
	UINSToolbarItemPresentationSizeRegular = 0,
	UINSToolbarItemPresentationSizeSmall = 1,
	UINSToolbarItemPresentationSizeLarge = 3,
};

/* Not in the public API. Only the name of the type is known; its raw type and this value are assumptions. */
typedef NS_ENUM(NSInteger, _UIUserInterfacePresentationSemanticContext) {
	_UIUserInterfacePresentationSemanticContextUnspecified = 0,
};
