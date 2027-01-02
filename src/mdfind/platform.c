/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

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

#include "platform.h"

#include <CoreFoundation/CoreFoundation.h>

int plist_identifier(const void* bytes, size_t length, char* identifier, size_t size) {
	CFDataRef data = CFDataCreate(NULL, bytes, length);
	if (!data)
		return -1;
	CFPropertyListRef plist = CFPropertyListCreateWithData(NULL, data, kCFPropertyListImmutable, NULL, NULL);
	int result = -1;
	if (plist && CFGetTypeID(plist) == CFDictionaryGetTypeID()) {
		CFTypeRef value = CFDictionaryGetValue(plist, kCFBundleIdentifierKey);
		/* an identifier too long for the buffer is longer than any that is asked for */
		result = value && CFGetTypeID(value) == CFStringGetTypeID() &&
			CFStringGetCString(value, identifier, size, kCFStringEncodingUTF8);
	}
	if (plist)
		CFRelease(plist);
	CFRelease(data);
	return result;
}
