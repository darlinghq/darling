/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef _HITOOLBOX_HIGEOMETRY_H_
#define _HITOOLBOX_HIGEOMETRY_H_

#include <CoreGraphics/CoreGraphics.h>
#include <CoreServices/MacTypes.h>

typedef CGPoint HIPoint;
typedef CGSize HISize;
typedef CGRect HIRect;

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
typedef UInt32 HICoordinateSpace;
enum {
	kHICoordSpace72DPIGlobal = 1,
	kHICoordSpaceScreenPixel = 2,
	kHICoordSpaceWindow = 3,
	kHICoordSpaceView = 4,
};

float HIGetScaleFactor(void);
void HIPointConvert(HIPoint* ioPoint, HICoordinateSpace inSourceSpace, void* inSourceObject,
	HICoordinateSpace inDestinationSpace, void* inDestinationObject);
void HIRectConvert(HIRect* ioRect, HICoordinateSpace inSourceSpace, void* inSourceObject,
	HICoordinateSpace inDestinationSpace, void* inDestinationObject);
void HISizeConvert(HISize* ioSize, HICoordinateSpace inSourceSpace, void* inSourceObject,
	HICoordinateSpace inDestinationSpace, void* inDestinationObject);
#endif

#ifdef __cplusplus
}
#endif

#endif
