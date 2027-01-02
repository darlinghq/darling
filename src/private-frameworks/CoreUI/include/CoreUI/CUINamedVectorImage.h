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

#import <CoreUI/CUINamedImage.h>

// A vector rendition of an image set (one whose vector data is preserved).
@interface CUINamedVectorImage : CUINamedLookup {
    NSData *_document;
    double _scale;
    CGSize _size;
    BOOL _template;
}

- (double)scale;
// The size in points.
- (CGSize)size;
- (BOOL)isTemplate;
- (CUIRenderMode)templateRenderingMode;
// The PDF document of a PDF rendition, NULL for other kinds. Not retained beyond the lookup's lifetime.
- (CGPDFDocumentRef)pdfDocument;

@end
