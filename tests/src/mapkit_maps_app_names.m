// CFLAGS: -framework Foundation -framework MapKit -fno-objc-arc
//
// Private MapKit names that the Maps app links and that the macOS framework has too. Also passes on macOS 26.7.3 with an
// English user. Prints PASS, or the failures with a non-zero exit status.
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
	{ "MKTransitItemReferenceDateUpdater", "NSObject" },
	{ "MKAppleMediaServices", "NSObject" },
	{ "_MKCartographicMapConfiguration", "MKMapConfiguration" },
	{ "MKClipServices", "NSObject" },
	{ "MKCollectionStorageRefiner", "NSObject" },
	{ "MKExploreGuidesRequest", "NSObject" },
	{ "MKFontManager", "NSObject" },
	{ "MKHapticEngine", "NSObject" },
	{ "MKLookAroundEntryPoint", "NSObject" },
	{ "MKMapSnapshotCustomFeatureAnnotation", "NSObject" },
	{ "MKPlaceActionEnvironment", "NSObject" },
	{ "MKPlaceCardMenuBuildingOptions", "NSObject" },
	{ "MKPlaceCollectionMapItem", "NSObject" },
	{ "MKPOIEnrichmentAvailibility", "NSObject" },
	{ "MKPunchoutOptions", "NSObject" },
	{ "MKRatingStringBuilder", "NSObject" },
	{ "MKRouteContextBuilder", "NSObject" },
	{ "MKTransitMapItemUpdater", "MKTransitItemReferenceDateUpdater" },
	{ "MKTransitText", "NSObject" },
	{ "MKURLContext", "NSObject" },
	{ "_MKURLParser", "NSObject" },
};

