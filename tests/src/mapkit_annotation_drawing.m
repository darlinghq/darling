// CFLAGS: -DDARLING=1 -framework MapKit -framework AppKit -framework CoreLocation -framework CoreGraphics -framework Foundation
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

// What annotation views draw: images, markers and pins. Reads the colors back from a bitmap.
#import <AppKit/AppKit.h>
#import <MapKit/MapKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

// Checks what look() has counted, and prints the counts if they are wrong.
#define CHECK_PIXELS(p, cond) do { if (!(cond)) { printf("FAIL line %d: %s: painted %d tinted %d white %d black %d, %d..%d %d..%d\n", \
    __LINE__, #cond, p.painted, p.tinted, p.white, p.blackened, p.minX, p.maxX, p.minY, p.maxY); failures++; } } while (0)

// Has the views ready before they are asked for.
@interface Delegate : NSObject <MKMapViewDelegate>
{
@public
    NSMutableDictionary *_views;
}
@end

@implementation Delegate
- (MKAnnotationView *)mapView:(MKMapView *)map viewForAnnotation:(id<MKAnnotation>)annotation
{
    return [_views objectForKey:annotation.title];
}
@end

typedef struct {
    int painted, tinted, white, blackened, minX, maxX, minY, maxY;
} Pixels;

static int isNear(NSColor *color, double red, double green, double blue, double tolerance)
{
    return fabs(color.redComponent - red) < tolerance && fabs(color.greenComponent - green) < tolerance &&
        fabs(color.blueComponent - blue) < tolerance;
}

// One pixel for each point, in no particular color profile: that of the screen changes the colors.
static NSBitmapImageRep *draw(NSView *view)
{
    NSBitmapImageRep *bitmap = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:(NSInteger)view.bounds.size.width
        pixelsHigh:(NSInteger)view.bounds.size.height bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
        colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0] autorelease];
    [view displayIfNeeded];
    [view cacheDisplayInRect:view.bounds toBitmapImageRep:bitmap];
    return bitmap;
}

