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

#ifndef _MKPinAnnotationView_H_
#define _MKPinAnnotationView_H_

#import <Foundation/Foundation.h>
// macOS only: these headers use AppKit types.
#import <AppKit/NSColor.h>
#import <MapKit/MKAnnotationView.h>

NS_ASSUME_NONNULL_BEGIN

// GUESS: the numbers follow the order in which the constants are documented.
// NOT TO BE MERGED before they are confirmed on macOS.
// Deprecated in macOS 10.11: use pinTintColor.
typedef NS_ENUM(NSUInteger, MKPinAnnotationColor) {
    MKPinAnnotationColorRed = 0,
    MKPinAnnotationColorGreen,
    MKPinAnnotationColorPurple,
};

// Holds the pin's configuration. It does not draw or animate a pin.
// Deprecated in macOS 13.0, with the members below except pinColor, which was
// deprecated in 10.11: use MKAnnotationView for a custom annotation.
@interface MKPinAnnotationView : MKAnnotationView
{
@private
    NSColor *_pinTintColor;
    MKPinAnnotationColor _pinColor;
    BOOL _animatesDrop;
}

+ (NSColor *)redPinColor;
+ (NSColor *)greenPinColor;
+ (NSColor *)purplePinColor;

@property (atomic, strong, null_resettable) NSColor *pinTintColor;
@property (nonatomic) BOOL animatesDrop;
@property (nonatomic) MKPinAnnotationColor pinColor;

@end

NS_ASSUME_NONNULL_END

#endif