// Settings keys start with a number
static const struct { const char *name; uint64_t number; } keys[] = {
	{ "MapKitConfig_ArrowDrawingUseUpdatedGuidanceManeuverMetrics", 93 },
	{ "MapKitConfig_AutocompleteMinResponseTimeOverride", 20 },
	{ "MapKitConfig_Debug_AllowOverridingPhotoSlideshowCounts", 66 },
	{ "MapKitConfig_Debug_PhotoSlideshowOverrideCount", 67 },
	{ "MapKitConfig_DisableTransitReferenceDateUpdater", 76 },
	{ "MapKitConfig_ForceElevatedTerrainForStandardMap", 81 },
	{ "MapKitConfig_HTMLRenderedWebModulesDefaultHeight", 82 },
	{ "MapKitConfig_HTMLRenderedWebModuleShowsLoadingIndicator", 84 },
	{ "MapKitConfig_HTMLRenderedWebModulesShowCTAOverlay", 85 },
	{ "MapKitConfig_LocationManagerAssumeAccurateLocations", 21 },
	{ "MapKitConfig_MapItemURLExtraStorageEnabled", 88 },
	{ "MapKitConfig_MapTextSize", 1 },
	{ "MapKitConfig_MKHasUserGivenInformedConsentToAddContributions", 64 },
	{ "MapKitConfig_MKUseSerializedMapItemStorage", 74 },
	{ "MapKitConfig_MKWebContentDefaultHeight", 70 },
	{ "MapKitConfig_NewPuckEnabled", 58 },
	{ "MapKitConfig_PlaceCardCustomLayout", 9 },
	{ "MapKitConfig_PlaceLayoutDebugEnabled", 8 },
	{ "MapKitConfig_PlaceLayoutLogEnabled", 10 },
	{ "MapKitConfig_RAPFlowReportSomethingMissing", 101 },
	{ "MapKitConfig_RAPForceOverrideServerConfig", 55 },
	{ "MapKitConfig_RAPForceShowSuggestAnEditButton", 48 },
	{ "MapKitConfig_RideBookingShouldAutomaticallyEnableExtensions", 12 },
	{ "MapKitConfig_SearchCompleteRequestInterval", 3 },
	{ "MapKitConfig_SearchCompleteRequestIntervalCellular", 2 },
	{ "MapKitConfig_UserConsentState", 73 },
	{ "MapKitConfig_UserLocation_MinAccuracyRadius", 60 },
	{ "MapKitConfig_UserLocation_MinAccuracyUncertainty", 61 },
	{ "MapKitConfig_VectorKitDebugConsoleEnabled", 103 },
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

static void checkValues(void)
{
	for (size_t i = 0; i < sizeof(keys) / sizeof(*keys); i++) {
		const uint64_t *key = address(keys[i].name);
		if (key && *key != keys[i].number) {
			printf("FAIL %s: %llu\n", keys[i].name, *key);
			failures++;
		}
	}
	const double *coordinate = address("MKCoordinateInvalid"), *region = address("MKCoordinateRegionInvalid");
	CHECK(coordinate && coordinate[0] == -180 && coordinate[1] == -180);
	CHECK(region && region[0] == -180 && region[1] == -180 && region[2] != region[2] && region[3] != region[3]);
	const NSInteger *button = address("MKLookAroundTTRButtonTag"), *compass = address("MKLookAroundCompassTag");
	CHECK(button && *button == 1001 && compass && *compass == 1002);
	const CGFloat *height = address("MKPopoverSmallCalloutHeight"), *bottom = address("MKTransitArtworkIncidentBadgeBottomOffset");
	const CGFloat *trailing = address("MKTransitArtworkIncidentBadgeTrailingOffset"), *width = address("MKTransitInfoLabelViewNoMaxWidth");
	CHECK(height && *height == 48 && bottom && *bottom == 2 && trailing && *trailing == 6 && width && *width == -1);
	const double *level = address("_MKURLHandlerDefaultZoomLevel");
	NSNumber **separator = address("MKMenuSeperatorIdentifier");
	CHECK(level && *level == 16 && separator && [*separator isEqual: [NSNumber numberWithUnsignedInteger: NSUIntegerMax]]);
}

typedef struct { double x, y, width, height; } MapRect;
typedef struct { uint64_t words[62]; } Metrics;
typedef struct { int64_t values[7]; } Cartographic;
typedef struct { BOOL first; void *second; BOOL third, fourth, fifth; double now; } Options;

static double number(uint64_t word)
{
	double result;
	memcpy(&result, &word, sizeof(result));
	return result;
}

static void checkFunctions(void)
{
	BOOL (*catalyst)(void) = address("MapKitIdiomIsMacCatalyst"), (*arm)(void) = address("_MKIsIOSARMAppOnMac");
	BOOL (*modern)(void) = address("_MKMapViewUseModernControls"), (*consent)(void) = address("MKGetHasUserConsentedToAddingContributions");
	CHECK(catalyst && !catalyst() && arm && !arm() && modern && modern() && consent && !consent());
	NSString *(*current)(void) = address("MKLocalizedStringForCurrentLocation");
	NSString *(*approximate)(void) = address("MKLocalizedStringForApproximateLocation");
	CHECK(current && [current() length] > 0 && approximate && [approximate() length] > 0 && ![current() isEqual: approximate()]);
	NSString *(*symbol)(NSLocale *) = address("MKCurrencySymbolForLocale");
	CHECK(symbol && [symbol([NSLocale localeWithLocaleIdentifier: @"de_DE"]) isEqual: @"\u20ac"]);
	CHECK(symbol && [symbol([NSLocale localeWithLocaleIdentifier: @"de_CH"]) isEqual: @"$"] && [symbol(nil) isEqual: @"$"]);
	double (*zoom)(double) = address("MKZoomLevelForScaleF");
	CHECK(zoom && zoom(1) == 21 && zoom(2) == 22 && zoom(0.5) == 20 && zoom(0) == 0 && zoom(1e-9) == 0);
	MapRect (*rect)(double, double, double, double, double) = address("MKMapRectMakeWithZoomLevel");
	if (rect) {
		MapRect r = rect(1000, 2000, 10, 300, 200);
		CHECK(r.x == -306200 && r.y == -202800 && r.width == 614400 && r.height == 409600);
	}
	Metrics (*compact)(void) = address("MKDefaultCompactManeuverMetrics"), (*junction)(void) = address("MKDefaultJunctionManeuverMetrics");
	if (compact && junction) {
		Metrics c = compact(), j = junction();
		CHECK((c.words[0] & 0xff) == 1 && number(c.words[1]) == 35 && c.words[14] == 3 && number(c.words[41]) == 42.5);
		CHECK((uint32_t)c.words[42] == 0x01010001 && c.words[43] == 0 && c.words[61] == 0);
		CHECK((j.words[0] & 0xff) == 0 && number(j.words[1]) == 56 && j.words[14] == 3 && number(j.words[40]) == 30);
		CHECK((uint32_t)j.words[42] == 0x01000001 && number(j.words[48]) == 8 && j.words[61] == 0);
	}
	Cartographic (*cartographic)(void) = address("_MKCartographicConfigurationDefault");
	if (cartographic) {
		Cartographic c = cartographic();
		CHECK(c.values[0] == 0 && c.values[1] == 1 && c.values[2] == 0 && c.values[4] == 1 && c.values[6] == 0);
	}
	Options (*options)(void) = address("MKFormattedStringOptionsMakeDefault");
	if (options) {
		Options o = options();
		CHECK(o.first && !o.second && !o.third && !o.fourth && !o.fifth);
		CHECK([NSDate timeIntervalSinceReferenceDate] - o.now < 60 && o.now <= [NSDate timeIntervalSinceReferenceDate]);
	}
	NSInteger (*diagnosis)(void) = address("MKCurrentNetworkConnectionFailureDiagnosis");
	CHECK(diagnosis && diagnosis() == 0);
	// Not called: what these take is not known, and the consent is a setting of the user
	address("MKGuidanceManeuverArrowMetricsApplyScaleForContent");
	address("MKServiceGapDescription");
	address("MKTransitLiveDepartureColorForLiveStatus");
	address("MKTransitLiveDepartureColorForViewWithLiveStatus");
	address("MKSetHasUserConsentedToAddingContributions");
}

int main(void)
{
	@autoreleasepool {
		checkClasses();
		checkValues();
		checkFunctions();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
