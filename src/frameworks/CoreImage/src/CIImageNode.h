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

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreImage/CIImage.h>

@class CIColor;

enum { kCIImageNodeLine = 256 };

/* A colour in the working space of the CPU renderer: linear sRGB, premultiplied by alpha. */
typedef struct {
    float r, g, b, a;
} CIPixel;

/* An image that is computed when it is rendered, so that it can be infinite: a node gives the colour
   of any point. Images made from a CGImage have no node until one of these operations is used on them. */
@interface CIImageNode : NSObject {
@public
    CGRect _extent;
}
- (CIPixel) pixelAtX: (double) x y: (double) y;
/* The colours of up to kCIImageNodeLine points, the first at x, y and each of the others dx, dy from the one before. */
- (void) getPixels: (CIPixel *) dst count: (long) count x: (double) x y: (double) y dx: (double) dx dy: (double) dy;
/* The node to take pixels of the area from. It is another one if a part of this one has to be computed for a
   whole area at once, as a blur has. */
- (CIImageNode *) nodeForArea: (CGRect) area;

+ (CIImageNode *) nodeWithColor: (CIColor *) color;
+ (CIImageNode *) nodeWithCGImage: (CGImageRef) image origin: (CGPoint) origin nearest: (BOOL) nearest;
/* Takes over the pixels, allocated with malloc: premultiplied RGBA without padding, the top row first. */
+ (CIImageNode *) nodeWithRGBA: (uint8_t *) data width: (size_t) width height: (size_t) height;
+ (CIImageNode *) linearGradientFrom: (CGPoint) point0 to: (CGPoint) point1
                              color0: (CIColor *) color0 color1: (CIColor *) color1 smooth: (BOOL) smooth;
+ (CIImageNode *) radialGradientAt: (CGPoint) center radius0: (double) radius0 radius1: (double) radius1
                            color0: (CIColor *) color0 color1: (CIColor *) color1;
+ (CIImageNode *) gaussianGradientAt: (CGPoint) center radius: (double) radius
                              color0: (CIColor *) color0 color1: (CIColor *) color1;
+ (CIImageNode *) patternAt: (CGPoint) center width: (double) width sharpness: (double) sharpness
                     color0: (CIColor *) color0 color1: (CIColor *) color1 checkerboard: (BOOL) checkerboard;
/* nil if the transform cannot be inverted. */
- (CIImageNode *) nodeByApplyingTransform: (CGAffineTransform) transform;
/* The part inside rect, which is finite and not empty. */
- (CIImageNode *) nodeByCroppingToRect: (CGRect) rect;
- (CIImageNode *) nodeByCompositingOverNode: (CIImageNode *) background;
/* Every pixel changed on its own by the function, which gets a line of them and the context. It must leave clear
   pixels clear: the extent stays the same. */
- (CIImageNode *) nodeByMappingPixels: (void (*)(CIPixel *pixels, long count, const void *context)) function
                              context: (NSData *) context;
/* This node itself if the radius is too small to blur. */
- (CIImageNode *) nodeByBlurringWithRadius: (double) radius;
@end

/* The area, whose sides are whole numbers, as premultiplied 8-bit or float pixels, the top row first.
   format is one of kCIFormatRGBA8, BGRA8, ARGB8, ABGR8 and RGBAf; linear leaves out the sRGB transfer curve.
   Returns NO for another format. */
BOOL CIImageNodeRender(CIImageNode *node, CGRect area, void *data, size_t rowBytes, CIFormat format, BOOL linear);
/* The area as a new image in device RGB, or NULL if it is too large to allocate. */
CGImageRef CIImageNodeCreateCGImage(CIImageNode *node, CGRect area);

/* The sRGB transfer curve and its inverse. */
double CIToLinear(double v);
double CIFromLinear(double v);
/* The colour in the working space; clear for nil. */
CIPixel CIPixelFromColor(CIColor *color);

@interface CIImage (CIImageNodePrivate)
- (instancetype) _initWithNode: (CIImageNode *) node;
/* The node of this image; a new one for an image made from a CGImage; nil for the empty image. */
- (CIImageNode *) _node;
/* Whether the pixels have to be computed to be had. */
- (BOOL) _isComputed;
@end
