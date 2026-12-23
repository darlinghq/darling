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

// Colors, offsets and size: what macOS 26.7.3 answers to a program using the
// public API. pinColor is another view of pinTintColor, not a second setting.
// GUESS: animatesDrop starts NO.
@implementation MKPinAnnotationView

@synthesize animatesDrop = _animatesDrop;

+ (NSColor *)redPinColor
{
    return [NSColor colorWithSRGBRed:1.0 green:56 / 255.0 blue:60 / 255.0 alpha:1.0];
}

+ (NSColor *)greenPinColor
{
    return [NSColor colorWithSRGBRed:52 / 255.0 green:199 / 255.0 blue:89 / 255.0 alpha:1.0];
}

+ (NSColor *)purplePinColor
{
    return [NSColor colorWithSRGBRed:203 / 255.0 green:48 / 255.0 blue:224 / 255.0 alpha:1.0];
}

- (instancetype)initWithAnnotation:(id<MKAnnotation>)annotation reuseIdentifier:(NSString *)reuseIdentifier
{
    if ((self = [super initWithAnnotation:annotation reuseIdentifier:reuseIdentifier])) {
        [self setFrameSize:NSMakeSize(32, 39)];
        self.centerOffset = CGPointMake(8, -15);
        self.calloutOffset = CGPointMake(-8, 0);
    }
    return self;
}

- (NSColor *)pinTintColor
{
    @synchronized (self) {
        return [[(_pinTintColor ?: [MKPinAnnotationView redPinColor]) retain] autorelease];
    }
}

- (void)setPinTintColor:(NSColor *)pinTintColor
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
    NSColor *tint = self.pinTintColor;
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
