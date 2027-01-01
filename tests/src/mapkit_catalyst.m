// CFLAGS: -framework Foundation -framework CoreGraphics -fno-objc-arc
//
// The Mac Catalyst MapKit: its views stand on UIKit, and it has private names of its own that the Maps app links.
// Also passes on macOS 26.7.3 in a Mac Catalyst process. Prints PASS, or the failures with a non-zero exit status.
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static void *address(const char *name)
{
	void *result = dlsym(RTLD_DEFAULT, name);
	if (!result) {
		printf("FAIL %s: missing\n", name);
		failures++;
	}
	return result;
}

static const char *const classes[][2] = {
	{ "MKAnnotationView", "UIView" },
	{ "MKPinAnnotationView", "MKAnnotationView" },
	{ "MKMarkerAnnotationView", "MKAnnotationView" },
	{ "MKUserLocationView", "MKAnnotationView" },
	{ "MKMapView", "UIView" },
	{ "MKCompassButton", "UIView" },
	{ "MKPitchControl", "UIView" },
	{ "MKZoomControl", "UIView" },
	{ "MKLookAroundViewController", "UIViewController" },
	{ "MKViewWithHairline", "UIView" },
	{ "_MKUILabel", "UILabel" },
	{ "_MKTableViewController", "UITableViewController" },
	// Private names that the Maps app links
	{ "_MKPuckAnnotationView", "MKAnnotationView" },
	{ "_MKUserLocationView", "_MKPuckAnnotationView" },
	{ "_MKGradientView", "UIView" },
	{ "MKUGCCallToActionViewAppearance", "NSObject" },
	{ "MKAppLaunchController", "NSObject" },
	{ "MKApplicationStateMonitor", "NSObject" },
	{ "MKArtworkLabelView", "_MKUILabel" },
	{ "MKCatalystButton", "UIButton" },
	{ "MKCollectionBatchCell", "UICollectionViewCell" },
	{ "MKCollectionsCarouselView", "UIView" },
	{ "MKExploreGuidesReusableView", "UICollectionReusableView" },
	{ "MKIncidentsViewController", "_MKTableViewController" },
	{ "MKLookAroundContainerView", "UIView" },
	{ "MKLookAroundView", "UIView" },
	{ "MKMapsSuggestionsPredictor", "NSObject" },
	{ "MKPlaceCollectionCell", "UICollectionViewCell" },
	{ "MKPlaceCollectionImageProvider", "NSObject" },
	{ "MKPlaceCollectionsLogicController", "NSObject" },
	{ "MKPlaceCollectionsPublisherIconManager", "NSObject" },
	{ "MKPlaceCollectionsSizeController", "NSObject" },
	{ "MKPlaceCollectionViewModel", "NSObject" },
	{ "MKPlaceCompactCollectionCell", "UICollectionViewCell" },
	{ "MKPlaceCompactCollectionSizeController", "NSObject" },
	{ "MKPlaceCompactCollectionsLogicController", "NSObject" },
	{ "MKPlaceCompactCollectionViewModel", "NSObject" },
	{ "MKTransitInfoPreloader", "NSObject" },
	{ "MKTransitItemIncidentView", "UIView" },
	{ "_MKURLBuilder", "NSObject" },
	{ "_MKURLHandler", "NSObject" },
	{ "_MKUserTrackingButton", "UIButton" },
};

static void checkClasses(void)
{
	for (size_t i = 0; i < sizeof(classes) / sizeof(*classes); i++) {
		Class class = objc_getClass(classes[i][0]);
		const char *super = class ? class_getName(class_getSuperclass(class)) : "none, class missing";
		if (strcmp(super, classes[i][1]) != 0) {
			printf("FAIL %s: superclass %s\n", classes[i][0], super);
			failures++;
		}
	}
}

@interface NSObject (AnnotationView)
- (id)initWithAnnotation:(id)annotation reuseIdentifier:(NSString *)identifier;
+ (id)compassButtonWithMapView:(id)mapView;
- (CGRect)frame;
- (CGPoint)centerOffset;
- (void)setImage:(id)image;
+ (id)imageWithCGImage:(CGImageRef)image;
+ (id)purplePinColor;
- (CGColorRef)CGColor;
@end

