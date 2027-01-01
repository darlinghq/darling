// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Results of the C functions of GeoServices, as macOS 26.7.3 gives them.
// Build on a Mac: clang geoservices.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>

typedef struct { double latitude, longitude; } Coordinate;
typedef struct { double latitude, longitude, altitude; } Coordinate3D;
typedef struct { Coordinate center; double latitudeDelta, longitudeDelta; } Region;
typedef struct { double x, y; } MapPoint;
typedef struct { double x, y, z; } MapPoint3D;
typedef struct { double x, y, width, height; } Rect4;
typedef struct { uint32_t index; float offset; } Place;
typedef struct { int32_t kind, detail; } Kind;

static void *framework;
static int failures;

// The function with this name; the program ends if there is none.
static void *function(const char *name)
{
	void *address = dlsym(framework, name);
	if (address) return address;
	printf("FAIL: %s is missing\nFAILED\n", name);
	exit(1);
}
#define CALL(type, name, ...) ((type (*)(__VA_ARGS__))function(#name))

static void near(double value, double wanted, const char *what)
{
	if (fabs(value - wanted) <= 1e-9 * fmax(1, fabs(wanted))) return;
	printf("FAIL: %s is %.17g, not %.17g\n", what, value, wanted);
	failures++;
}

static void same(NSString *value, NSString *wanted, const char *what)
{
	if ([value isEqualToString:wanted]) return;
	printf("FAIL: %s is \"%s\", not \"%s\"\n", what, [value UTF8String], [wanted UTF8String]);
	failures++;
}

// The wording is Darling's own, so on macOS only the presence of a text is checked.
static void worded(NSString *value, NSString *darling, const char *what)
{
#ifdef DARLING
	same(value, darling, what);
#else
	if ([value length]) return;
	printf("FAIL: %s has no text\n", what);
	failures++;
#endif
}

static void is(long value, long wanted, const char *what)
{
	if (value == wanted) return;
	printf("FAIL: %s is %ld, not %ld\n", what, value, wanted);
	failures++;
}

