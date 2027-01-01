// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// String constants that Maps, Journal and Find My import from MapKit.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;

static void *open_library(const char *path)
{
	void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (!library) {
		printf("FAIL dlopen: %s\n", dlerror());
		failures++;
	}
	return library;
}

static void checkString(void *library, const char *name, NSString *expected)
{
	NSString **value = library ? dlsym(library, name) : NULL;
	if (!value || ![*value isEqualToString:expected]) {
		printf("FAIL %s: %s\n", name, value ? [*value UTF8String] : "missing");
		failures++;
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	void *library;
	library = open_library("/System/Library/Frameworks/MapKit.framework/MapKit");
	checkString(library, "MKBalloonCalloutDidShowNotification", @"MKBalloonCalloutDidShowNotification");
	checkString(library, "MKDirectionsErrorCodeKey", @"MKDirectionsErrorCode");
	checkString(library, "MKErrorDirectionsErrorInfoKey", @"MKErrorDirectionsErrorInfoKey");
	checkString(library, "MKLaunchOptionsAnalyticsActionKey", @"MKLaunchOptionsAnalyticsActionKey");
	checkString(library, "MKLaunchOptionsAnalyticsTargetKey", @"MKLaunchOptionsAnalyticsTargetKey");
	checkString(library, "MKLaunchOptionsAnalyticsValueKey", @"MKLaunchOptionsAnalyticsValueKey");
	checkString(library, "MKLaunchOptionsCameraAltitudeMultiplierKey", @"MKLaunchOptionsCameraAltitudeMultiplier");
	checkString(library, "MKLaunchOptionsDirectionsModeCycling", @"MKLaunchOptionsDirectionsModeCycling");
	checkString(library, "MKLaunchOptionsDirectionsModeRoutingApps", @"MKLaunchOptionsDirectionsModeRoutingApps");
	checkString(library, "MKLaunchOptionsLaunchIntoNavDetailKey", @"MKLaunchOptionsLaunchIntoNavDetail");
	checkString(library, "MKLaunchOptionsLaunchIntoNavKey", @"MKLaunchOptionsLaunchIntoNav");
	checkString(library, "MKLaunchOptionsLaunchIntoNavOverviewKey", @"MKLaunchOptionsLaunchIntoNavOverview");
	checkString(library, "MKLaunchOptionsLaunchIntoNavShareETAKey", @"MKLaunchOptionsLaunchIntoNavShareETAKey");
	checkString(library, "MKLaunchOptionsLaunchIntoSearchHomeKey", @"MKLaunchOptionsLaunchIntoSearchHomeKey");
	checkString(library, "MKLaunchOptionsMapRadiusInMetersKey", @"MKLaunchOptionsMapRadiusInMeters");
	checkString(library, "MKLaunchOptionsReferralIdentifierKey", @"MKLaunchOptionsReferralIdentifierKey");
	checkString(library, "MKLaunchOptionsRouteHandleKey", @"MKLaunchOptionsRouteHandle");
	checkString(library, "MKLaunchOptionsSearchTermsKey", @"MKLaunchOptionsSearchTerms");
	checkString(library, "MKLaunchOptionsSelectedIndexKey", @"MKLaunchOptionsSelectedIndex");
	checkString(library, "MKLaunchOptionsTimePointKey", @"MKLaunchOptionsTimePointKey");
	checkString(library, "MKLaunchOptionsURLKey", @"MKLaunchOptionsURLKey");
	checkString(library, "MKLocationErrorDomain", @"MKLocationErrorDomain");
	checkString(library, "MKLocationManagerApprovalDidChangeNotification", @"MKLocationManagerApprovalDidChangeNotification");
	checkString(library, "MKLookAroundViewDidBecomeAdequatelyDrawnNotification", @"MKLookAroundViewDidBecomeAdequatelyDrawn");
	checkString(library, "MKLookAroundViewDidBecomeFullyDrawnNotification", @"MKLookAroundViewDidBecomeFullyDrawn");
	checkString(library, "MKLookAroundViewDidMoveToStorefrontNotification", @"MKLookAroundViewDidMoveToStorefront");
	checkString(library, "MKLookAroundViewWillMoveToStorefrontNotification", @"MKLookAroundViewWillMoveToStorefront");
	checkString(library, "MKPlaceViewControllerDidShowNotification", @"MKPlaceViewControllerDidShowNotification");
	checkString(library, "MKPointOfInterestCategoryATM", @"MKPOICategoryATM");
	checkString(library, "MKPointOfInterestCategoryAirport", @"MKPOICategoryAirport");
	checkString(library, "MKPointOfInterestCategoryAmusementPark", @"MKPOICategoryAmusementPark");
	checkString(library, "MKPointOfInterestCategoryAnimalService", @"MKPOICategoryAnimalService");
	checkString(library, "MKPointOfInterestCategoryAquarium", @"MKPOICategoryAquarium");
	checkString(library, "MKPointOfInterestCategoryAutomotiveRepair", @"MKPOICategoryAutomotiveRepair");
	checkString(library, "MKPointOfInterestCategoryBakery", @"MKPOICategoryBakery");
	checkString(library, "MKPointOfInterestCategoryBank", @"MKPOICategoryBank");
	checkString(library, "MKPointOfInterestCategoryBaseball", @"MKPOICategoryBaseball");
	checkString(library, "MKPointOfInterestCategoryBasketball", @"MKPOICategoryBasketball");
	checkString(library, "MKPointOfInterestCategoryBeach", @"MKPOICategoryBeach");
	checkString(library, "MKPointOfInterestCategoryBeauty", @"MKPOICategoryBeauty");
	checkString(library, "MKPointOfInterestCategoryBowling", @"MKPOICategoryBowling");
	checkString(library, "MKPointOfInterestCategoryBrewery", @"MKPOICategoryBrewery");
	checkString(library, "MKPointOfInterestCategoryCafe", @"MKPOICategoryCafe");
	checkString(library, "MKPointOfInterestCategoryCampground", @"MKPOICategoryCampground");
	checkString(library, "MKPointOfInterestCategoryCarRental", @"MKPOICategoryCarRental");
	checkString(library, "MKPointOfInterestCategoryCastle", @"MKPOICategoryCastle");
	checkString(library, "MKPointOfInterestCategoryConventionCenter", @"MKPOICategoryConventionCenter");
	checkString(library, "MKPointOfInterestCategoryDistillery", @"MKPOICategoryDistillery");
	checkString(library, "MKPointOfInterestCategoryEVCharger", @"MKPOICategoryEVCharger");
	checkString(library, "MKPointOfInterestCategoryFairground", @"MKPOICategoryFairground");
	checkString(library, "MKPointOfInterestCategoryFireStation", @"MKPOICategoryFireStation");
	checkString(library, "MKPointOfInterestCategoryFishing", @"MKPOICategoryFishing");
	checkString(library, "MKPointOfInterestCategoryFitnessCenter", @"MKPOICategoryFitnessCenter");
	checkString(library, "MKPointOfInterestCategoryFoodMarket", @"MKPOICategoryFoodMarket");
	checkString(library, "MKPointOfInterestCategoryFortress", @"MKPOICategoryFortress");
	checkString(library, "MKPointOfInterestCategoryGasStation", @"MKPOICategoryGasStation");
	checkString(library, "MKPointOfInterestCategoryGoKart", @"MKPOICategoryGoKart");
	checkString(library, "MKPointOfInterestCategoryGolf", @"MKPOICategoryGolf");
	checkString(library, "MKPointOfInterestCategoryHiking", @"MKPOICategoryHiking");
	checkString(library, "MKPointOfInterestCategoryHospital", @"MKPOICategoryHospital");
	checkString(library, "MKPointOfInterestCategoryHotel", @"MKPOICategoryHotel");
	checkString(library, "MKPointOfInterestCategoryKayaking", @"MKPOICategoryKayaking");
	checkString(library, "MKPointOfInterestCategoryLandmark", @"MKPOICategoryLandmark");
	checkString(library, "MKPointOfInterestCategoryLaundry", @"MKPOICategoryLaundry");
	checkString(library, "MKPointOfInterestCategoryLibrary", @"MKPOICategoryLibrary");
	checkString(library, "MKPointOfInterestCategoryMailbox", @"MKPOICategoryMailbox");
	checkString(library, "MKPointOfInterestCategoryMarina", @"MKPOICategoryMarina");
	checkString(library, "MKPointOfInterestCategoryMiniGolf", @"MKPOICategoryMiniGolf");
	checkString(library, "MKPointOfInterestCategoryMovieTheater", @"MKPOICategoryMovieTheater");
	checkString(library, "MKPointOfInterestCategoryMuseum", @"MKPOICategoryMuseum");
	checkString(library, "MKPointOfInterestCategoryMusicVenue", @"MKPOICategoryMusicVenue");
	checkString(library, "MKPointOfInterestCategoryNationalMonument", @"MKPOICategoryNationalMonument");
	checkString(library, "MKPointOfInterestCategoryNationalPark", @"MKPOICategoryNationalPark");
	checkString(library, "MKPointOfInterestCategoryNightlife", @"MKPOICategoryNightlife");
	checkString(library, "MKPointOfInterestCategoryPark", @"MKPOICategoryPark");
	checkString(library, "MKPointOfInterestCategoryParking", @"MKPOICategoryParking");
	checkString(library, "MKPointOfInterestCategoryPharmacy", @"MKPOICategoryPharmacy");
	checkString(library, "MKPointOfInterestCategoryPlanetarium", @"MKPOICategoryPlanetarium");
	checkString(library, "MKPointOfInterestCategoryPolice", @"MKPOICategoryPolice");
	checkString(library, "MKPointOfInterestCategoryPostOffice", @"MKPOICategoryPostOffice");
	checkString(library, "MKPointOfInterestCategoryPublicTransport", @"MKPOICategoryPublicTransport");
	checkString(library, "MKPointOfInterestCategoryRVPark", @"MKPOICategoryRVPark");
	checkString(library, "MKPointOfInterestCategoryReligiousSite", @"MKPOICategoryReligiousSite");
	checkString(library, "MKPointOfInterestCategoryRestaurant", @"MKPOICategoryRestaurant");
	checkString(library, "MKPointOfInterestCategoryRestroom", @"MKPOICategoryRestroom");
	checkString(library, "MKPointOfInterestCategoryRockClimbing", @"MKPOICategoryRockClimbing");
	checkString(library, "MKPointOfInterestCategorySchool", @"MKPOICategorySchool");
	checkString(library, "MKPointOfInterestCategorySkatePark", @"MKPOICategorySkatePark");
	checkString(library, "MKPointOfInterestCategorySkating", @"MKPOICategorySkating");
	checkString(library, "MKPointOfInterestCategorySkiing", @"MKPOICategorySkiing");
	checkString(library, "MKPointOfInterestCategorySoccer", @"MKPOICategorySoccer");
	checkString(library, "MKPointOfInterestCategorySpa", @"MKPOICategorySpa");
	checkString(library, "MKPointOfInterestCategoryStadium", @"MKPOICategoryStadium");
	checkString(library, "MKPointOfInterestCategoryStore", @"MKPOICategoryStore");
	checkString(library, "MKPointOfInterestCategorySurfing", @"MKPOICategorySurfing");
	checkString(library, "MKPointOfInterestCategorySwimming", @"MKPOICategorySwimming");
	checkString(library, "MKPointOfInterestCategoryTennis", @"MKPOICategoryTennis");
	checkString(library, "MKPointOfInterestCategoryTheater", @"MKPOICategoryTheater");
	checkString(library, "MKPointOfInterestCategoryUniversity", @"MKPOICategoryUniversity");
	checkString(library, "MKPointOfInterestCategoryVolleyball", @"MKPOICategoryVolleyball");
	checkString(library, "MKPointOfInterestCategoryWinery", @"MKPOICategoryWinery");
	checkString(library, "MKPointOfInterestCategoryZoo", @"MKPOICategoryZoo");
	checkString(library, "MKServerFormattedStringArtworkAlphaAttributeKey", @"MKServerFormattedStringArtworkAlphaAttribute");
	checkString(library, "MKServerFormattedStringArtworkFeatureTypeAttributeKey", @"MKServerFormattedStringArtworkFeatureTypeAttributeKey");
	checkString(library, "MKServerFormattedStringArtworkLimitToFontAscenderAttributeKey", @"MKServerFormattedStringArtworkLimitToFontAscenderAttributeKey");
	checkString(library, "MKServerFormattedStringArtworkLimitToLineHeightAttributeKey", @"MKServerFormattedStringArtworkLimitToLineHeightAttributeKey");
	checkString(library, "MKServerFormattedStringArtworkSFSymbolScaleAttributeKey", @"MKServerFormattedStringArtworkSFSymbolScaleAttributeKey");
	checkString(library, "MKServerFormattedStringArtworkSFSymbolStyleAttributeKey", @"MKServerFormattedStringArtworkSFSymbolStyleAttributeKey");
	checkString(library, "MKServerFormattedStringArtworkScaleAttributeKey", @"MKServerFormattedStringArtworkScaleAttributeKey");
	checkString(library, "MKServerFormattedStringArtworkSizeAttributeKey", @"MKServerFormattedStringArtworkSizeAttribute");
	checkString(library, "MKURLDestinationAddressKey", @"address");
	checkString(library, "MKURLDestinationLabelKey", @"label");
	checkString(library, "MKURLDestinationMUIDKey", @"muid");
	checkString(library, "MKURLDestinationProviderIDKey", @"providerID");
	checkString(library, "MapsButtonETAUpdatedNotification", @"MapsButtonETAUpdatedNotification");
	checkString(library, "_MKLaunchOptionsFindMyHandleIdentifiersKey", @"_MKLaunchOptionsFindMyHandleIdentifiersKey");
	checkString(library, "_MKLaunchOptionsPreserveSearchResultsKey", @"_MKLaunchOptionsPreserveSearchResultsKey");
	checkString(library, "_MKLaunchOptionsRoutingAvoidHighwaysKey", @"_MKLaunchOptionsRoutingAvoidHighwaysKey");
	checkString(library, "_MKLaunchOptionsRoutingAvoidTollsKey", @"_MKLaunchOptionsRoutingAvoidTollsKey");
	checkString(library, "_MKLaunchOptionsSearchAlongRouteKey", @"_MKLaunchOptionsSearchAlongRouteKey");
	checkString(library, "_MKUserActivitySharedSessionEntityStringKey", @"MKUserActivitySharedSessionKey");
	checkString(library, "_MXExtensionServiceErrorDomain", @"_MXExtensionServiceErrorDomain");
	checkString(library, "kAnnotationCoordinateKey", @"coordinate");
	checkString(library, "kMapsExtensionPointNameServices", @"com.apple.maps.services");
	checkString(library, "kMapsExtensionPointNameServicesUI", @"com.apple.maps.ui-services");
	printf("%s\n", failures ? "FAIL" : "PASS");
	[pool release];
	return failures != 0;
}
