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

int main(void)
{
    @autoreleasepool {
        CHECK(MKMapFeatureTypePointOfInterest == 0);
        CHECK(MKMapFeatureTypeTerritory == 1);
        CHECK(MKMapFeatureTypePhysicalFeature == 2);

        CHECK([MKMapFeatureAnnotation conformsToProtocol:@protocol(MKAnnotation)]);
        for (NSString *name in @[ @"coordinate", @"title", @"subtitle", @"featureType", @"iconStyle", @"pointOfInterestCategory" ]) {
            CHECK([MKMapFeatureAnnotation instancesRespondToSelector:NSSelectorFromString(name)]);
        }
        CHECK(![MKMapFeatureAnnotation instancesRespondToSelector:@selector(setCoordinate:)]);
        CHECK([MKIconStyle instancesRespondToSelector:@selector(backgroundColor)]);
        CHECK([MKIconStyle instancesRespondToSelector:@selector(image)]);

        MKIconStyle *style = [[[MKIconStyle alloc] init] autorelease];
        CHECK(style != nil && style.backgroundColor == nil && style.image == nil);
        MKMapFeatureAnnotation *feature = [[MKMapFeatureAnnotation new] autorelease];
        CHECK(feature != nil);
        CHECK(feature.coordinate.latitude == 0 && feature.coordinate.longitude == 0);
        CHECK(feature.title == nil && feature.subtitle == nil);
        CHECK(feature.featureType == MKMapFeatureTypePointOfInterest);
        CHECK(feature.iconStyle == nil && feature.pointOfInterestCategory == nil);
    }
    if (failures == 0) {
        printf("PASS\n");
    }
    return failures;
}
