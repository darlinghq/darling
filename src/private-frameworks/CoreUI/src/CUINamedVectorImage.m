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

@implementation CUINamedVectorImage

- (id)_initWithName:(NSString *)name rendition:(_CUICarRendition *)rendition store:(_CUICarStore *)store
           document:(NSData *)document
{
    if ((self = [super _initWithName: name rendition: rendition store: store]) == nil)
        return nil;
    _document = [document retain];
    _scale = [store scaleOfRendition: rendition];
    _size = CGSizeMake([store pixelWidthOfRendition: rendition] / _scale, [store pixelHeightOfRendition: rendition] / _scale);
    _template = [store isTemplateRendition: rendition];
    return self;
}

- (void)dealloc
{
    [_document release];
    [super dealloc];
}

- (NSData *)_document
{
    return _document;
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

- (CGPDFDocumentRef)pdfDocument
{
    return NULL;
}

@end
