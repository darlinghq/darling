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
#import <MapKit/MKPlatformTypes.h>
#import <MapKit/MKAnnotationView.h>
#import <MapKit/MKFeatureVisibility.h>

NS_ASSUME_NONNULL_BEGIN

// Draws a balloon with a glyph. The map view draws the title below it, but not the subtitle. Nothing is animated.
@interface MKMarkerAnnotationView : MKAnnotationView
{
@private
    MKPlatformColor *_markerTintColor;
    NSString *_glyphText;
    MKPlatformImage *_glyphImage;
    MKPlatformColor *_glyphTintColor;
    MKPlatformImage *_selectedGlyphImage;
    MKPlatformImage *_tintedGlyph;
    CGSize _tintedGlyphSize;
    CGFloat _tintedGlyphScale;
    MKFeatureVisibility _titleVisibility;
    MKFeatureVisibility _subtitleVisibility;
    BOOL _animatesWhenAdded;
}

@property (nonatomic, copy, nullable) MKPlatformColor *markerTintColor;
@property (nonatomic, copy, nullable) NSString *glyphText;
@property (nonatomic, copy, nullable) MKPlatformImage *glyphImage;
@property (nonatomic, copy, nullable) MKPlatformColor *glyphTintColor;
@property (nonatomic, copy, nullable) MKPlatformImage *selectedGlyphImage;
@property (nonatomic) MKFeatureVisibility titleVisibility;
@property (nonatomic) MKFeatureVisibility subtitleVisibility;
@property (nonatomic) BOOL animatesWhenAdded;

@end

NS_ASSUME_NONNULL_END

#endif