// Counts the pixels of a view, those near the given color, and the white and black ones. Rows count from the top.
static Pixels look(NSView *view, double red, double green, double blue, double tolerance)
{
    Pixels picture = { 0, 0, 0, 0, 10000, -1, 10000, -1 };
    NSBitmapImageRep *bitmap = draw(view);
    for (int y = 0; y < bitmap.pixelsHigh; y++) {
        for (int x = 0; x < bitmap.pixelsWide; x++) {
            NSColor *color = [[bitmap colorAtX:x y:y] colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
            if (color.alphaComponent < 0.5)
                continue;
            picture.painted++;
            picture.tinted += isNear(color, red, green, blue, tolerance);
            picture.white += isNear(color, 1, 1, 1, 0.1);
            picture.blackened += isNear(color, 0, 0, 0, 0.1);
            picture.minX = MIN(picture.minX, x);
            picture.maxX = MAX(picture.maxX, x);
            picture.minY = MIN(picture.minY, y);
            picture.maxY = MAX(picture.maxY, y);
        }
    }
    return picture;
}

static NSColor *rgb(double red, double green, double blue)
{
    return [NSColor colorWithSRGBRed:red green:green blue:blue alpha:1.0];
}

// Green, with a blue lower half.
static NSImage *makeImage(void)
{
    NSImage *image = [[[NSImage alloc] initWithSize:NSMakeSize(20, 10)] autorelease];
    [image lockFocus];
    [rgb(0, 1, 0) set];
    NSRectFill(NSMakeRect(0, 5, 20, 5));
    [rgb(0, 0, 1) set];
    NSRectFill(NSMakeRect(0, 0, 20, 5));
    [image unlockFocus];
    return image;
}

static id add(MKMapView *map, Delegate *delegate, NSString *title, Class viewClass)
{
    int index = (int)delegate->_views.count;
    MKPointAnnotation *annotation = [[[MKPointAnnotation alloc] init] autorelease];
    annotation.title = title;
    annotation.coordinate = CLLocationCoordinate2DMake(2.1 - 2 * (index / 5), -4 + 2 * (index % 5));
    MKAnnotationView *view = [[[viewClass alloc] initWithAnnotation:annotation reuseIdentifier:title] autorelease];
    [delegate->_views setObject:view forKey:title];
    [map addAnnotation:annotation];
    return view;
}

#ifdef DARLING
// Only for Darling: the map view draws the titles itself and has to know when. On macOS they are in views of their own.
@interface CountedMap : MKMapView
{
@public
    int _redraws;
}
@end

@implementation CountedMap
- (void)setNeedsDisplay:(BOOL)needsDisplay
{
    _redraws += needsDisplay;
    [super setNeedsDisplay:needsDisplay];
}
@end

// Whether there is something painted right below the marker.
static BOOL hasTitle(MKMapView *map, NSView *marker)
{
    NSBitmapImageRep *bitmap = draw(map);
    int left = (int)NSMinX(marker.frame), top = (int)NSMaxY(marker.frame), painted = 0;
    for (int y = top; y < top + 14; y++)
        for (int x = left; x < left + 40; x++)
            painted += [bitmap colorAtX:x y:y].alphaComponent > 0.5;
    return painted > 10;
}

#define CHECK_REDRAW(change) do { map->_redraws = 0; change; CHECK(map->_redraws > 0); } while (0)

static void checkTitles(void)
{
    Delegate *delegate = [[Delegate alloc] init];
    delegate->_views = [[NSMutableDictionary alloc] init];
    NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(50, 50, 600, 400) styleMask:NSWindowStyleMaskTitled
                                                     backing:NSBackingStoreBuffered defer:NO];
    CountedMap *map = [[CountedMap alloc] initWithFrame:NSMakeRect(0, 0, 600, 400)];
    map.delegate = delegate;
    window.contentView = map;
    [window orderFrontRegardless];
    map.region = MKCoordinateRegionMake(CLLocationCoordinate2DMake(0, 0), MKCoordinateSpanMake(8, 12));
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];
    MKMarkerAnnotationView *marker = nil;
    CHECK_REDRAW(marker = add(map, delegate, @"MMMM", [MKMarkerAnnotationView class]);
                 [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]]);
    MKPointAnnotation *annotation = [map.annotations objectAtIndex:0];
    CHECK(hasTitle(map, marker));
    CHECK_REDRAW(marker.titleVisibility = MKFeatureVisibilityHidden);
    CHECK(!hasTitle(map, marker));
    CHECK_REDRAW(marker.titleVisibility = MKFeatureVisibilityVisible);
    CHECK_REDRAW(marker.hidden = YES);
    CHECK(!hasTitle(map, marker));
    CHECK_REDRAW(marker.hidden = NO);
    CHECK(hasTitle(map, marker));
    CHECK_REDRAW(annotation.title = @"");
    CHECK(!hasTitle(map, marker));
    CHECK_REDRAW(annotation.title = @"WWWW");
    CHECK_REDRAW(annotation.coordinate = CLLocationCoordinate2DMake(0, 1));
    CHECK(hasTitle(map, marker));
    CHECK_REDRAW([map removeAnnotation:annotation]);
}
#endif

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        Delegate *delegate = [[Delegate alloc] init];
        delegate->_views = [[NSMutableDictionary alloc] init];
        NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(50, 50, 600, 400) styleMask:NSWindowStyleMaskTitled
                                                         backing:NSBackingStoreBuffered defer:NO];
        MKMapView *map = [[MKMapView alloc] initWithFrame:NSMakeRect(0, 0, 600, 400)];
        map.delegate = delegate;
        window.contentView = map;
        [window orderFrontRegardless];
        map.region = MKCoordinateRegionMake(CLLocationCoordinate2DMake(0, 0), MKCoordinateSpanMake(8, 12));

        MKAnnotationView *image = add(map, delegate, @"image", [MKAnnotationView class]);
        image.image = makeImage();
        MKAnnotationView *stretched = add(map, delegate, @"stretched", [MKAnnotationView class]);
        stretched.image = makeImage();
        [stretched setFrameSize:NSMakeSize(40, 40)];
        MKAnnotationView *empty = add(map, delegate, @"empty", [MKAnnotationView class]);
        [empty setFrameSize:NSMakeSize(20, 20)];
        MKMarkerAnnotationView *marker = add(map, delegate, @"marker", [MKMarkerAnnotationView class]);
        MKMarkerAnnotationView *blue = add(map, delegate, @"blue", [MKMarkerAnnotationView class]);
        blue.markerTintColor = rgb(0, 0, 1);
        MKMarkerAnnotationView *text = add(map, delegate, @"text", [MKMarkerAnnotationView class]);
        text.glyphText = @"MM";
        text.glyphTintColor = rgb(0, 0, 0);
        MKMarkerAnnotationView *glyph = add(map, delegate, @"glyph", [MKMarkerAnnotationView class]);
        glyph.glyphImage = makeImage();
        MKMarkerAnnotationView *black = add(map, delegate, @"black", [MKMarkerAnnotationView class]);
        black.glyphImage = makeImage();
        black.glyphTintColor = rgb(0, 0, 0);
        MKPinAnnotationView *pin = add(map, delegate, @"pin", [MKPinAnnotationView class]);
        MKPinAnnotationView *purple = add(map, delegate, @"purple", [MKPinAnnotationView class]);
        purple.pinTintColor = [MKPinAnnotationView purplePinColor];
        MKPinAnnotationView *pinWithImage = add(map, delegate, @"pin with image", [MKPinAnnotationView class]);
        pinWithImage.image = makeImage();
        MKMarkerAnnotationView *markerWithImage = add(map, delegate, @"marker with image", [MKMarkerAnnotationView class]);
        markerWithImage.image = makeImage();
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:3]];

        // An image fills its view, whatever its size, and is upright.
        Pixels p = look(image, 0, 1, 0, 0.1);
        CHECK_PIXELS(p, p.painted == 200 && p.tinted == 100);
        p = look(stretched, 0, 1, 0, 0.1);
        // How many rows the two colors share between them depends on how the image is scaled.
        CHECK_PIXELS(p, p.painted == 1600 && abs(p.tinted - 800) <= 80);
        NSBitmapImageRep *bitmap = draw(image);
        CHECK([[bitmap colorAtX:bitmap.pixelsWide / 2 y:1] colorUsingColorSpace:[NSColorSpace sRGBColorSpace]].greenComponent > 0.9);
        CHECK(look(empty, 0, 0, 0, 0.1).painted == 0);

        // A balloon as wide as the view with a tip below, and something white in it.
        p = look(marker, 0.92, 0.29, 0.4, 0.25);
        CHECK_PIXELS(p, p.painted > 1200 && p.painted < 1400 && p.minX == 0 && p.maxX == 39 && p.minY == 0 && p.maxY >= 42);
        CHECK_PIXELS(p, p.tinted > 500 && p.white > 50);
        p = look(blue, 0.12, 0.12, 0.9, 0.3);
        CHECK_PIXELS(p, p.painted > 1200 && p.tinted > 500);
        p = look(text, 0.92, 0.29, 0.4, 0.25);
        CHECK_PIXELS(p, p.tinted > 400 && p.blackened > 20);

        // The image of a glyph gives only its shape.
        p = look(glyph, 0, 1, 0, 0.2);
        CHECK_PIXELS(p, p.tinted == 0 && p.white > 100);
        p = look(black, 0, 1, 0, 0.2);
        CHECK_PIXELS(p, p.tinted == 0 && p.blackened > 100);

        p = look(pin, 1, 56 / 255.0, 60 / 255.0, 0.1);
        CHECK_PIXELS(p, p.tinted > 80 && p.minX <= 2 && p.maxX >= 12 && p.maxX <= 14 && p.minY <= 2 && p.maxY >= 34);
        p = look(purple, 203 / 255.0, 48 / 255.0, 224 / 255.0, 0.1);
        CHECK_PIXELS(p, p.tinted > 80);

        // A pin ignores an image, a marker is drawn over it.
        CHECK(NSEqualSizes(pinWithImage.frame.size, NSMakeSize(32, 39)));
        p = look(pinWithImage, 1, 56 / 255.0, 60 / 255.0, 0.1);
        CHECK_PIXELS(p, p.tinted > 80 && p.painted < 300);
        CHECK(NSEqualSizes(markerWithImage.frame.size, NSMakeSize(20, 10)));
        p = look(markerWithImage, 0, 1, 0, 0.25);
        CHECK_PIXELS(p, p.painted == 200 && p.tinted > 5 && p.tinted < 100);

        // A view uses the colors and the image that it has now.
        blue.markerTintColor = rgb(0, 1, 0);
        image.image = nil;
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:1]];
        p = look(blue, 0.12, 0.9, 0.12, 0.35);
        CHECK_PIXELS(p, p.tinted > 350);
        CHECK(look(image, 0, 1, 0, 0.1).painted == 0);
#ifdef DARLING
        checkTitles();
#endif
    }
    printf(failures == 0 ? "PASS\n" : "%d failures\n", failures);
    return failures != 0;
}
