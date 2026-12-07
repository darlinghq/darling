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

#ifndef _ADDRESSBOOK_ABTYPEDEFS_H_
#define _ADDRESSBOOK_ABTYPEDEFS_H_

#include <CoreFoundation/CoreFoundation.h>

#if defined(__cplusplus)
extern "C" {
#endif

// The type of an address book property. These are CFIndexes because the C and the Objective-C API share them.
#define kABMultiValueMask 0x100

enum _ABPropertyType {
	kABErrorInProperty = 0x0,
	kABStringProperty = 0x1,
	kABIntegerProperty = 0x2,
	kABRealProperty = 0x3,
	kABDateProperty = 0x4,
	kABArrayProperty = 0x5,
	kABDictionaryProperty = 0x6,
	kABDataProperty = 0x7,
	kABDateComponentsProperty = 0x8,
	kABMultiStringProperty = kABMultiValueMask | kABStringProperty,
	kABMultiIntegerProperty = kABMultiValueMask | kABIntegerProperty,
	kABMultiRealProperty = kABMultiValueMask | kABRealProperty,
	kABMultiDateProperty = kABMultiValueMask | kABDateProperty,
	kABMultiArrayProperty = kABMultiValueMask | kABArrayProperty,
	kABMultiDictionaryProperty = kABMultiValueMask | kABDictionaryProperty,
	kABMultiDataProperty = kABMultiValueMask | kABDataProperty,
	kABMultiDateComponentsProperty = kABMultiValueMask | kABDateComponentsProperty
};
typedef CFIndex ABPropertyType;

#if defined(__cplusplus)
}
#endif

#endif
