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

#import "CUINamedPrivate.h"

@implementation CUINamedImage

- (id)_initWithName:(NSString *)name rendition:(_CUICarRendition *)rendition store:(_CUICarStore *)store
              image:(CGImageRef)image
{
    if ((self = [super _initWithName: name rendition: rendition store: store]) == nil)
        return nil;
    _image = CGImageRetain(image);
    _scale = [store scaleOfRendition: rendition];
    _size = CGSizeMake(CGImageGetWidth(image) / _scale, CGImageGetHeight(image) / _scale);
    _template = [store isTemplateRendition: rendition];
    CGFloat top, left, bottom, right;
    BOOL tile;
    if ([store getSlicesOfRendition: rendition top: &top left: &left bottom: &bottom right: &right tile: &tile]) {
        _hasSlices = YES;
        _edgeInsets.top = top;
        _edgeInsets.left = left;
        _edgeInsets.bottom = bottom;
        _edgeInsets.right = right;
        _resizingMode = tile ? CUIImageResizingModeTile : CUIImageResizingModeStretch;
    }
    return self;
}

- (void)dealloc
{
    CGImageRelease(_image);
    [super dealloc];
}

- (CGImageRef)image
{
    return _image;
}

- (double)scale
{
    return _scale;
}

- (CGSize)size
{
    return _size;
}

- (BOOL)isTemplate
{
    return _template;
}

- (CUIRenderMode)templateRenderingMode
{
    return _template ? CUIRenderModeTemplate : CUIRenderModeDefault;
}

- (BOOL)isVectorBased
{
    return NO;
}

- (BOOL)hasSliceInformation
{
    return _hasSlices;
}

- (CUIEdgeInsets)edgeInsets
{
    return _edgeInsets;
}

- (CUIImageResizingMode)resizingMode
{
    return _resizingMode;
}

@end
