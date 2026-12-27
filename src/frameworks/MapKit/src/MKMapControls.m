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

#import <MapKit/MKCompassButton.h>
#import <MapKit/MKPitchControl.h>
#import <MapKit/MKZoomControl.h>
#import <objc/runtime.h>

// MKMapView cannot zoom, rotate or pitch yet, so these controls draw nothing and
// have nothing to click. They only keep their map view, without retaining it.

@implementation MKCompassButton

@synthesize compassVisibility = _compassVisibility;

+ (instancetype)compassButtonWithMapView:(MKMapView *)mapView
{
#if MAPKIT_UIKIT
    CGRect frame = CGRectMake(0, 0, 62, 62);
#else
    NSRect frame = NSZeroRect;
#endif
    MKCompassButton *control = [[[self alloc] initWithFrame:frame] autorelease];
    control.mapView = mapView;
    return control;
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

@implementation MKZoomControl

+ (instancetype)zoomControlWithMapView:(MKMapView *)mapView
{
    MKZoomControl *control = [[[self alloc] initWithFrame:NSZeroRect] autorelease];
    control.mapView = mapView;
    return control;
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

@implementation MKPitchControl

+ (instancetype)pitchControlWithMapView:(MKMapView *)mapView
{
    MKPitchControl *control = [[[self alloc] initWithFrame:NSZeroRect] autorelease];
    control.mapView = mapView;
    return control;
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
