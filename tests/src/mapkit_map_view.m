// CFLAGS: -DDARLING=1 -framework MapKit -framework AppKit -framework Foundation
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
        NSView *parent = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 200, 200)] autorelease];
        MKMapView *map = [[[MKMapView alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)] autorelease];
        CHECK([map isKindOfClass:[NSView class]]);

        [parent addSubview:map];
        CHECK(map.superview == parent);
        CHECK([parent.subviews containsObject:map]);
        [map setFrame:NSMakeRect(10, 20, 30, 40)];
        CHECK(NSEqualRects(map.frame, NSMakeRect(10, 20, 30, 40)));
        [map removeFromSuperview];
        CHECK(map.superview == nil);
        CHECK(parent.subviews.count == 0);

        CHECK([[[[MKMapView alloc] init] autorelease] isKindOfClass:[NSView class]]);
#ifdef DARLING
        // Darling's stubs answer messages they do not implement; macOS raises.
        SEL unknown = NSSelectorFromString(@"darlingUnknownSelector");
        CHECK(![map respondsToSelector:unknown]);
        CHECK([map performSelector:unknown] == nil);
#endif
    }
    if (failures == 0) {
        printf("PASS\n");
    }
    return failures;
}
