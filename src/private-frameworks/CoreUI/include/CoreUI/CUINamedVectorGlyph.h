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

#import <CoreUI/CUINamedLookup.h>
#import <CoreGraphics/CoreGraphics.h>

// A rendition of a custom symbol: an SVG glyph of one weight and size, normalized to a nominal point size of 13
// (its viewBox is the size in points of the symbol's content at 13 points).
@interface CUINamedVectorGlyph : CUINamedLookup {
    NSData *_svgData;
    double _scale;
    double _pointSize;
    NSInteger _glyphWeight;
    NSInteger _glyphSize;
}

- (double)scale;
- (double)pointSize;
// 1 (ultralight) to 9 (black).
- (NSInteger)glyphWeight;
// 1 small, 2 medium, 3 large.
- (NSInteger)glyphSize;
// The font weight (as NSFontWeight values go) of the glyph's weight.
- (double)glyphContinuousWeight;
// Darling: the SVG document's text (decompressed), for the renderer of the UI framework.
- (NSData *)_svgData;

@end
