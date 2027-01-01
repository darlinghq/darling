/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include <AOSKit/AOSKit.h>

/* Darling has no iCloud account service, so there is never an account: none is created, no account
   information is retrieved, and no transaction exists to succeed or carry a result or error. */

// Keys only ever read back from dictionaries this framework would return; the values are local.
const CFStringRef kAOSAppleAccountInfoKey = CFSTR("AOSAppleAccountInfo");
const CFStringRef kAOSErrorDomain = CFSTR("AOSErrorDomain");
const CFStringRef kAOSMMeInfoKey = CFSTR("AOSMMeInfo");
const CFStringRef kAOSPersonIDKey = CFSTR("AOSPersonID");
const CFStringRef kAOSTokensKey = CFSTR("AOSTokens");
const CFStringRef kAOSURLKey = CFSTR("AOSURL");

// Read through the symbols on macOS 26.7.3. Test: tests/src/app_string_constants_6.m
const CFStringRef kAOSDeviceListKey = CFSTR("devices");
const CFStringRef kAOSDeviceModelDisplayNameKey = CFSTR("modelDisplayName");
const CFStringRef kAOSDeviceModelKey = CFSTR("model");
const CFStringRef kAOSDeviceNameKey = CFSTR("name");

CFTypeRef AOSAccountCreate()
{
	return NULL;
}

CFTypeRef _AOSAccountRetrieveInfo()
{
	return NULL;
}

CFTypeRef _AOSAccountRetrieveDeviceList()
{
	return NULL;
}

Boolean AOSTransactionSuccessful()
{
	return false;
}

CFTypeRef AOSTransactionGetResult()
{
	return NULL;
}

CFTypeRef AOSTransactionGetError()
{
	return NULL;
}
