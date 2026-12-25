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

// XMP metadata is not read yet: no image source has any, so no metadata or tag object is ever created.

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
	return NULL;
}

CFStringRef CGImageMetadataCopyStringValueWithPath(CGImageMetadataRef metadata, CGImageMetadataTagRef parent,
	CFStringRef path)
{
	return NULL;
}

CFTypeRef CGImageMetadataTagCopyValue(CGImageMetadataTagRef tag)
{
	return NULL;
}