static void testMap(void)
{
	static const double points[][4] = {
		{ 0, 0, 134217728, 134217728 }, { 51.5074, -0.1278, 134122433.41312, 89261640.29496181 },
		{ 85, 180, 268435456, 439674.40248353779 }, { 90, 0, 134217728, 439674.40248353779 },
		{ -90, -180, 0, 267995781.59751648 }, { 60, -179.5, 372827.02222222224, 77953560.016626865 },
	};
	for (int i = 0; i < 6; i++) {
		const double *p = points[i];
		MapPoint flat = CALL(MapPoint, GEOMapPointForCoordinate, Coordinate)((Coordinate){ p[0], p[1] });
		MapPoint3D high = CALL(MapPoint3D, GEOMapPoint3DForCoordinate, Coordinate3D)((Coordinate3D){ p[0], p[1], 100 });
		near(flat.x, p[2], "x of a map point"), near(flat.y, p[3], "y of a map point");
		near(high.x, p[2], "x of a 3D point"), near(high.y, p[3], "y of a 3D point"), near(high.z, 100, "z of a 3D point");
	}

	Region region = CALL(Region, GEOCoordinateRegionMakeWithDistance, Coordinate, double, double)((Coordinate){ 51.5074, -0.1278 }, 1000, 2000);
	near(region.center.latitude, 51.5074, "center latitude"), near(region.center.longitude, -0.1278, "center longitude");
	near(region.latitudeDelta, 0.0089881229005579384, "height of a region");
	near(region.longitudeDelta, 0.028806305484729094, "width of a region");

	static const double rects[][8] = {
		{ 0, 0, 1, 2, 133472073.95555557, 133844896.24562079, 1491308.0888888985, 745663.50875842571 },
		{ 37.7749, -122.4194, 1, 2, 42189553.227093339, 103284241.39056529, 1491308.0888888836, 943365.0236748606 },
		{ 51.5074, -0.1278, 1, 2, 133376779.36867554, 88662642.617707908, 1491308.0888888985, 1197995.3499454409 },
		{ -33.8688, 151.2093, 1, 2, 246221900.05816889, 160637015.7325871, 1491308.0888888836, 898042.85939726233 },
		{ 45, 10, 90, 20, 134217728, 47593370.382651329, 14913080.888888896, 97939167.871890664 },
		// Cut at the end of the map
		{ 60, 0, 120, 2, 133472073.95555557, 439674.40248353779, 1491308.0888888985, 155027771.2065742 },
		{ -60, 0, 130, 2, 133472073.95555557, 112968010.34440473, 1491308.0888888985, 155027771.25311175 },
		{ 0, 0, 180, 360, 0, 439674.40248353779, 268435456, 267556107.19503295 },
		{ 0, 0, -1, -2, 134963382.04444447, 134217728, -1491308.0888888985, 0 },
	};
	Rect4 (*rectOf)(Region) = CALL(Rect4, GEOMapRectForCoordinateRegion, Region);
	for (size_t i = 0; i < sizeof(rects) / sizeof(rects[0]); i++) {
		const double *r = rects[i];
		Rect4 rect = rectOf((Region){ { r[0], r[1] }, r[2], r[3] });
		near(rect.x, r[4], "x of a rect"), near(rect.y, r[5], "y of a rect");
		near(rect.width, r[6], "width of a rect"), near(rect.height, r[7], "height of a rect");
	}
	is(isinf(rectOf((Region){ { 85, 0 }, 1, 2 }).x) && isinf(rectOf((Region){ { NAN, 0 }, 1, 2 }).x), 1, "rect of no place is null");
	MapPoint nowhere = CALL(MapPoint, GEOMapPointForCoordinate, Coordinate)((Coordinate){ 0, 181 });
	is(nowhere.x == -1 && nowhere.y == -1, 1, "point of no place");

	BOOL (*isNull)(Rect4) = CALL(BOOL, GEOMapRectIsNull, Rect4);
	is(isNull((Rect4){ INFINITY, INFINITY, 0, 0 }), 1, "null rect");
	is(isNull((Rect4){ 10, 10, 0, 0 }) || isNull((Rect4){ 10, 10, -5, -5 }), 0, "null of a rect with a place");
	BOOL (*contains)(Rect4, MapPoint) = CALL(BOOL, GEOMapRectContainsPoint, Rect4, MapPoint);
	is(contains((Rect4){ 0, 0, 100, 100 }, (MapPoint){ 0, 0 }), 1, "upper left corner in a rect");
	is(contains((Rect4){ 0, 0, 100, 100 }, (MapPoint){ 100, 100 }), 0, "lower right corner in a rect");
	is(contains((Rect4){ 0, 0, 100, 100 }, (MapPoint){ -1, 5 }), 0, "point beside a rect");
	is(contains((Rect4){ 10, 10, 0, 0 }, (MapPoint){ 10, 10 }), 0, "point in an empty rect");
}

static void testDistance(void)
{
	double (*distance)(Coordinate, Coordinate) = CALL(double, GEOCalculateDistance, Coordinate, Coordinate);
	double (*bearing)(Coordinate, Coordinate) = CALL(double, GEOBearingFromCoordinateToCoordinate, Coordinate, Coordinate);
	Coordinate a = { 60, 179.5 }, b = { 60, -179.5 }, north = { 90, 0 }, south = { -90, -180 };
	near(distance(a, b), 55562.027818388779, "distance over the date line"), near(bearing(a, b), 89.566984550134819, "bearing");
	near(distance(north, south), 20002520.425406214, "distance of the poles"), near(bearing(north, south), -90, "bearing of the poles");
	is(isnan(distance(a, (Coordinate){ NAN, 0 })), 1, "distance to no place");
	near(distance(a, a), 0, "distance to itself"), near(bearing(a, a), 0, "bearing to itself");
	for (int latitude = -89; latitude < 90; latitude++) {
		Coordinate here = { latitude + 0.7749, latitude * 2.0 };
		near(bearing(here, here), 0, "bearing to itself at another place");
	}

	double (*wrap)(double) = CALL(double, GEOWrapAngleDegrees, double);
	near(wrap(360), 0, "wrap 360"), near(wrap(-370), 350, "wrap -370"), near(wrap(720.5), 0.5, "wrap 720.5");
	double (*turn)(double, double) = CALL(double, GEOAngleDifferenceDegrees, double, double);
	near(turn(10, 350), 20, "turn 350 to 10"), near(turn(-10, 10), -20, "turn 10 to -10"), near(turn(180, 0), 180, "half turn");
	near(turn(0, 180), -180, "half turn back"), near(turn(-180, 0), 180, "half turn from -180");
	near(turn(10, -180), -170, "turn -180 to 10");

	Coordinate (*closest)(Coordinate, Coordinate, Coordinate) =
		CALL(Coordinate, GEOClosestCoordinateOnLineSegmentFromCoordinate, Coordinate, Coordinate, Coordinate);
	Coordinate from = { 0, 0 }, to = { 10, 10 }, on = closest(from, to, (Coordinate){ 2, 4 }), past = closest(from, to, (Coordinate){ 20, 20 });
	near(on.latitude, 3, "latitude of the closest point"), near(on.longitude, 3, "longitude of the closest point");
	is(isnan(closest(from, to, (Coordinate){ NAN, 0 }).latitude), 1, "closest point to no place");
	near(past.latitude, 10, "latitude past the end"), near(past.longitude, 10, "longitude past the end");
}

