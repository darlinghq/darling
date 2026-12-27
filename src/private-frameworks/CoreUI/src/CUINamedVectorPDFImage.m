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

@implementation CUINamedVectorPDFImage

- (void)dealloc
{
    CGPDFDocumentRelease(_pdfDocument);
    [super dealloc];
}

- (CGPDFDocumentRef)pdfDocument
{
    @synchronized(self) {
        if (_pdfDocument == NULL && [self _document] != nil) {
            CGDataProviderRef provider = CGDataProviderCreateWithCFData((CFDataRef) [self _document]);
            _pdfDocument = CGPDFDocumentCreateWithProvider(provider);
            CGDataProviderRelease(provider);
        }
        return _pdfDocument;
    }
}

- (NSData *)_pdfData
{
    return [self _document];
}

@end
