// CFLAGS: -framework MapKit -framework AppKit -framework Foundation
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

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <MapKit/MapKit.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static void test_control(Class cls, SEL factory)
{
    MKMapView *map = nil;
    NSView *control = nil;
    @autoreleasepool {
        map = [[MKMapView alloc] init];
        NSUInteger count = [map retainCount];
        control = [[cls performSelector:factory withObject:map] retain];
        CHECK([control isKindOfClass:cls]);
        CHECK([control isKindOfClass:[NSView class]]);
        CHECK([map retainCount] == count);
        CHECK([(MKZoomControl *)control mapView] == map);
    }
    [map release];
    @autoreleasepool {
        CHECK([(MKZoomControl *)control mapView] == nil);
    }
    [control release];
}

int main(void)
{
    @autoreleasepool {
        test_control([MKCompassButton class], @selector(compassButtonWithMapView:));
        test_control([MKZoomControl class], @selector(zoomControlWithMapView:));
        test_control([MKPitchControl class], @selector(pitchControlWithMapView:));

        MKMapView *map = [[[MKMapView alloc] init] autorelease];
        MKCompassButton *compass = [MKCompassButton compassButtonWithMapView:map];
        CHECK(compass.compassVisibility == MKFeatureVisibilityAdaptive);
        compass.compassVisibility = MKFeatureVisibilityHidden;
        CHECK(compass.compassVisibility == MKFeatureVisibilityHidden);
        compass.mapView = nil;
        CHECK(compass.mapView == nil);
        CHECK([[MKZoomControl zoomControlWithMapView:map] mapView] == map);
        CHECK([[MKPitchControl pitchControlWithMapView:map] mapView] == map);

        // The map view may be nil.
        CHECK([MKCompassButton compassButtonWithMapView:nil] != nil);
        CHECK([[MKZoomControl zoomControlWithMapView:nil] mapView] == nil);
        CHECK([[MKPitchControl pitchControlWithMapView:nil] mapView] == nil);
        CHECK(MKFeatureVisibilityAdaptive == 0 && MKFeatureVisibilityHidden == 1 && MKFeatureVisibilityVisible == 2);
    }
    if (failures == 0) {
        printf("PASS\n");
    }
    return failures;
}
