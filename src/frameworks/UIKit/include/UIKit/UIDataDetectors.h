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

typedef NS_OPTIONS(NSUInteger, UIDataDetectorTypes) {
	UIDataDetectorTypePhoneNumber = 1,
	UIDataDetectorTypeLink = 2,
	UIDataDetectorTypeAddress = 4,
	UIDataDetectorTypeCalendarEvent = 1UL << 3,
	UIDataDetectorTypeShipmentTrackingNumber = 1UL << 4,
	UIDataDetectorTypeFlightNumber = 1UL << 5,
	UIDataDetectorTypeLookupSuggestion = 1UL << 6,
	UIDataDetectorTypeMoney = 1UL << 7,
	UIDataDetectorTypePhysicalValue = 1UL << 8,
	UIDataDetectorTypeNone = 0,
	UIDataDetectorTypeAll = NSUIntegerMax,
};
