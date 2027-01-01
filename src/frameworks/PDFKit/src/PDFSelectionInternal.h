/*
 This file is part of Darling.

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

#import <PDFKit/PDFSelection.h>

// How the parts of a selection, and the pages of a document, are joined into one string.
void PDFAppendText(NSMutableString *string, NSString *part);

@interface PDFSelection (PDFKitInternal)
// Adds the part of the range that the page has, widened to whole composed character sequences.
- (void)_addRange:(NSRange)range onPage:(PDFPage *)page;
// Where the selection starts or ends; NO for an empty one.
- (BOOL)_getPage:(PDFPage * _Nullable * _Nonnull)page location:(NSUInteger *)location atEnd:(BOOL)atEnd;
@end
