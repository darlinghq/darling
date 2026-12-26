/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <CoreUI/CUINamedLookup.h>
#import <CoreGraphics/CoreGraphics.h>

// The stretchable edges of a sliced image, in points.
typedef struct {
    double top;
    double left;
    double bottom;
    double right;
} CUIEdgeInsets;

// How the middle of a sliced image fills a larger size.
typedef NS_ENUM(NSInteger, CUIImageResizingMode) {
    CUIImageResizingModeTile = 0,
    CUIImageResizingModeStretch = 1,
};

// How an image is drawn: as it is, or as a template (its alpha only, in the color it is drawn with).
typedef NS_ENUM(NSInteger, CUIRenderMode) {
    CUIRenderModeDefault = 0,
    CUIRenderModeOriginal = 1,
    CUIRenderModeTemplate = 2,
};

// A bitmap rendition of an image set.
@interface CUINamedImage : CUINamedLookup {
    CGImageRef _image;
    double _scale;
    CGSize _size;
    BOOL _template;
    BOOL _hasSlices;
    CUIEdgeInsets _edgeInsets;
    CUIImageResizingMode _resizingMode;
}

// The pixels, premultiplied RGBA.
- (CGImageRef)image;
- (double)scale;
// The size in points: the pixel size over the scale.
- (CGSize)size;
- (BOOL)isTemplate;
- (CUIRenderMode)templateRenderingMode;
- (BOOL)isVectorBased;
- (BOOL)hasSliceInformation;
- (CUIEdgeInsets)edgeInsets;
- (CUIImageResizingMode)resizingMode;

@end
