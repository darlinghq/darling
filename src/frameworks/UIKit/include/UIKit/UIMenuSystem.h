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

typedef NS_ENUM(NSInteger, UIMenuSystemElementGroupPreference) {
	UIMenuSystemElementGroupPreferenceAutomatic = 0,
	UIMenuSystemElementGroupPreferenceRemoved = 1,
	UIMenuSystemElementGroupPreferenceIncluded = 2,
};

typedef NS_ENUM(NSInteger, UIMenuSystemFindElementGroupConfigurationStyle) {
	UIMenuSystemFindElementGroupConfigurationStyleAutomatic = 0,
	UIMenuSystemFindElementGroupConfigurationStyleSearch = 1,
	UIMenuSystemFindElementGroupConfigurationStyleNonEditableText = 2,
	UIMenuSystemFindElementGroupConfigurationStyleEditableText = 3,
};
