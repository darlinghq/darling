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

typedef NS_ENUM(NSInteger, UIWebPaginationBreakingMode) {
	UIWebPaginationBreakingModePage = 0,
	UIWebPaginationBreakingModeColumn = 1,
};

typedef NS_ENUM(NSInteger, UIWebPaginationMode) {
	UIWebPaginationModeUnpaginated = 0,
	UIWebPaginationModeLeftToRight = 1,
	UIWebPaginationModeTopToBottom = 2,
	UIWebPaginationModeBottomToTop = 3,
	UIWebPaginationModeRightToLeft = 4,
};

typedef NS_ENUM(NSInteger, UIWebViewNavigationType) {
	UIWebViewNavigationTypeLinkClicked = 0,
	UIWebViewNavigationTypeFormSubmitted = 1,
	UIWebViewNavigationTypeBackForward = 2,
	UIWebViewNavigationTypeReload = 3,
	UIWebViewNavigationTypeFormResubmitted = 4,
	UIWebViewNavigationTypeOther = 5,
};
