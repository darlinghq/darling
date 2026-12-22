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
		const char *classes[] = { "CLLocation", "CLFloor", "CLLocationSourceInformation" };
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

		NSDate *when = [NSDate dateWithTimeIntervalSinceReferenceDate:8];
		CLLocation *legacy = [[CLLocation alloc] initWithCoordinate:c altitude:3 horizontalAccuracy:4
		                                           verticalAccuracy:5 course:6 speed:7 timestamp:when];
		CHECK(legacy.courseAccuracy == -1 && legacy.speedAccuracy == -1);
		// X119: never nil, NO/NO without source information, and a new, unequal object per call.
		CLLocationSourceInformation *first = legacy.sourceInformation, *second = legacy.sourceInformation;
		CHECK(first != nil && !first.isSimulatedBySoftware && !first.isProducedByAccessory);
		CHECK(first != second && ![first isEqual:second]);
		CHECK(legacy.course == 6 && legacy.speed == 7 && legacy.altitude == 3);
		CHECK(legacy.ellipsoidalAltitude == 0); // X119: 0 from every initializer

		CLLocationSourceInformation *source =
			[[CLLocationSourceInformation alloc] initWithSoftwareSimulationState:YES andExternalAccessoryState:NO];
		CHECK(source.isSimulatedBySoftware && !source.isProducedByAccessory);
		CLLocation *full = [[CLLocation alloc] initWithCoordinate:c altitude:3 horizontalAccuracy:4
		                                         verticalAccuracy:5 course:6 courseAccuracy:9 speed:7
		                                            speedAccuracy:10 timestamp:when sourceInfo:source];
		CHECK(full.courseAccuracy == 9 && full.speedAccuracy == 10 && full.ellipsoidalAltitude == 0);
		CLLocation *nineArg = [[CLLocation alloc] initWithCoordinate:c altitude:3 horizontalAccuracy:4
		                                            verticalAccuracy:5 course:6 courseAccuracy:9 speed:7
		                                               speedAccuracy:10 timestamp:when];
		CHECK(nineArg.courseAccuracy == 9 && nineArg.speedAccuracy == 10);
		CLLocation *nilSource = [[CLLocation alloc] initWithCoordinate:c altitude:3 horizontalAccuracy:4
		                                              verticalAccuracy:5 course:6 courseAccuracy:9 speed:7
		                                                 speedAccuracy:10 timestamp:when sourceInfo:nil];
		CHECK(nilSource.sourceInformation != nil && !nilSource.sourceInformation.isSimulatedBySoftware);
		CLLocation *plain = [[CLLocation alloc] initWithLatitude:1 longitude:2];
		CHECK(plain.horizontalAccuracy == 0 && plain.verticalAccuracy == -1 && plain.altitude == 0);
		CHECK(plain.course == -1 && plain.speed == -1 && plain.ellipsoidalAltitude == 0 && plain.floor == nil);
		CHECK(full.sourceInformation.isSimulatedBySoftware && !full.sourceInformation.isProducedByAccessory);
		CHECK([full.timestamp isEqualToDate:when]);

		NSError *error = nil;
		NSData *archive = [NSKeyedArchiver archivedDataWithRootObject:full requiringSecureCoding:YES error:&error];
		CHECK(archive != nil);
		CLLocation *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[CLLocation class] fromData:archive error:&error];
		CHECK(decoded != nil);
		CHECK(decoded.coordinate.latitude == 12.5 && decoded.coordinate.longitude == -45.25);
		CHECK(decoded.courseAccuracy == 9 && decoded.speedAccuracy == 10);
		CHECK(decoded.sourceInformation.isSimulatedBySoftware && !decoded.sourceInformation.isProducedByAccessory);
		CHECK([decoded.timestamp isEqualToDate:when]);

		// The archive uses the key names macOS writes (X118): every key written is one of the 37 in the
		// macOS dump, and the six nil entries are present, all pointing at $null.
		NSData *sourceArchive = [NSKeyedArchiver archivedDataWithRootObject:source requiringSecureCoding:YES error:&error];
		NSDictionary *plist = [NSPropertyListSerialization propertyListWithData:archive options:0 format:NULL error:&error];
		NSDictionary *sourcePlist = [NSPropertyListSerialization propertyListWithData:sourceArchive options:0 format:NULL error:&error];
		NSDictionary *locationEntry = plist[@"$objects"][1];
		NSDictionary *sourceEntry = sourcePlist[@"$objects"][1];
		NSSet *macKeys = [NSSet setWithObjects:@"$class", @"kCLLocationCodingKeyAltitude", @"kCLLocationCodingKeyCoarseMetaData",
			@"kCLLocationCodingKeyCoordinateLatitude", @"kCLLocationCodingKeyCoordinateLongitude", @"kCLLocationCodingKeyCourse",
			@"kCLLocationCodingKeyCourseAccuracy", @"kCLLocationCodingKeyEllipsoidalAltitude", @"kCLLocationCodingKeyFloor",
			@"kCLLocationCodingKeyFusionInfo", @"kCLLocationCodingKeyGnssOdometerInfo", @"kCLLocationCodingKeyGroundAltitude",
			@"kCLLocationCodingKeyHorizontalAccuracy", @"kCLLocationCodingKeyIntegrity", @"kCLLocationCodingKeyLifespan",
			@"kCLLocationCodingKeyMatchInfo", @"kCLLocationCodingKeyPositionContextState",
			@"kCLLocationCodingKeyProbabilityPositionContextStateIndoor", @"kCLLocationCodingKeyProbabilityPositionContextStateOutdoor",
			@"kCLLocationCodingKeyRawAltitude", @"kCLLocationCodingKeyRawCoordinateLatitude", @"kCLLocationCodingKeyRawCoordinateLongitude",
			@"kCLLocationCodingKeyRawCourse", @"kCLLocationCodingKeyRawCourseAccuracy", @"kCLLocationCodingKeyRawHorizontalAccuracy",
			@"kCLLocationCodingKeyRawReferenceFrame", @"kCLLocationCodingKeyRawVerticalAccuracy", @"kCLLocationCodingKeySignalEnvironmentType",
			@"kCLLocationCodingKeySimulationParams", @"kCLLocationCodingKeySpeed", @"kCLLocationCodingKeySpeedAccuracy",
			@"kCLLocationCodingKeyTimestamp", @"kCLLocationCodingKeyTrackRunInfo", @"kCLLocationCodingKeyType",
			@"kCLLocationCodingKeyVerticalAccuracy", @"reserved", nil];
		for (NSString *key in locationEntry) {
			if (![macKeys containsObject:key]) {
				printf("FAIL: the CLLocation archive has %s, which macOS does not write\n", key.UTF8String);
				g_failures++;
			}
		}
		for (NSString *key in @[ @"kCLLocationCodingKeyCourseAccuracy", @"kCLLocationCodingKeySpeedAccuracy",
		                         @"kCLLocationCodingKeyEllipsoidalAltitude", @"kCLLocationCodingKeySimulationParams" ]) {
			if (!locationEntry[key]) {
				printf("FAIL: the CLLocation archive has no %s\n", key.UTF8String);
				g_failures++;
			}
		}
		CHECK([plist[@"$objects"][0] isEqual:@"$null"]);
		id nullRef = locationEntry[@"kCLLocationCodingKeyCoarseMetaData"];
		for (NSString *key in @[ @"kCLLocationCodingKeyCoarseMetaData", @"kCLLocationCodingKeyFusionInfo",
		                         @"kCLLocationCodingKeyGnssOdometerInfo", @"kCLLocationCodingKeyGroundAltitude",
		                         @"kCLLocationCodingKeyMatchInfo", @"kCLLocationCodingKeyTrackRunInfo" ]) {
			if (!locationEntry[key] || ![locationEntry[key] isEqual:nullRef] || [locationEntry[key] isEqual:locationEntry[@"$class"]]) {
				printf("FAIL: the CLLocation archive entry %s is not a reference to $null\n", key.UTF8String);
				g_failures++;
			}
		}
		CHECK([sourceEntry[@"kCLLocationCodingKeyFromSoftwareSimulator"] boolValue]);
		CHECK(sourceEntry[@"kCLLocationCodingKeyFromExternalAccessory"] && ![sourceEntry[@"kCLLocationCodingKeyFromExternalAccessory"] boolValue]);

		// About 111.2 km per degree of longitude at the equator (WGS 84).
		CLLocation *a = [[CLLocation alloc] initWithLatitude:0 longitude:0];
		CLLocation *b = [[CLLocation alloc] initWithLatitude:0 longitude:1];
		CHECK(fabs([a distanceFromLocation:b] - 111319.5) < 5.0);
	}
	if (g_failures == 0)
		puts("PASS");
	return g_failures ? 1 : 0;
}
