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

#ifndef _MKCompassButton_H_
#define _MKCompassButton_H_

#import <Foundation/Foundation.h>
// macOS only: these headers use AppKit types.
#import <AppKit/NSView.h>
#import <MapKit/MKFeatureVisibility.h>

NS_ASSUME_NONNULL_BEGIN

@class MKMapView;

// Draws nothing and does not respond to clicks while MKMapView has no map. Its
// size is zero and it has no intrinsic content size.
@interface MKCompassButton : NSView
{
@private
    MKMapView *_mapView;
    MKFeatureVisibility _compassVisibility;
}

+ (instancetype)compassButtonWithMapView:(nullable MKMapView *)mapView;

@property (nonatomic, weak, nullable) MKMapView *mapView;
// GUESS: the default is adaptive.
@property (nonatomic, assign) MKFeatureVisibility compassVisibility;

@end

NS_ASSUME_NONNULL_END

#endif
