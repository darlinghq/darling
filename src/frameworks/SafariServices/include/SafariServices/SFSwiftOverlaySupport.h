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

#ifndef _SFSwiftOverlaySupport_H_
#define _SFSwiftOverlaySupport_H_

#import <Foundation/Foundation.h>

typedef NS_ENUM(NSInteger, SFSafariServicesVersion) {
	SFSafariServicesVersion10_0 = 0,
	SFSafariServicesVersion10_1 = 1,
	SFSafariServicesVersion11_0 = 2,
	SFSafariServicesVersion12_0 = 3,
	SFSafariServicesVersion12_1 = 4,
	SFSafariServicesVersion13_0 = 5,
};

// What the Swift overlay's SFSafariServicesAvailable(_:) reads. Darling has no Safari and
// defines neither symbol, so both are weak imports whose address is NULL.
FOUNDATION_EXPORT void *_SFSafariServicesAvailable
	__attribute__((weak_import, availability(swift, unavailable)));
FOUNDATION_EXPORT SFSafariServicesVersion _SFSafariServicesVersion
	__attribute__((weak_import, availability(swift, unavailable)));

#endif
