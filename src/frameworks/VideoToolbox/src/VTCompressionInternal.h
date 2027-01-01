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

#ifndef _VTCOMPRESSIONINTERNAL_H_
#define _VTCOMPRESSIONINTERNAL_H_

#include <VideoToolbox/VideoToolbox.h>
#include <stdbool.h>

// The generic VTSession property calls dispatch to these for compression sessions.
OSStatus VTCompressionSessionSetPropertyInternal(VTSessionRef session, CFStringRef key, CFTypeRef value);
OSStatus VTCompressionSessionSetPropertiesInternal(VTSessionRef session, CFDictionaryRef properties);
OSStatus VTCompressionSessionCopyPropertyInternal(VTSessionRef session, CFStringRef key, CFAllocatorRef allocator, void *valueOut);
OSStatus VTCompressionSessionCopySupportedPropertyDictionaryInternal(VTSessionRef session, CFDictionaryRef *out);

// The same for pixel transfer sessions
__attribute__((visibility("hidden"))) OSStatus VTPixelTransferSessionSetPropertyInternal(VTSessionRef session, CFStringRef key, CFTypeRef value);
__attribute__((visibility("hidden"))) OSStatus VTPixelTransferSessionSetPropertiesInternal(VTSessionRef session, CFDictionaryRef properties);
__attribute__((visibility("hidden"))) OSStatus VTPixelTransferSessionCopyPropertyInternal(VTSessionRef session, CFStringRef key, void *valueOut);
__attribute__((visibility("hidden"))) OSStatus VTPixelTransferSessionCopySupportedPropertyDictionaryInternal(VTSessionRef session, CFDictionaryRef *out);

__attribute__((visibility("hidden"))) bool VTPixelTransferAvailable(void);
__attribute__((visibility("hidden"))) bool VTPixelTransferFormatSupported(OSType format);
__attribute__((visibility("hidden"))) int VTPixelTransferFormatRange(OSType format);
__attribute__((visibility("hidden"))) bool VTPixelTransferFillBlack(CVPixelBufferRef buffer);
__attribute__((visibility("hidden"))) int VTPixelTransferColorSpace(CFTypeRef matrix);
__attribute__((visibility("hidden"))) CFStringRef VTPixelTransferMatrixForColorSpace(int colorSpace);

// Whether the host has the FFmpeg functions that this framework calls. In VTSessions.c.
__attribute__((visibility("hidden"))) bool VTFFmpegAvailable(void);

#endif