static void testPlaces(void)
{
	BOOL (*equal)(Place, Place) = CALL(BOOL, GEOPolylineCoordinateEqual, Place, Place);
	BOOL (*before)(Place, Place) = CALL(BOOL, GEOPolylineCoordinateIsABeforeB, Place, Place);
	// QUIRK in GEOFunctions.m: the end of a piece is equal to the start of the next one and also before it.
	is(equal((Place){ 1, 1 }, (Place){ 2, 0 }), 1, "end and start equal"), is(before((Place){ 1, 1 }, (Place){ 2, 0 }), 1, "end before start");
	is(equal((Place){ 1, 0.5 }, (Place){ 1, 0.25 }), 0, "two places equal"), is(before((Place){ 1, 0.5 }, (Place){ 1, 0.25 }), 0, "later before");
	is(before((Place){ 1, 0.25 }, (Place){ 1, 0.5 }), 1, "earlier before");
	const Place *invalid = function("GEOPolylineCoordinateInvalid");
	is(CALL(BOOL, GEOPolylineCoordinateIsValid, Place)(*invalid), 0, "invalid is valid");
	is(CALL(BOOL, GEOPolylineCoordinateIsInvalid, Place)(*invalid), 1, "invalid is invalid");
	is(CALL(BOOL, GEOPolylineCoordinateIsValid, Place)((Place){ 0, 0 }), 1, "start is valid");
	same(CALL(NSString *, GEOPolylineCoordinateAsFullString, Place)((Place){ 1, 0.5 }), @"1, 0.50", "text of a place");

	near(*(double *)function("GEOAlmanacAltitudeSunset"), -0.83333, "sunset");
	near(*(double *)function("GEOAlmanacAltitudeMiddleOfCivilTwilight"), -3, "twilight");
	near(*(double *)function("GEOMapItemEquivalenceDistanceThresholdForPOIDeduplication"), 50, "distance of equal places");

	BOOL (*valid)(long) = CALL(BOOL, NSIntegerIsValidFloorOrdinal, long);
	int (*floorOf)(long) = CALL(int, GEOLocationFloorOrdinalFromNSInteger, long);
	is(valid(INT32_MIN), 1, "lowest floor"), is(valid(INT32_MAX), 0, "no floor"), is(valid(-2147483649L), 0, "floor out of range");
	is(floorOf(-5), -5, "floor -5"), is(floorOf(-2147483649L), INT32_MAX, "number of a floor out of range");
	long (*scale)(double) = CALL(long, GEOResourceFilterScaleForScale, double);
	is(scale(0.5), 1, "scale 0.5"), is(scale(1.5), 2, "scale 1.5"), is(scale(3), 2, "scale 3");
}

