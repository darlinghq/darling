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

#ifndef _HISERVICES_HISHAPE_H_
#define _HISERVICES_HISHAPE_H_

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreServices/MacTypes.h>
#include <QD/QD.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef const struct __HIShape *HIShapeRef;
typedef struct __HIShape *HIMutableShapeRef;

enum {
	kHIShapeEnumerateInit = 1,
	kHIShapeEnumerateRect = 2,
	kHIShapeEnumerateTerminate = 3,
};

enum {
	kHIShapeParseFromTop = 0,
	kHIShapeParseFromBottom = (1 << 0),
	kHIShapeParseFromLeft = 0,
	kHIShapeParseFromRight = (1 << 1),
	kHIShapeParseFromTopLeft = kHIShapeParseFromTop | kHIShapeParseFromLeft,
	kHIShapeParseFromBottomRight = kHIShapeParseFromBottom | kHIShapeParseFromRight,
};

typedef OSStatus (*HIShapeEnumerateProcPtr)(int inMessage, HIShapeRef inShape, const CGRect *inRect, void *inRefcon);

CFTypeID HIShapeGetTypeID(void);

HIShapeRef HIShapeCreateEmpty(void);
HIShapeRef HIShapeCreateWithRect(const CGRect *inRect);
HIShapeRef HIShapeCreateCopy(HIShapeRef inShape);
HIShapeRef HIShapeCreateIntersection(HIShapeRef inShape1, HIShapeRef inShape2);
HIShapeRef HIShapeCreateDifference(HIShapeRef inShape1, HIShapeRef inShape2);
HIShapeRef HIShapeCreateUnion(HIShapeRef inShape1, HIShapeRef inShape2);
HIShapeRef HIShapeCreateXor(HIShapeRef inShape1, HIShapeRef inShape2);

Boolean HIShapeIsEmpty(HIShapeRef inShape);
Boolean HIShapeIsRectangular(HIShapeRef inShape);
Boolean HIShapeContainsPoint(HIShapeRef inShape, const CGPoint *inPoint);
Boolean HIShapeIntersectsRect(HIShapeRef inShape, const CGRect *inRect);
CGRect *HIShapeGetBounds(HIShapeRef inShape, CGRect *outRect);
OSStatus HIShapeGetAsQDRgn(HIShapeRef inShape, RgnHandle outRgn);
OSStatus HIShapeReplacePathInCGContext(HIShapeRef inShape, CGContextRef inContext);
OSStatus HIShapeEnumerate(HIShapeRef inShape, OptionBits inOptions, HIShapeEnumerateProcPtr inProc, void *inRefcon);

HIMutableShapeRef HIShapeCreateMutable(void);
HIMutableShapeRef HIShapeCreateMutableCopy(HIShapeRef inOrig);
HIMutableShapeRef HIShapeCreateMutableWithRect(const CGRect *inRect);
OSStatus HIShapeSetEmpty(HIMutableShapeRef inShape);
OSStatus HIShapeSetWithShape(HIMutableShapeRef inDestShape, HIShapeRef inSrcShape);
OSStatus HIShapeIntersect(HIShapeRef inShape1, HIShapeRef inShape2, HIMutableShapeRef outResult);
OSStatus HIShapeDifference(HIShapeRef inShape1, HIShapeRef inShape2, HIMutableShapeRef outResult);
OSStatus HIShapeUnion(HIShapeRef inShape1, HIShapeRef inShape2, HIMutableShapeRef outResult);
OSStatus HIShapeXor(HIShapeRef inShape1, HIShapeRef inShape2, HIMutableShapeRef outResult);
OSStatus HIShapeOffset(HIMutableShapeRef inShape, CGFloat inDX, CGFloat inDY);
OSStatus HIShapeInset(HIMutableShapeRef inShape, CGFloat inDX, CGFloat inDY);
OSStatus HIShapeUnionWithRect(HIMutableShapeRef inShape, const CGRect *inRect);

#ifdef __cplusplus
}
#endif

#endif
