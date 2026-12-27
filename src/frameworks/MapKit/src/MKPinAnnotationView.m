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
#import "MKAnnotationViewSize.h"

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
