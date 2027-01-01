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

#ifndef _VTUTILITIES_H_
#define _VTUTILITIES_H_

#include <VideoToolbox/VTBase.h>
#include <CoreMedia/CMBase.h>
#include <CoreVideo/CVPixelBuffer.h>
#include <CoreGraphics/CGImage.h>

// Creates an image with a copy of the pixels of a buffer; the caller releases it.
// Only 32BGRA and 32ARGB buffers are converted here. options is not used.
VT_EXPORT OSStatus VTCreateCGImageFromCVPixelBuffer(CVPixelBufferRef CM_NONNULL pixelBuffer,
	CFDictionaryRef CM_NULLABLE options, CM_RETURNS_RETAINED_PARAMETER CGImageRef CM_NULLABLE * CM_NONNULL imageOut)
	API_AVAILABLE(macos(10.11));

#endif