static void testTexts(void)
{
	static const struct { double seconds; long style; NSString *text; } durations[] = {
		{ 61, 0, @"2" }, { 5400, 0, @"1:30" }, { 5400, 1, @"1h 30m" }, { 5400, 2, @"1 hr 30 min" }, { 5400, 3, @"1 hour 30 minutes" },
		{ 5400, 4, @"one hour thirty minutes" }, { 5400, 5, @"1hr 30min" }, { 3540, 1, @"59m" }, { 3541, 1, @"1h" }, { 0, 3, @"0 minutes" },
		{ -1, 1, @"0m" }, { -5400, 1, @"-1h 30m" }, { 86399, 2, @"1 day" }, { 86460, 1, @"1d 1m" }, { 90060, 1, @"1d 1h" },
		{ 91800, 1, @"1d 2h" }, { 95400, 1, @"1d 3h" }, { 171000, 1, @"2d" },
		{ 200000, 1, @"2d 8h" }, { 3600, 0, @"1" }, { -3600, 0, @"-1" }, { -5400, 0, @"-1:30" }, { 86340, 0, @"23:59" }, { 3660, 0, @"1:01" },
		{ 90000, 0, @"1d 1h" }, { 90000, 4, @"one day one hour" }, { -90000, 1, @"-1d 1h" },
	};
	for (size_t i = 0; i < sizeof(durations) / sizeof(durations[0]); i++)
		same(CALL(NSString *, GEOStringForDuration, double, long)(durations[i].seconds, durations[i].style), durations[i].text, "duration");

	NSString *(*error)(long) = CALL(NSString *, GEOStringForError, long);
	worded(error(0), @"No error", "error 0"), worded(error(-8), @"Nothing was found", "error -8"), worded(error(-29), @"The type of the signed resource is not known", "error -29");
	worded(error(3), @"Error 3 has no description", "error 3");
	is([error(3) rangeOfString:@"3"].length, 1, "number in the text of error 3");
	NSString *(*result)(long) = CALL(NSString *, GEOStringForRequestCounterInfoResult, long);
	// QUIRK in GEOFunctions.m: 17 means nothing and is reported as success.
	worded(result(-2), @"Not set", "result -2"), worded(result(3), @"Slowed down", "result 3"), worded(result(17), @"Succeeded", "result 17"), is([result(17) isEqualToString:result(0)], 1, "result 17 is like 0");
	NSString *(*payment)(int) = CALL(NSString *, GEOTransitPaymentMethodTypeAsString, int);
	same(payment(3), @"PAYMENT_METHOD_TYPE_CASH", "payment 3"), same(payment(9), @"PAYMENT_METHOD_TYPE_UNKNOWN", "payment 9");
	NSString *(*kind)(Kind) = CALL(NSString *, GEODataRequestKindAsString, Kind);
	same(kind((Kind){ 3, 0 }), @"ResourceManifest", "kind 3"), worded(kind((Kind){ 7, 0 }), @"Kind 7.0", "kind 7");

	same(CALL(NSString *, GEOErrorDomain, void)(), @"GEOErrorDomain", "error domain");
	same(CALL(NSString *, GEOURLWorldDefaultURLString, void)(), @"https://configuration.ls.apple.com/config/defaults", "address");
	near(CALL(double, GEOTransitDepartureNearFuturePeriod, void)(), 5400, "near future");
	BOOL (*imminent)(double) = CALL(BOOL, GEOTransitDepartureIsImminentDepartureTimeInterval, double);
	BOOL (*soon)(double) = CALL(BOOL, GEOTransitDepartureIsNearFutureDepartureTimeInterval, double);
	is(imminent(-30) || imminent(60), 0, "imminent at -30 and 60"), is(imminent(-29.9) && imminent(59.9), 1, "imminent between");
	is(soon(0) || soon(5400), 0, "soon at 0 and 5400"), is(soon(0.5) && soon(5399), 1, "soon between");
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);

	framework = dlopen("/System/Library/PrivateFrameworks/GeoServices.framework/GeoServices", RTLD_NOW);
	if (!framework) {
		printf("FAIL: %s\nFAILED\n", dlerror());
		return 1;
	}
	testMap();
	testDistance();
	testPlaces();
	testTexts();

	puts(failures ? "FAILED" : "PASS");
	[pool drain];
	return failures != 0;
}
