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

#import <CoreVideo/CoreVideo.h>

// There is no pixel buffer path for ppc.
#ifndef __ppc__

/* 8-bit 4:2:0 pixel buffers with a luma plane and a plane of interleaved Cb and Cr: 420v and 420f. The matrix is
   the one that the buffer's kCVImageBufferYCbCrMatrixKey attachment names. */
bool CIPlanarBufferIsSupported(CVPixelBufferRef buffer);

/* The buffer as opaque RGBA pixels without padding, the top row first. The caller frees them; NULL without memory. */
uint8_t *CIPlanarBufferCopyRGBA(CVPixelBufferRef buffer);

/* Writes such pixels to the part of the buffer whose top left pixel is x, y. The rest keeps its values. */
void CIPlanarBufferWriteRGBA(CVPixelBufferRef buffer, const uint8_t *rgba, size_t x, size_t y, size_t width, size_t height);

#endif
