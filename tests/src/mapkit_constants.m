// CFLAGS: -framework Foundation -framework MapKit
// Copyright (C) 2026 Darling developers
//
// MapKit string constants: the values are the ones read from the constants on macOS.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <MapKit/MapKit.h>
#include <stdio.h>

static int failures;

static void expect_string(const char *name, NSString *value, NSString *expected)
{
	if (![value isEqualToString:expected]) {
		printf("FAIL: %s is \"%s\", expected \"%s\"\n", name, [value UTF8String] ?: "(nil)", [expected UTF8String]);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		expect_string("MKErrorDomain", MKErrorDomain, @"MKErrorDomain");
		expect_string("MKLaunchOptionsCameraKey", MKLaunchOptionsCameraKey, @"MKLaunchOptionsCameraKey");
		expect_string("MKLaunchOptionsDirectionsModeKey", MKLaunchOptionsDirectionsModeKey, @"MKLaunchOptionsDirectionsMode");
		expect_string("MKLaunchOptionsMapCenterKey", MKLaunchOptionsMapCenterKey, @"MKLaunchOptionsMapCenter");
		expect_string("MKLaunchOptionsMapSpanKey", MKLaunchOptionsMapSpanKey, @"MKLaunchOptionsMapSpan");
		expect_string("MKMapItemTypeIdentifier", MKMapItemTypeIdentifier, @"com.apple.mapkit.map-item");
		expect_string("MKMapViewDefaultAnnotationViewReuseIdentifier", MKMapViewDefaultAnnotationViewReuseIdentifier, @"MKMapViewDefaultAnnotationViewReuseIdentifier");
		expect_string("MKMapViewDefaultClusterAnnotationViewReuseIdentifier", MKMapViewDefaultClusterAnnotationViewReuseIdentifier, @"MKMapViewDefaultClusterAnnotationViewReuseIdentifier");
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
