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
#import "MKAnnotationDrawing.h"
#import "MKAnnotationViewSize.h"
#import "MKOverlayInternal.h"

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

// Offset and size: what macOS 26.7.3 answers to a program using the public API.
- (instancetype)initWithAnnotation:(id<MKAnnotation>)annotation reuseIdentifier:(NSString *)reuseIdentifier
{
    if ((self = [super initWithAnnotation:annotation reuseIdentifier:reuseIdentifier])) {
#if MAPKIT_UIKIT
        MKSetAnnotationViewSize(self, CGSizeMake(33, 36.8003));
        self.centerOffset = CGPointMake(0, -18.4002);
#else
        MKSetAnnotationViewSize(self, CGSizeMake(40, 44.6065));
        self.centerOffset = CGPointMake(0, -22.3032);
#endif
    }
    return self;
}

- (void)setMarkerTintColor:(MKPlatformColor *)markerTintColor
{
    if (markerTintColor == _markerTintColor)
        return;
    [_markerTintColor release];
    _markerTintColor = [markerTintColor copy];
    [self _darlingNeedsDisplay];
}

- (void)setGlyphText:(NSString *)glyphText
{
    if (glyphText == _glyphText)
        return;
    [_glyphText release];
    _glyphText = [glyphText copy];
    [self _darlingNeedsDisplay];
}

- (void)setGlyphImage:(MKPlatformImage *)glyphImage
{
    if (glyphImage == _glyphImage)
        return;
    [_glyphImage release];
    _glyphImage = [glyphImage copy];
    [self _darlingForgetGlyph];
    [self _darlingNeedsDisplay];
}

- (void)setGlyphTintColor:(MKPlatformColor *)glyphTintColor
{
    if (glyphTintColor == _glyphTintColor)
        return;
    [_glyphTintColor release];
    _glyphTintColor = [glyphTintColor copy];
    [self _darlingForgetGlyph];
    [self _darlingNeedsDisplay];
}

- (void)setSelectedGlyphImage:(MKPlatformImage *)selectedGlyphImage
{
    if (selectedGlyphImage == _selectedGlyphImage)
        return;
    [_selectedGlyphImage release];
    _selectedGlyphImage = [selectedGlyphImage copy];
    [self _darlingForgetGlyph];
    [self _darlingNeedsDisplay];
}

- (void)setSelected:(BOOL)selected animated:(BOOL)animated
{
    [super setSelected:selected animated:animated];
    [self _darlingForgetGlyph];
    [self _darlingNeedsDisplay];
}

- (void)setTitleVisibility:(MKFeatureVisibility)titleVisibility
{
    _titleVisibility = titleVisibility;
    [self _darlingRedrawMap];
}

- (void)setHidden:(BOOL)hidden
{
    [super setHidden:hidden];
    [self _darlingRedrawMap];
}

// The tint can depend on the appearance.
#if MAPKIT_UIKIT
- (void)traitCollectionDidChange:(UITraitCollection *)previous
{
    [super traitCollectionDidChange:previous];
#else
- (void)viewDidChangeEffectiveAppearance
{
    [super viewDidChangeEffectiveAppearance];
#endif
    [self _darlingForgetGlyph];
    [self _darlingNeedsDisplay];
}

- (void)_darlingForgetGlyph
{
    [_tintedGlyph release];
    _tintedGlyph = nil;
}

// The glyph is a template: only its shape shows, in the tint color. The result is kept, as the map redraws often.
- (MKPlatformImage *)_darlingTintedGlyph:(MKPlatformImage *)glyph size:(CGSize)size color:(MKPlatformColor *)color
{
#if MAPKIT_UIKIT
    CGFloat scale = self.window != nil ? self.window.screen.scale : 1.0;
#else
    CGFloat scale = self.window != nil ? self.window.backingScaleFactor : 1.0;
#endif
    scale = fmax(1.0, scale);
    if (_tintedGlyph != nil && CGSizeEqualToSize(_tintedGlyphSize, size) && _tintedGlyphScale == scale)
        return _tintedGlyph;
    [self _darlingForgetGlyph];
    _tintedGlyphSize = size;
    _tintedGlyphScale = scale;
#if MAPKIT_UIKIT
    CGRect rect = CGRectMake(0, 0, size.width, size.height);
    UIGraphicsBeginImageContextWithOptions(size, NO, scale);
    [glyph drawInRect:rect];
    [color setFill];
    UIRectFillUsingBlendMode(rect, kCGBlendModeSourceIn);
    _tintedGlyph = [UIGraphicsGetImageFromCurrentImageContext() retain];
    UIGraphicsEndImageContext();
#else
    NSBitmapImageRep *bitmap = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:(NSInteger)ceil(size.width * scale)
        pixelsHigh:(NSInteger)ceil(size.height * scale) bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
        colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0] autorelease];
    NSGraphicsContext *context = [NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext:context];
    // In pixels, whether or not the context takes the size of the bitmap in points into account.
    CGRect pixels = CGRectMake(0, 0, bitmap.pixelsWide, bitmap.pixelsHigh);
    DarlingMKDrawImage(glyph, pixels);
    [color set];
    NSRectFillUsingOperation(pixels, NSCompositingOperationSourceIn);
    [context flushGraphics];
    [NSGraphicsContext restoreGraphicsState];
    bitmap.size = size;
    _tintedGlyph = [[NSImage alloc] initWithSize:size];
    [_tintedGlyph addRepresentation:bitmap];
