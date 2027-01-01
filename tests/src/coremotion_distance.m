#import <CoreLocation/CoreLocation.h>
#import <CoreMotion/CoreMotion.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef double (*CLClientGetDistanceCoordinatesFn)(CLLocationCoordinate2D, CLLocationCoordinate2D);

static int passed = 0;
static int failed = 0;

static void expect(int cond, const char *msg)
{
	if (cond) {
		passed++;
		printf("PASS %s\n", msg);
	} else {
		failed++;
		fprintf(stderr, "FAIL: %s\n", msg);
	}
}

static double clDistance(CLLocationCoordinate2D a, CLLocationCoordinate2D b)
{
	CLLocation *locA = [[CLLocation alloc] initWithLatitude:a.latitude longitude:a.longitude];
	CLLocation *locB = [[CLLocation alloc] initWithLatitude:b.latitude longitude:b.longitude];
	return [locA distanceFromLocation:locB];
}

int main(void)
{
	@autoreleasepool {
		void *cm = dlopen("/System/Library/Frameworks/CoreMotion.framework/Versions/A/CoreMotion", RTLD_NOW);
		expect(cm != NULL, "dlopen CoreMotion");
		if (!cm) {
			return 1;
		}

		CLClientGetDistanceCoordinatesFn fn =
			(CLClientGetDistanceCoordinatesFn)dlsym(cm, "CLClientGetDistanceCoordinates");
		expect(fn != NULL, "dlsym(CoreMotion, CLClientGetDistanceCoordinates)");
		if (!fn) {
			dlclose(cm);
			return 1;
		}

		// Verify symbol actually resolves from CoreMotion, not CoreLocation.
		Dl_info info;
		int dlinfo_ok = dladdr((const void *)fn, &info);
		expect(dlinfo_ok != 0 && info.dli_fname != NULL && strstr(info.dli_fname, "CoreMotion") != NULL,
		       "dladdr confirms CLClientGetDistanceCoordinates lives in CoreMotion");

		CLLocationCoordinate2D sf = CLLocationCoordinate2DMake(37.7749, -122.4194);
		CLLocationCoordinate2D la = CLLocationCoordinate2DMake(34.0522, -118.2437);

		expect(fabs(fn(sf, sf)) < 1e-9, "same coordinate distance is 0");

		double d_sf_la = fn(sf, la);
		double d_la_sf = fn(la, sf);
		expect(d_sf_la > 558000.0 && d_sf_la < 561000.0, "SF to LA distance is ~559 km");
		expect(fabs(d_sf_la - d_la_sf) < 1e-6, "distance is symmetric");
		expect(fabs(d_sf_la - clDistance(sf, la)) < 1e-6, "matches -[CLLocation distanceFromLocation:]");

		CLLocationCoordinate2D eq0 = CLLocationCoordinate2DMake(0.0, 0.0);
		CLLocationCoordinate2D eq1 = CLLocationCoordinate2DMake(0.0, 1.0);
		double d_eq = fn(eq0, eq1);
		expect(d_eq > 111000.0 && d_eq < 111600.0, "equator 1 deg longitude is ~111.32 km");

		// Edge cases: antipodal (Vincenty fallback), poles, antimeridian, NaN, invalid coordinate.
		CLLocationCoordinate2D antipode = CLLocationCoordinate2DMake(0.0, 180.0);
		double d_anti = fn(eq0, antipode);
		expect(d_anti > 20000000.0 && d_anti < 20020000.0 && fabs(d_anti - clDistance(eq0, antipode)) < 1e-6,
		       "antipodal distance matches CLLocation (~20004 km)");

		CLLocationCoordinate2D northPole = CLLocationCoordinate2DMake(90.0, 0.0);
		CLLocationCoordinate2D southPole = CLLocationCoordinate2DMake(-90.0, 0.0);
		double d_poles = fn(northPole, southPole);
		expect(d_poles > 19990000.0 && d_poles < 20020000.0 && fabs(d_poles - clDistance(northPole, southPole)) < 1e-6,
		       "pole-to-pole distance matches CLLocation");

		CLLocationCoordinate2D west = CLLocationCoordinate2DMake(0.0, 179.5);
		CLLocationCoordinate2D east = CLLocationCoordinate2DMake(0.0, -179.5);
		double d_idl = fn(west, east);
		expect(d_idl > 111000.0 && d_idl < 111600.0 && fabs(d_idl - clDistance(west, east)) < 1e-6,
		       "antimeridian crossing distance matches CLLocation (~111.32 km)");

		CLLocationCoordinate2D nanCoord = CLLocationCoordinate2DMake(NAN, 0.0);
		double d_nan = fn(nanCoord, sf);
		double d_nan_cl = clDistance(nanCoord, sf);
		expect(isnan(d_nan) && isnan(d_nan_cl), "NaN coordinate returns NaN matching CLLocation");

		double d_inv = fn(kCLLocationCoordinate2DInvalid, sf);
		double d_inv_cl = clDistance(kCLLocationCoordinate2DInvalid, sf);
		expect((isnan(d_inv) && isnan(d_inv_cl)) || fabs(d_inv - d_inv_cl) < 1e-6,
		       "kCLLocationCoordinate2DInvalid matches CLLocation");

		expect([CMAltimeter authorizationStatus] == CMAuthorizationStatusRestricted, "CMAltimeter still functional");

		dlclose(cm);
		printf("coremotion_distance: %d passed, %d failed\n", passed, failed);
		if (failed == 0) {
			printf("PASS all\n");
		}
		return failed == 0 ? 0 : 1;
	}
}
