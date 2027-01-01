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

typedef NS_ENUM(NSInteger, UIBaselineAdjustment) {
	UIBaselineAdjustmentAlignBaselines = 0,
	UIBaselineAdjustmentAlignCenters = 1,
	UIBaselineAdjustmentNone = 2,
};

typedef NS_ENUM(NSInteger, UILineBreakMode) {
	UILineBreakModeWordWrap = 0,
	UILineBreakModeCharacterWrap = 1,
	UILineBreakModeClip = 2,
	UILineBreakModeHeadTruncation = 3,
	UILineBreakModeTailTruncation = 4,
	UILineBreakModeMiddleTruncation = 5,
};

typedef NS_ENUM(NSInteger, UITextAlignment) {
	UITextAlignmentLeft = 0,
	UITextAlignmentCenter = 1,
	UITextAlignmentRight = 2,
};

FOUNDATION_EXPORT NSString *const UITextAttributeFont;
FOUNDATION_EXPORT NSString *const UITextAttributeTextColor;
FOUNDATION_EXPORT NSString *const UITextAttributeTextShadowColor;
FOUNDATION_EXPORT NSString *const UITextAttributeTextShadowOffset;
