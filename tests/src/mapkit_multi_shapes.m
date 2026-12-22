// CFLAGS: -framework MapKit -framework Foundation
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

// MapKit shapes: titles, coordinates and copies.
// Prints PASS when everything holds; the exit code is the number of failed checks.

#import <Foundation/Foundation.h>
#import <MapKit/MapKit.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static void test_point_annotation(void)
{
    CLLocationCoordinate2D where = { 1.0, 100.0 };
    NSMutableString *title = [NSMutableString stringWithString:@"here"];
    MKPointAnnotation *annotation = [[MKPointAnnotation alloc] initWithCoordinate:where title:title subtitle:@"below"];

    [title appendString:@" and there"];
    CHECK([[annotation title] isEqualToString:@"here"]);
    CHECK([[annotation subtitle] isEqualToString:@"below"]);
    CHECK([annotation coordinate].latitude == 1.0 && [annotation coordinate].longitude == 100.0);
    CHECK([annotation isKindOfClass:[MKShape class]]);

    where.latitude = -5.0;
    [annotation setCoordinate:where];
    CHECK([annotation coordinate].latitude == -5.0);
    [annotation release];

    annotation = [[MKPointAnnotation alloc] init];
    CHECK([annotation title] == nil && [annotation subtitle] == nil);
    CHECK([annotation coordinate].latitude == 0.0 && [annotation coordinate].longitude == 0.0);
    [annotation release];
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    test_point_annotation();
    [pool drain];
    if (failures == 0)
        printf("PASS\n");
    return failures;
}
