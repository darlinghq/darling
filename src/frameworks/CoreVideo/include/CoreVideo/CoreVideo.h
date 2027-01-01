/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#ifndef _CoreVideo_H_
#define _CoreVideo_H_

#include <TargetConditionals.h>
#include <Availability.h>
#include <AvailabilityMacros.h>

#include <CoreVideo/CVReturn.h>
#include <CoreVideo/CVBase.h>
#include <IOSurface/IOSurface.h>

#if !TARGET_OS_IPHONE
#include <CoreVideo/CVDisplayLink.h>
#endif
#include <CoreVideo/CVHostTime.h>
#include <CoreVideo/CVPixelBuffer.h>
#include <CoreVideo/CVPixelFormatDescription.h>
#include <CoreVideo/CVPixelBufferPool.h>
#include <CoreVideo/CVMetalTexture.h>
#include <CoreVideo/CVMetalTextureCache.h>
#if !TARGET_OS_IPHONE
#include <CoreVideo/CVOpenGLBuffer.h>
#include <CoreVideo/CVOpenGLTexture.h>
#include <CoreVideo/CVOpenGLTextureCache.h>
#endif
#if TARGET_OS_IPHONE
#include <CoreVideo/CVOpenGLESTexture.h>
#include <CoreVideo/CVOpenGLESTextureCache.h>
#endif

#endif
