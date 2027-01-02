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

#import <PDFKit/PDFKitExport.h>
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// The base class of the actions of links and outline items.
// https://developer.apple.com/documentation/pdfkit/pdfaction
@interface PDFAction : NSObject <NSCopying>

// The name of the action in the PDF specification. Apple documents "URI" (and "Launch") for
// PDFActionURL; the other values are a GUESS.
@property (nonatomic, readonly) NSString *type;

@end

NS_ASSUME_NONNULL_END
