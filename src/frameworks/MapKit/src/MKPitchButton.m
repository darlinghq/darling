/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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
// MAPKIT_UIKIT is set for the Mac Catalyst framework, whose views stand on UIKit.
#if MAPKIT_UIKIT
#import <UIKit/UIKit.h>
#define PLATFORM_VIEW UIView
#define PLATFORM_ZERO_RECT CGRectZero
#else
#import <AppKit/AppKit.h>
#define PLATFORM_VIEW NSView
#define PLATFORM_ZERO_RECT NSZeroRect
#endif
#import <MapKit/MKFeatureVisibility.h>
#import <objc/runtime.h>

@class MKMapView;

// The button that tilts the map; Journal links it. MKMapView cannot pitch yet, so it draws nothing and stays hidden, as a
// new one is in an AppKit process on macOS 26.7.3 (frame zero, visibility adaptive; Catalyst was not measured). Test: tests/src/mapkit_pitch_button.m
@interface MKPitchButton : PLATFORM_VIEW
{
@private
    MKMapView *_mapView;
    MKFeatureVisibility _visibility;
}
@property (nonatomic, weak) MKMapView *mapView;
@property (nonatomic, assign) MKFeatureVisibility visibility;
@end

@implementation MKPitchButton

@synthesize visibility = _visibility;

+ (instancetype)pitchButtonWithMapView:(MKMapView *)mapView
{
    MKPitchButton *button = [[[self alloc] initWithFrame:PLATFORM_ZERO_RECT] autorelease];
    button.mapView = mapView;
    button.hidden = YES;
    return button;
}

- (MKMapView *)mapView
{
    return objc_loadWeak(&_mapView);
}

- (void)setMapView:(MKMapView *)mapView
{
    objc_storeWeak(&_mapView, mapView);
}

- (void)dealloc
{
    objc_storeWeak(&_mapView, nil);
    [super dealloc];
}

@end
