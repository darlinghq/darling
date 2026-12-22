// Copyright (C) 2026 Darling developers
//
// _LocationEssentials holds CLLocation, CLFloor, CLLocationSourceInformation, the coordinate
// functions and the public accuracy constants, and CoreLocation re-exports them. Values are those
// the SDK header (CLLocationEssentials.h) documents.
//
// Darling-specific: the framework image must be a file on disk (on macOS 11 and later it lives only
// in the dyld shared cache), and this program links CoreLocation only.
#import <CoreLocation/CLLocation.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <math.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static const char kEssentials[] = "/System/Library/Frameworks/_LocationEssentials.framework/Versions/A/_LocationEssentials";
static const char kCoreLocation[] = "/System/Library/Frameworks/CoreLocation.framework/CoreLocation";

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	@autoreleasepool {
		struct stat st;
		CHECK(stat(kEssentials, &st) == 0 && S_ISREG(st.st_mode));

		void *essentials = dlopen(kEssentials, RTLD_NOW | RTLD_NOLOAD);
		CHECK(essentials != NULL);
		const char *exported[] = {
			"CLLocationCoordinate2DMake", "CLLocationCoordinate2DIsValid", "kCLDistanceFilterNone",
			"kCLLocationAccuracyBest", "kCLLocationAccuracyReduced", "kCLLocationCoordinate2DInvalid",
			"CLLocationDistanceMax", "CLTimeIntervalMax",
		};
		for (size_t i = 0; essentials && i < sizeof exported / sizeof *exported; i++) {
			if (!dlsym(essentials, exported[i])) {
				printf("FAIL: _LocationEssentials does not export %s\n", exported[i]);
				g_failures++;
			}
		}
		const char *classes[] = { "CLLocation", "CLFloor" };
		for (size_t i = 0; i < sizeof classes / sizeof *classes; i++) {
			Class cls = objc_getClass(classes[i]);
			const char *image = cls ? class_getImageName(cls) : NULL;
			if (!image || strstr(image, "_LocationEssentials") == NULL) {
				printf("FAIL: %s is defined in %s\n", classes[i], image ? image : "(nowhere)");
				g_failures++;
			}
		}

		// Old binaries bind these names in CoreLocation; the re-export must keep them resolvable.
		void *coreLocation = dlopen(kCoreLocation, RTLD_NOW);
		CHECK(coreLocation != NULL);
		CHECK(coreLocation && dlsym(coreLocation, "CLLocationCoordinate2DMake") == dlsym(essentials, "CLLocationCoordinate2DMake"));
		CHECK(coreLocation && dlsym(coreLocation, "OBJC_CLASS_$_CLLocation") == (void *)objc_getClass("CLLocation"));
		CHECK(coreLocation && dlsym(coreLocation, "CLLocationCoordinate2DIsValid") == dlsym(essentials, "CLLocationCoordinate2DIsValid"));
		CHECK(coreLocation && dlsym(coreLocation, "kCLLocationAccuracyBest") == dlsym(essentials, "kCLLocationAccuracyBest"));
		// kCLErrorDomain stays in CoreLocation: _LocationEssentials.tbd does not list it.
		CHECK(essentials && dlsym(essentials, "kCLErrorDomain") == NULL);
		CHECK(coreLocation && dlsym(coreLocation, "kCLErrorDomain") != NULL);

		CLLocationCoordinate2D c = CLLocationCoordinate2DMake(12.5, -45.25);
		CHECK(c.latitude == 12.5 && c.longitude == -45.25);
		CHECK(CLLocationCoordinate2DIsValid(CLLocationCoordinate2DMake(90, -180)));
		CHECK(!CLLocationCoordinate2DIsValid(CLLocationCoordinate2DMake(90.5, 0)));
		CHECK(!CLLocationCoordinate2DIsValid(CLLocationCoordinate2DMake(NAN, 0)));
		CHECK(!CLLocationCoordinate2DIsValid(kCLLocationCoordinate2DInvalid));
		CHECK(kCLLocationAccuracyBestForNavigation == -2.0 && kCLLocationAccuracyBest == -1.0);
		CHECK(kCLLocationAccuracyNearestTenMeters == 10.0 && kCLLocationAccuracyThreeKilometers == 3000.0);

		// About 111.2 km per degree of longitude at the equator (WGS 84).
		CLLocation *a = [[CLLocation alloc] initWithLatitude:0 longitude:0];
		CLLocation *b = [[CLLocation alloc] initWithLatitude:0 longitude:1];
		CHECK(fabs([a distanceFromLocation:b] - 111319.5) < 5.0);
	}
	if (g_failures == 0)
		puts("PASS");
	return g_failures ? 1 : 0;
}