static CGRect annotationFrame(const char *name, CGPoint *offset)
{
	id view = [[[objc_getClass(name) alloc] initWithAnnotation: nil reuseIdentifier: @"view"] autorelease];
	*offset = [view centerOffset];
	return [view frame];
}

static BOOL near(double value, double expected)
{
	return value - expected < 0.001 && expected - value < 0.001;
}

static void checkViews(void)
{
	if (!objc_getClass("MKPinAnnotationView") || !objc_getClass("UIView"))
		return;
	CGPoint offset;
	CGRect pin = annotationFrame("MKPinAnnotationView", &offset);
	CHECK(pin.origin.x == -16 && pin.origin.y == -19.5 && pin.size.width == 32 && pin.size.height == 39);
	CHECK(offset.x == 8 && offset.y == -15);
	CGRect marker = annotationFrame("MKMarkerAnnotationView", &offset);
	CHECK(near(marker.origin.x, -16.5) && near(marker.origin.y, -18.4002) && marker.size.width == 33 && near(marker.size.height, 36.8003));
	CHECK(offset.x == 0 && near(offset.y, -18.4002));
	CGColorSpaceRef colors = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 12, 7, 8, 48, colors, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGImageRef pixels = CGBitmapContextCreateImage(context);
	id view = [[[objc_getClass("MKAnnotationView") alloc] initWithAnnotation: nil reuseIdentifier: @"view"] autorelease];
	[view setImage: [objc_getClass("UIImage") imageWithCGImage: pixels]];
	CGRect image = [view frame];
	CHECK(image.origin.x == -6 && image.origin.y == -3.5 && image.size.width == 12 && image.size.height == 7);
	CGImageRelease(pixels);
	CGContextRelease(context);
	CGColorSpaceRelease(colors);
	const CGFloat *purple = CGColorGetComponents([[objc_getClass("MKPinAnnotationView") purplePinColor] CGColor]);
	CHECK(purple && near(purple[0], 201 / 255.0) && near(purple[1], 105 / 255.0) && near(purple[2], 224 / 255.0));
	CGRect compass = [[objc_getClass("MKCompassButton") compassButtonWithMapView: nil] frame];
	CHECK(compass.size.width == 62 && compass.size.height == 62);
}

static void checkNames(void)
{
	const CGFloat *padding = address("_MKAttributionBadgePaddingVertical"), *height = address("MKPopoverSmallCalloutHeight");
	CHECK(padding && *padding == 4 && height && *height == 50);
	NSString **background = address("MKApplicationStateDidEnterBackgroundNotification");
	NSString **foreground = address("MKApplicationStateWillEnterForegroundNotification");
	CHECK(background && [*background isEqual: @"MKApplicationStateDidEnterBackgroundNotification"]);
	CHECK(foreground && [*foreground isEqual: @"MKApplicationStateWillEnterForegroundNotification"]);
	BOOL (*left)(NSUInteger) = address("MKLaneDirectionIsToTheLeft");
	for (NSUInteger i = 0; left && i < 300; i++) {
		BOOL expected = !(i == 0 || i == 1 || i == 2 || i == 4 || i == 8 || i == 256);
		if (!!left(i) != expected) {
			printf("FAIL lane direction %d\n", (int)i);
			failures++;
		}
	}
	void (*size)(BOOL) = address("MKSetControlsShouldUseMapsAppSpecificNonStandardControlSizeResolution");
	if (size)
		size(NO);
	// Not called: what these take is not known
	address("ImageForArtwork");
	address("ImageForArtworkDataSource");
	address("MKCreateBezierPathsForLane");
	address("MKManeuverArrowImage");
	address("MKCGRectFittingImageWithinSize");
	// A name that both frameworks have
	address("MKDefaultCompactManeuverMetrics");
}

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/iOSSupport/System/Library/Frameworks/MapKit.framework/MapKit", RTLD_NOW)) {
			printf("FAIL %s\n", dlerror());
			return 1;
		}
		checkClasses();
		checkViews();
		checkNames();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
