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

// Pages of the SANE glue as images and image files.

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import "SANEScanner.h"

// The caller releases the image. One bit images become gray ones and color gets a fourth byte: forms that every
// encoder takes.
CGImageRef ScannerImageCreate(const SANEImage *image) CF_RETURNS_RETAINED;
// The file name extension of a type that can be written here (TIFF, JPEG, PNG), nil for another one.
NSString *ScannerImageExtension(NSString *uti);
// Writes `name` with that extension into the directory, never replacing a file that is there. nil on failure.
NSURL *ScannerImageWrite(const SANEImage *image, NSURL *directory, NSString *name, NSString *uti, NSUInteger dpi);
