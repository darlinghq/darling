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

#ifndef _ImageIO_CGImageMetadata_H_
#define _ImageIO_CGImageMetadata_H_

#include <ImageIO/CGImageSource.h>
#include <ImageIO/CGImageDestination.h>

CF_IMPLICIT_BRIDGING_ENABLED
CF_ASSUME_NONNULL_BEGIN


IMAGEIO_EXTERN CFTypeID CGImageMetadataGetTypeID(void);
IMAGEIO_EXTERN CGImageMetadataRef _Nullable CGImageSourceCopyMetadataAtIndex(CGImageSourceRef source, size_t index,
	CFDictionaryRef _Nullable options);
IMAGEIO_EXTERN CGImageMetadataTagRef _Nullable CGImageMetadataCopyTagWithPath(CGImageMetadataRef metadata,
	CGImageMetadataTagRef _Nullable parent, CFStringRef path);
IMAGEIO_EXTERN CFStringRef _Nullable CGImageMetadataCopyStringValueWithPath(CGImageMetadataRef metadata,
	CGImageMetadataTagRef _Nullable parent, CFStringRef path);
IMAGEIO_EXTERN CFTypeRef _Nullable CGImageMetadataTagCopyValue(CGImageMetadataTagRef tag);

IMAGEIO_EXTERN CGMutableImageMetadataRef _Nullable CGImageMetadataCreateMutableCopy(CGImageMetadataRef metadata);
IMAGEIO_EXTERN bool CGImageMetadataSetValueMatchingImageProperty(CGMutableImageMetadataRef metadata,
	CFStringRef dictionaryName, CFStringRef propertyName, CFTypeRef value);
IMAGEIO_EXTERN CFDataRef _Nullable CGImageMetadataCreateXMPData(CGImageMetadataRef metadata,
	CFDictionaryRef _Nullable options);
IMAGEIO_EXTERN CGImageMetadataRef _Nullable CGImageMetadataCreateFromXMPData(CFDataRef data);

CF_ASSUME_NONNULL_END
CF_IMPLICIT_BRIDGING_DISABLED

#endif
