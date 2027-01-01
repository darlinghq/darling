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

#ifndef CVOPENGLBUFFER_H
#define CVOPENGLBUFFER_H

#include <sys/cdefs.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreVideo/CVBase.h>
#include <CoreVideo/CVImageBuffer.h>

__BEGIN_DECLS

// Darling creates no OpenGL buffers. Programs also pass other image buffers to these functions,
// so they accept any CVImageBuffer.
typedef CVImageBufferRef CVOpenGLBufferRef;

CV_EXPORT CFTypeID CVOpenGLBufferGetTypeID(void);

// CFRetain and CFRelease that accept NULL.
CV_EXPORT CVOpenGLBufferRef CV_NULLABLE CVOpenGLBufferRetain(CVOpenGLBufferRef CV_NULLABLE buffer);
CV_EXPORT void CVOpenGLBufferRelease(CVOpenGLBufferRef CV_NULLABLE buffer);

CV_EXPORT CFDictionaryRef CV_NULLABLE CVOpenGLBufferGetAttributes(CVOpenGLBufferRef CV_NULLABLE openGLBuffer);

__END_DECLS

#endif
