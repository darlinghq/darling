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

#include <ImageIO/CGImageMetadata.h>
#include <CoreFoundation/CFRuntime.h>
#include <pthread.h>

extern bool _CGImageMetadataIsOwnedDict(CFTypeRef obj);

// XMP metadata is not read from images yet: no image source has any.

static CFTypeID metadataType;

static void registerMetadataType(void)
{
	static const CFRuntimeClass metadataClass = { .version = 0, .className = "CGImageMetadata" };
	metadataType = _CFRuntimeRegisterClass(&metadataClass);
}

CFTypeID CGImageMetadataGetTypeID(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, registerMetadataType);
	return metadataType;
}

CGImageMetadataRef CGImageSourceCopyMetadataAtIndex(CGImageSourceRef source, size_t index, CFDictionaryRef options)
{
	return NULL;
}

CGImageMetadataTagRef CGImageMetadataCopyTagWithPath(CGImageMetadataRef metadata, CGImageMetadataTagRef parent,
	CFStringRef path)
{
	if (!_CGImageMetadataIsOwnedDict(metadata) || !path || CFGetTypeID(path) != CFStringGetTypeID() || parent != NULL)
		return NULL;
	const void *tag = CFDictionaryGetValue((CFDictionaryRef)metadata, path);
	if (!tag)
		return NULL;
	return (CGImageMetadataTagRef)CFRetain(tag);
}

CFStringRef CGImageMetadataCopyStringValueWithPath(CGImageMetadataRef metadata, CGImageMetadataTagRef parent,
	CFStringRef path)
{
	CGImageMetadataTagRef tag = CGImageMetadataCopyTagWithPath(metadata, parent, path);
	CFIndex element = 0;
	// "prefix:name[n]" is the element n of an array
	if (!tag && path && CFGetTypeID(path) == CFStringGetTypeID() && CFStringHasSuffix(path, CFSTR("]")))
	{
		CFRange open = CFStringFind(path, CFSTR("["), kCFCompareBackwards);
		if (open.location != kCFNotFound)
		{
			CFStringRef number = CFStringCreateWithSubstring(kCFAllocatorDefault, path,
				CFRangeMake(open.location + 1, CFStringGetLength(path) - open.location - 2));
			CFStringRef name = CFStringCreateWithSubstring(kCFAllocatorDefault, path, CFRangeMake(0, open.location));
			element = CFStringGetIntValue(number);
			tag = CGImageMetadataCopyTagWithPath(metadata, parent, name);
			CFRelease(number);
			CFRelease(name);
			if (tag && CFGetTypeID(tag) != CFArrayGetTypeID())
			{
				CFRelease(tag);
				return NULL;
			}
		}
	}
	if (!tag)
		return NULL;
	if (tag == (CGImageMetadataTagRef)kCFNull) {
		CFRelease(tag);
		return NULL;
	}
	// The string value of an array is that of its first element
	if (CFGetTypeID(tag) == CFArrayGetTypeID())
	{
		CFArrayRef array = (CFArrayRef)tag;
		CFTypeRef item = element >= 0 && element < CFArrayGetCount(array) ? CFArrayGetValueAtIndex(array, element) : NULL;
		CFStringRef string = item && CFGetTypeID(item) == CFStringGetTypeID() ? CFStringCreateCopy(kCFAllocatorDefault, item) : NULL;
		CFRelease(tag);
		return string;
	}
	CFTypeID typeID = CFGetTypeID(tag);
	CFStringRef result = NULL;
	if (typeID == CFStringGetTypeID()) {
		result = CFStringCreateCopy(kCFAllocatorDefault, (CFStringRef)tag);
	} else if (typeID == CFBooleanGetTypeID()) {
		result = (CFStringRef)CFRetain(CFBooleanGetValue((CFBooleanRef)tag) ? CFSTR("true") : CFSTR("false"));
	} else if (typeID == CFNumberGetTypeID()) {
		CFNumberRef num = (CFNumberRef)tag;
		if (CFNumberIsFloatType(num)) {
			double d = 0.0;
			if (CFNumberGetValue(num, kCFNumberDoubleType, &d))
				result = CFStringCreateWithFormat(kCFAllocatorDefault, NULL,
					CFNumberGetType(num) == kCFNumberFloat32Type ? CFSTR("%.7g") : CFSTR("%.15g"), d);
		} else {
			long long v = 0;
			if (CFNumberGetValue(num, kCFNumberLongLongType, &v))
				result = CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("%lld"), v);
		}
	}
	CFRelease(tag);
	return result;
}

CFTypeRef CGImageMetadataTagCopyValue(CGImageMetadataTagRef tag)
{
	if (!tag || tag == (CGImageMetadataTagRef)kCFNull)
		return NULL;
	if (CFGetTypeID(tag) == CFStringGetTypeID())
		return CFStringCreateCopy(kCFAllocatorDefault, (CFStringRef)tag);
	return CFRetain(tag);
}
