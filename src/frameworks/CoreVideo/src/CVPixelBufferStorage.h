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

#ifndef COREVIDEO_PIXEL_BUFFER_STORAGE_H
#define COREVIDEO_PIXEL_BUFFER_STORAGE_H

#include <CoreVideo/CVPixelBuffer.h>

// The bytes from the start of a plane to the next one, or to the end of the memory, for a reader that may go on into the
// planes after it. Zero for caller-owned memory.
CV_EXPORT size_t darling_cv_pixel_buffer_plane_storage(CVPixelBufferRef buffer, size_t plane, Boolean withLaterPlanes);

#endif
