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

// GUESS: the three standard colors are the NSColor colors of the same name, the
// tint color starts red, pinColor starts red, animatesDrop starts NO, and
// pinColor and pinTintColor do not change each other.
@implementation MKPinAnnotationView

@synthesize animatesDrop = _animatesDrop;
@synthesize pinColor = _pinColor;

+ (NSColor *)redPinColor
{
    return [NSColor redColor];
}

+ (NSColor *)greenPinColor
{
    return [NSColor greenColor];
}

+ (NSColor *)purplePinColor
{
    return [NSColor purpleColor];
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

- (void)dealloc
{
    [_pinTintColor release];
    [super dealloc];
}

@end
