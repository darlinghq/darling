/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _MKIconStyle_H_
#define _MKIconStyle_H_

#import <Foundation/Foundation.h>
// macOS only: these headers use AppKit types.
#import <AppKit/NSColor.h>
#import <AppKit/NSImage.h>

NS_ASSUME_NONNULL_BEGIN

// Only MapKit creates these. It has no map data, so it never does.
// GUESS: the types are AppKit's; the documentation, which lists no macOS
// version, names UIColor and UIImage.
@interface MKIconStyle : NSObject
{
@private
    NSColor *_backgroundColor;
    NSImage *_image;
}

@property (nonatomic, readonly) NSColor *backgroundColor;
@property (nonatomic, readonly) NSImage *image;

@end

NS_ASSUME_NONNULL_END

#endif
