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

#import <MapKit/MKMarkerAnnotationView.h>

// GUESS: both visibilities start as adaptive and there is no glyph; only the
// nil tint colors and animatesWhenAdded = NO are documented.
@implementation MKMarkerAnnotationView

@synthesize markerTintColor = _markerTintColor;
@synthesize glyphText = _glyphText;
@synthesize glyphImage = _glyphImage;
@synthesize glyphTintColor = _glyphTintColor;
@synthesize selectedGlyphImage = _selectedGlyphImage;
@synthesize titleVisibility = _titleVisibility;
@synthesize subtitleVisibility = _subtitleVisibility;
@synthesize animatesWhenAdded = _animatesWhenAdded;

- (void)dealloc
{
    [_markerTintColor release];
    [_glyphText release];
    [_glyphImage release];
    [_glyphTintColor release];
    [_selectedGlyphImage release];
    [super dealloc];
}

@end
