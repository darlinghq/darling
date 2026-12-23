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

// Adds the view to a superview, moves it and removes it again.
static void checkViewInHierarchy(NSView *view)
{
    NSView *parent = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 200, 200)] autorelease];
    [parent addSubview:view];
    CHECK(view.superview == parent);
    CHECK([parent.subviews containsObject:view]);
    [view setFrame:NSMakeRect(10, 20, 30, 40)];
    CHECK(NSEqualRects(view.frame, NSMakeRect(10, 20, 30, 40)));
    [view removeFromSuperview];
    CHECK(view.superview == nil);
    CHECK(parent.subviews.count == 0);

    SEL unknown = NSSelectorFromString(@"darlingUnknownSelector");
    CHECK(![view respondsToSelector:unknown]);
    CHECK([view performSelector:unknown] == nil);
    CHECK(![[view class] respondsToSelector:unknown]);
    CHECK([[view class] performSelector:unknown] == nil);
}

static void checkPinAnnotationView(void)
{
    CHECK(MKPinAnnotationColorRed == 0);
    CHECK(MKPinAnnotationColorGreen == 1);
    CHECK(MKPinAnnotationColorPurple == 2);

    MKPinAnnotationView *pin = [[[MKPinAnnotationView alloc] initWithAnnotation:nil reuseIdentifier:@"pin"] autorelease];
    CHECK([pin isKindOfClass:[MKAnnotationView class]]);
    CHECK([pin.reuseIdentifier isEqualToString:@"pin"]);
    CHECK(pin.isEnabled);
    CHECK(!pin.animatesDrop);
    CHECK(pin.pinColor == MKPinAnnotationColorRed);
    CHECK([pin.pinTintColor isEqual:[MKPinAnnotationView redPinColor]]);
    CHECK([[MKPinAnnotationView redPinColor] isEqual:[NSColor redColor]]);
    CHECK([[MKPinAnnotationView greenPinColor] isEqual:[NSColor greenColor]]);
    CHECK([[MKPinAnnotationView purplePinColor] isEqual:[NSColor purpleColor]]);

    pin.animatesDrop = YES;
    pin.pinColor = MKPinAnnotationColorPurple;
    CHECK([pin.pinTintColor isEqual:[MKPinAnnotationView redPinColor]]);
    pin.pinTintColor = [NSColor blueColor];
    CHECK(pin.animatesDrop);
    CHECK(pin.pinColor == MKPinAnnotationColorPurple);
    CHECK([pin.pinTintColor isEqual:[NSColor blueColor]]);
    pin.pinTintColor = nil;
    CHECK([pin.pinTintColor isEqual:[MKPinAnnotationView redPinColor]]);
    pin.pinTintColor = [NSColor blueColor];
    [pin setValue:nil forKey:@"pinTintColor"];
    CHECK([pin.pinTintColor isEqual:[MKPinAnnotationView redPinColor]]);

    MKPinAnnotationView *plain = [[[MKPinAnnotationView alloc] init] autorelease];
    MKPinAnnotationView *framed = [[[MKPinAnnotationView alloc] initWithFrame:NSMakeRect(1, 2, 3, 4)] autorelease];
    CHECK(NSEqualRects(framed.frame, NSMakeRect(1, 2, 3, 4)));
    for (MKPinAnnotationView *other in @[ plain, framed ]) {
        CHECK(other.isEnabled);
        CHECK(!other.animatesDrop);
        CHECK(other.pinColor == MKPinAnnotationColorRed);
        CHECK([other.pinTintColor isEqual:[MKPinAnnotationView redPinColor]]);
    }

    checkViewInHierarchy(pin);
}

static void checkUserLocationView(void)
{
    MKUserLocationView *view = [[[MKUserLocationView alloc] initWithAnnotation:nil reuseIdentifier:@"user"] autorelease];
    CHECK([view isKindOfClass:[MKAnnotationView class]]);
    CHECK([view.reuseIdentifier isEqualToString:@"user"]);
    CHECK(view.annotation == nil);
    CHECK(view.image == nil);
    CHECK(view.isEnabled);

    checkViewInHierarchy(view);
}

int main(void)
{
    @autoreleasepool {
        checkPinAnnotationView();
        checkUserLocationView();
    }
    if (failures == 0) {
        printf("PASS\n");
    }
    return failures;
}
