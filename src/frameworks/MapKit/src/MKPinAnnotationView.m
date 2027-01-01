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

#import <MapKit/MKPinAnnotationView.h>
#import "MKAnnotationDrawing.h"
#import "MKAnnotationViewSize.h"
#import "MKOverlayInternal.h"

#if MAPKIT_UIKIT
#define SRGB(r, g, b) [UIColor colorWithRed:(r) / 255.0 green:(g) / 255.0 blue:(b) / 255.0 alpha:1.0]
#else
#define SRGB(r, g, b) [NSColor colorWithSRGBRed:(r) / 255.0 green:(g) / 255.0 blue:(b) / 255.0 alpha:1.0]
#endif

// Colors, offsets and size: what macOS 26.7.3 answers to a program using the
// public API. pinColor is another view of pinTintColor, not a second setting.
// GUESS: animatesDrop starts NO.
@implementation MKPinAnnotationView

@synthesize animatesDrop = _animatesDrop;

+ (MKPlatformColor *)redPinColor
{
    return SRGB(255, 56, 60);
}

+ (MKPlatformColor *)greenPinColor
{
    return SRGB(52, 199, 89);
}

+ (MKPlatformColor *)purplePinColor
{
#if MAPKIT_UIKIT
    return SRGB(201, 105, 224);
#else
    return SRGB(203, 48, 224);
#endif
}

- (instancetype)initWithAnnotation:(id<MKAnnotation>)annotation reuseIdentifier:(NSString *)reuseIdentifier
{
    if ((self = [super initWithAnnotation:annotation reuseIdentifier:reuseIdentifier])) {
        MKSetAnnotationViewSize(self, CGSizeMake(32, 39));
        self.centerOffset = CGPointMake(8, -15);
        self.calloutOffset = CGPointMake(-8, 0);
    }
    return self;
}

// QUIRK: a pin keeps its size and its look with an image. Tier 2 (black-box), macOS 26.7.3,
// tests/src/mapkit_annotation_drawing.m.
- (void)setImage:(MKPlatformImage *)image
{
    CGSize size = self.bounds.size;
    [super setImage:image];
    MKSetAnnotationViewSize(self, size);
    [self _darlingPlaceAgain];
}

- (MKPlatformColor *)pinTintColor
{
    @synchronized (self) {
        return [[(_pinTintColor ?: [MKPinAnnotationView redPinColor]) retain] autorelease];
    }
}

- (void)setPinTintColor:(MKPlatformColor *)pinTintColor
{
    @synchronized (self) {
        [pinTintColor retain];
        [_pinTintColor release];
        _pinTintColor = pinTintColor;
    }
    [self _darlingNeedsDisplay];
}

// A ball in the tint color on a grey needle. The needle ends at the place of the annotation.
// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_annotation_drawing.m: where it paints, and the tint. GUESS: the shape.
- (void)drawRect:(CGRect)dirtyRect
{
    // Not super, which draws the image.
    CGContextRef context = DarlingMKContext();
    CGContextSaveGState(context);
    CGContextSetFillColorWithColor(context, [MKPlatformColor colorWithRed:0.65 green:0.68 blue:0.69 alpha:1.0].CGColor);
    CGContextFillRect(context, DarlingMKRect(self, 6.5, 12, 2, 24));
    CGContextSetFillColorWithColor(context, self.pinTintColor.CGColor);
    CGContextFillEllipseInRect(context, DarlingMKRect(self, 1, 1, 13, 13));
    CGContextRestoreGState(context);
}

// A tint that is none of the three colors reads as red.
- (MKPinAnnotationColor)pinColor
{
    MKPlatformColor *tint = self.pinTintColor;
    if ([tint isEqual:[MKPinAnnotationView greenPinColor]]) {
        return MKPinAnnotationColorGreen;
    }
    if ([tint isEqual:[MKPinAnnotationView purplePinColor]]) {
        return MKPinAnnotationColorPurple;
    }
    return MKPinAnnotationColorRed;
}

- (void)setPinColor:(MKPinAnnotationColor)pinColor
{
    switch (pinColor) {
    case MKPinAnnotationColorGreen:
        self.pinTintColor = [MKPinAnnotationView greenPinColor];
        break;
    case MKPinAnnotationColorPurple:
        self.pinTintColor = [MKPinAnnotationView purplePinColor];
        break;
    default:
        self.pinTintColor = [MKPinAnnotationView redPinColor];
        break;
    }
}

- (void)dealloc
{
    [_pinTintColor release];
    [super dealloc];
}

@end
