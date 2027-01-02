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
#include <math.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

@interface TestAnnotation : NSObject <MKAnnotation>
@end

@implementation TestAnnotation

- (CLLocationCoordinate2D)coordinate
{
    CLLocationCoordinate2D coordinate = { 46.5, 23.5 };
    return coordinate;
}

@end

int main(void)
{
    @autoreleasepool {
        CHECK(MKFeatureVisibilityAdaptive == 0);
        CHECK(MKFeatureVisibilityHidden == 1);
        CHECK(MKFeatureVisibilityVisible == 2);

        TestAnnotation *annotation = [[[TestAnnotation alloc] init] autorelease];
        NSMutableString *identifier = [NSMutableString stringWithString:@"marker"];
        MKMarkerAnnotationView *view = [[[MKMarkerAnnotationView alloc] initWithAnnotation:annotation reuseIdentifier:identifier] autorelease];
        [identifier appendString:@"-changed"];
        CHECK(view != nil);
        CHECK([view isKindOfClass:[MKAnnotationView class]]);
        CHECK([view isKindOfClass:[NSView class]]);
        CHECK(view.annotation == annotation);
        CHECK([view.reuseIdentifier isEqualToString:@"marker"]);

        CHECK(view.markerTintColor == nil);
        CHECK(view.glyphTintColor == nil);
        CHECK(view.glyphText == nil);
        CHECK(view.glyphImage == nil);
        CHECK(view.selectedGlyphImage == nil);
        CHECK(!view.animatesWhenAdded);
        CHECK(view.titleVisibility == MKFeatureVisibilityAdaptive);
        CHECK(view.subtitleVisibility == MKFeatureVisibilityAdaptive);

        NSMutableString *glyph = [NSMutableString stringWithString:@"A"];
        NSImage *image = [[[NSImage alloc] initWithSize:NSMakeSize(20, 20)] autorelease];
        view.glyphText = glyph;
        [glyph appendString:@"B"];
        CHECK([view.glyphText isEqualToString:@"A"]);
        view.markerTintColor = [NSColor redColor];
        view.glyphTintColor = [NSColor blueColor];
        view.glyphImage = image;
        view.selectedGlyphImage = image;
        view.titleVisibility = MKFeatureVisibilityHidden;
        view.subtitleVisibility = MKFeatureVisibilityVisible;
        view.animatesWhenAdded = YES;
        CHECK([view.markerTintColor isEqual:[NSColor redColor]]);
        CHECK([view.glyphTintColor isEqual:[NSColor blueColor]]);
        // Both are copy properties, so they hold copies of the image.
        CHECK(view.glyphImage != nil && view.glyphImage != image);
        CHECK(view.selectedGlyphImage != nil && view.selectedGlyphImage != image);
        CHECK(view.glyphImage != view.selectedGlyphImage);
        CHECK(view.titleVisibility == MKFeatureVisibilityHidden);
        CHECK(view.subtitleVisibility == MKFeatureVisibilityVisible);
        CHECK(view.animatesWhenAdded);

        view.annotation = nil;
        CHECK(view.annotation == nil);

        CHECK(view.isEnabled);
        view.enabled = NO;
        CHECK(!view.isEnabled);
        CHECK([[[[MKAnnotationView alloc] initWithFrame:NSZeroRect] autorelease] isEnabled]);
        CHECK(view.image == nil);
        CHECK(view.centerOffset.x == 0 && fabs(view.centerOffset.y + 22.3032) < 0.001);
        CHECK(view.frame.size.width == 40 && fabs(view.frame.size.height - 44.6065) < 0.001);
        CHECK(CGPointEqualToPoint(view.calloutOffset, CGPointZero));
        view.centerOffset = CGPointMake(1, 2);
        view.calloutOffset = CGPointMake(3, 4);
        CHECK(CGPointEqualToPoint(view.centerOffset, CGPointMake(1, 2)));
        CHECK(CGPointEqualToPoint(view.calloutOffset, CGPointMake(3, 4)));
        [view setFrameOrigin:NSMakePoint(5, 6)];
        view.image = image;
        CHECK(view.image == image);
        CHECK(NSEqualRects(view.frame, NSMakeRect(5, 6, 20, 20)));
        view.image = nil;
        CHECK(view.image == nil);

        NSView *parent = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)] autorelease];
        [parent addSubview:view];
        CHECK(view.superview == parent);
        [view removeFromSuperview];
        CHECK(view.superview == nil);

#ifdef DARLING
        // Darling's stubs answer messages they do not implement; macOS raises.
        SEL unknown = NSSelectorFromString(@"darlingUnknownSelector");
        CHECK(![view respondsToSelector:unknown]);
        CHECK([view performSelector:unknown] == nil);
#endif
    }
    if (failures == 0) {
        printf("PASS\n");
    }
    return failures;
}
