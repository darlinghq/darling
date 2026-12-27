// CFLAGS: -framework MapKit -framework AppKit -framework Foundation -fno-objc-arc
//
// MKPitchButton, which Journal links. The macOS SDK headers do not declare it, so it is looked up at run time. Also passes on
// macOS 26.7.3. Prints PASS, or the failures with a non-zero exit status.
#import <AppKit/AppKit.h>
#import <MapKit/MapKit.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

@interface NSView (PitchButton)
+ (instancetype)pitchButtonWithMapView:(MKMapView *)mapView;
@property (nonatomic, weak) MKMapView *mapView;
@property (nonatomic, assign) NSInteger visibility;
@end

int main(void)
{
    NSView *button = nil;
    MKMapView *map = nil;
    @autoreleasepool {
        [NSApplication sharedApplication];
        Class class = NSClassFromString(@"MKPitchButton");
        CHECK(class != Nil && [class superclass] == [NSView class]);
        if (class == Nil)
            return 1;
        map = [[MKMapView alloc] initWithFrame:NSMakeRect(0, 0, 300, 200)];
        button = [[class pitchButtonWithMapView:map] retain];
        CHECK([button isKindOfClass:class]);
        CHECK(button.mapView == map);
        CHECK(button.hidden);
        CHECK(NSEqualRects(button.frame, NSZeroRect));
        CHECK(button.visibility == 0);
        button.visibility = 1;
        CHECK(button.visibility == 1);
        button.mapView = nil;
        CHECK(button.mapView == nil);
        CHECK([[class pitchButtonWithMapView:nil] mapView] == nil);

        // The map is not retained.
        NSUInteger count = [map retainCount];
        button.mapView = map;
        CHECK([map retainCount] == count);
        CHECK(button.mapView == map);
    }
    [map release];
    // On macOS a released map view goes away only once the run loop has run, with or without a button.
    BOOL gone = NO;
    for (int i = 0; i < 50 && !gone; i++) {
        @autoreleasepool {
            gone = button.mapView == nil;
            if (!gone)
                [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
        }
    }
    CHECK(gone);
    [button release];
    puts(failures ? "FAILED" : "PASS");
    return failures != 0;
}
