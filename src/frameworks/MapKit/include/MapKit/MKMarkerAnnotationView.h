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

#ifndef _MKMarkerAnnotationView_H_
#define _MKMarkerAnnotationView_H_

#import <Foundation/Foundation.h>
// macOS only: these headers use AppKit types.
#import <AppKit/NSColor.h>
#import <AppKit/NSImage.h>
#import <MapKit/MKAnnotationView.h>
#import <MapKit/MKFeatureVisibility.h>

NS_ASSUME_NONNULL_BEGIN

// Holds the marker's configuration. It does not draw a marker.
@interface MKMarkerAnnotationView : MKAnnotationView
{
@private
    NSColor *_markerTintColor;
    NSString *_glyphText;
    NSImage *_glyphImage;
    NSColor *_glyphTintColor;
    NSImage *_selectedGlyphImage;
    MKFeatureVisibility _titleVisibility;
    MKFeatureVisibility _subtitleVisibility;
    BOOL _animatesWhenAdded;
}

@property (nonatomic, copy, nullable) NSColor *markerTintColor;
@property (nonatomic, copy, nullable) NSString *glyphText;
@property (nonatomic, copy, nullable) NSImage *glyphImage;
@property (nonatomic, copy, nullable) NSColor *glyphTintColor;
@property (nonatomic, copy, nullable) NSImage *selectedGlyphImage;
@property (nonatomic) MKFeatureVisibility titleVisibility;
@property (nonatomic) MKFeatureVisibility subtitleVisibility;
@property (nonatomic) BOOL animatesWhenAdded;

@end

NS_ASSUME_NONNULL_END

#endif