#endif
    return _tintedGlyph;
}

// White is the default color of a glyph.
- (void)_darlingDrawGlyphInContext:(CGContextRef)context middle:(CGFloat)middle
{
    MKPlatformColor *tint = _glyphTintColor ?: [MKPlatformColor whiteColor];
    MKPlatformImage *image = (self.selected ? _selectedGlyphImage : nil) ?: _glyphImage;
    if (image != nil) {
        // GUESS: an image larger than half of the balloon is made smaller.
        CGFloat width = image.size.width, height = image.size.height;
        CGFloat scale = fmin(1.0, middle / fmax(1.0, fmax(width, height)));
        CGSize size = CGSizeMake(fmax(1.0, width * scale), fmax(1.0, height * scale));
        DarlingMKDrawImage([self _darlingTintedGlyph:image size:size color:tint],
            DarlingMKRect(self, middle - size.width / 2, middle - size.height / 2, size.width, size.height));
    } else if (_glyphText.length > 0) {
        CGFloat size = middle * 0.8;
        CGSize text = [_glyphText sizeWithAttributes:DarlingMKTextAttributes(size, tint)];
        size *= fmin(1.0, middle * 1.6 / fmax(1.0, text.width));
        NSDictionary *attributes = DarlingMKTextAttributes(size, tint);
        text = [_glyphText sizeWithAttributes:attributes];
        [_glyphText drawInRect:DarlingMKRect(self, middle - text.width / 2, middle - text.height / 2, text.width, text.height)
                withAttributes:attributes];
    } else {
        // GUESS: without a glyph, macOS shows a symbol of its own. This is a dot.
        CGContextSetFillColorWithColor(context, tint.CGColor);
        CGContextFillEllipseInRect(context, DarlingMKRect(self, middle * 0.65, middle * 0.65, middle * 0.7, middle * 0.7));
    }
}

// A balloon as wide as the view, with its tip at the bottom, over the image if there is one.
// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_annotation_drawing.m: where it paints, that the tint fills it, and that
// the glyph is white. GUESS: the exact shape, and the default color, which is flat here.
- (void)drawRect:(CGRect)dirtyRect
{
    [super drawRect:dirtyRect];
    CGContextRef context = DarlingMKContext();
    CGFloat width = self.bounds.size.width, height = self.bounds.size.height, middle = width / 2;
    MKPlatformColor *tint = _markerTintColor;
    if (tint == nil)
        tint = [MKPlatformColor colorWithRed:235 / 255.0 green:75 / 255.0 blue:98 / 255.0 alpha:1.0];
    CGContextSaveGState(context);
    CGContextSetFillColorWithColor(context, tint.CGColor);
    CGContextFillEllipseInRect(context, DarlingMKRect(self, 0, 0, width, width));
    CGPoint points[] = {
        DarlingMKPoint(self, middle * 0.7, width * 0.97), DarlingMKPoint(self, middle, height), DarlingMKPoint(self, middle * 1.3, width * 0.97)
    };
    CGContextAddLines(context, points, 3);
    CGContextFillPath(context);
    [self _darlingDrawGlyphInContext:context middle:middle];
    CGContextRestoreGState(context);
}

- (void)dealloc
{
    [_markerTintColor release];
    [_glyphText release];
    [_glyphImage release];
    [_glyphTintColor release];
    [_selectedGlyphImage release];
    [_tintedGlyph release];
    [super dealloc];
}

@end
