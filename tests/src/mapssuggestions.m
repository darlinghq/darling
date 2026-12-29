// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The names of MapsSuggestions that Maps imports, and the functions, with the results of macOS 26.7.3 in English.
// Build on a Mac: clang mapssuggestions.m -framework Foundation -framework CoreLocation

#import <CoreLocation/CoreLocation.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <math.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define CALL(type, name, ...) ((type (*)(__VA_ARGS__))dlsym(framework, #name))

typedef struct { double latitude, longitude; } Coordinate;

// A superclass and the classes that derive from it
static const char *const classes[][2] = {
	{ "MapsSuggestionsBaseFilter",
		"MapsSuggestionsBlockFilter MapsSuggestionsFlightDeparturesOnlyFilter MapsSuggestionsFlightTooFarFilter " },
	{ "MapsSuggestionsBaseImprover",
		"MapsSuggestionsHomeWorkImprover " },
	{ "MapsSuggestionsBaseSource",
		"MapsSuggestionsRatingRequestSource " },
	{ "MapsSuggestionsBaseTitleFormatter",
		"MapsSuggestionsShortcutTitleFormatter " },
	{ "MapsSuggestionsSignalPack",
		"MapsSuggestionsMutableSignalPack " },
	{ "NSObject",
		"MapsSuggestionsAppGuardian MapsSuggestionsBaseLocationUpdater MapsSuggestionsBaseSource "
		"MapsSuggestionsCanKicker MapsSuggestionsContact MapsSuggestionsContacts "
		"MapsSuggestionsCorrectedMapItemProvider MapsSuggestionsDonater MapsSuggestionsEngineBuilder "
		"MapsSuggestionsEntry MapsSuggestionsLocationOfInterest MapsSuggestionsMapsSync "
		"MapsSuggestionsMapsSyncShortcutStorage MapsSuggestionsMeCard MapsSuggestionsPredictor "
		"MapsSuggestionsRealNetworkRequester MapsSuggestionsRoutine MapsSuggestionsSelfBuildingResourceDepot "
		"MapsSuggestionsSharedEventStore MapsSuggestionsShortcut MapsSuggestionsShortcutManager "
		"MapsSuggestionsSignalPack MapsSuggestionsSiri " },
};

// Functions and settings
static const char symbols[] =
	"CLLocationCoordinate2DFromGEOLocationCoordinate2D CLLocationFromGEOLocation "
	"CLLocationFromGEOLocationCoordinate2D GEOLocationCoordinate2DFromCLLocationCoordinate2D "
	"GEOMapItemFromMapsSuggestionsEntry GEOTransportTypeFromGEOTransportTypePreference isExtensionHidden "
	"isExtensionLocked isLikelyMeetup isLikelyMeetupThroughFindMy isLikelyMeetupThroughMessages isRecentlyShared "
	"MapsSuggestionsConfidenceDontKnow MapsSuggestionsCurrentBestLocation MapsSuggestionsDefaultCacheDirectory "
	"MapsSuggestionsDistanceBetweenEntries MapsSuggestionsDistanceFromHereToEntry "
	"MapsSuggestionsEntryIsNearbyTransit MapsSuggestionsEntryTypeEnumerate "
	"MapsSuggestionsGetTransportationModeDebugPanelSetting MapsSuggestionsIsInCoarseLocation "
	"MapsSuggestionsIsSameDayOfYear MapsSuggestionsIsValidLocation MapsSuggestionsIsValidVisit "
	"MapsSuggestionsLocalizedAddShortcutString MapsSuggestionsLocalizedMyTitleForShortcutType "
	"MapsSuggestionsLocalizedNearbyTransitFullString MapsSuggestionsLocalizedNearbyTransitFullSubtitleString "
	"MapsSuggestionsLocalizedNearbyTransitShortString MapsSuggestionsLocalizedNearbyTransitShortSubtitleString "
	"MapsSuggestionsLocalizedShortcutSubString MapsSuggestionsLocalizedTitleForShortcutType "
	"MapsSuggestionsLocationForMapItem MapsSuggestionsLoggingEnableVerbose MapsSuggestionsLoggingIsVerbose "
	"MapsSuggestionsLogPredictedTransportMode MapsSuggestionsMapItemCityName MapsSuggestionsMapItemConvertIfNeeded "
	"MapsSuggestionsMapItemShortAddress MapsSuggestionsMapItemStreetWithNumber MapsSuggestionsMostRecentLocation "
	"MapsSuggestionsNonNilString MapsSuggestionsNow MapsSuggestionsNowWithOffset "
	"MapsSuggestionsRemovalBehaviorEnumerate MapsSuggestionsRoutineLocalizedLabelLOIType "
	"MapsSuggestionsSeePlacesYouveVisitedString MapsSuggestionsSetMostRecentLocation "
	"MapsSuggestionsSetTransportationModeDebugPanelSetting MapsSuggestionsShortcutSplit "
	"MapsSuggestionsShortcutTypeFromEntryType MapsSuggestionsShortcutTypeStyleAttributes "
	"MapsSuggestionsShortcutUniqueIdentifier MapsSuggestionsSufficientVisitsMessageString MapsSuggestionsTimeZone "
	"MapsSuggestionsTransportModeForOriginAndDestination MSgLOITypeForRTLOIType NSStringFromCLLocationCoordinate "
	"NSStringFromMapsSuggestionsCurrentBestLocation NSStringFromMapsSuggestionsEntryType "
	"NSStringFromMapsSuggestionsShortcutType shortcutTypeForLOIType "
	"GEOConfigMapsSuggestionsCurrentLocationOfInterestShowLowConfidenceSuggestions "
	"GEOConfigMapsSuggestionsLocationManagerSLCEnabled GEOConfigMapsSuggestionsLocationManagerVMEnabled "
	"GEOConfigMapsSuggestionsNavigationTrackingTaskMaxAge GEOConfigMapsSuggestionsNavigationTrackingTaskMaxDistance "
	"GEOConfigMapsSuggestionsNavigationTrackingTaskMinVisits GEOConfigMapsSuggestionsOrderStatusCategoryIconEnabled "
	"GEOConfigMapsSuggestionsPortraitRetryWithoutCurrentLocationInSeconds "
	"GEOConfigMapsSuggestionsPortraitSourceEnabled GEOConfigMapsSuggestionsPortraitUpdateLookIntervalInSeconds "
	"GEOConfigMapsSuggestionsRatingRequestSourceBuiltOnlyForMaps GEOConfigMapsSuggestionsRidesharingCompletedWeight "
	"GEOConfigMapsSuggestionsRidesharingDistantInitialWeight "
	"GEOConfigMapsSuggestionsRidesharingExpirationOverflowInSeconds "
	"GEOConfigMapsSuggestionsRidesharingInitialWeight GEOConfigMapsSuggestionsRidesharingSourceEnabled "
	"GEOConfigMapsSuggestionsRidesharingSourceRefreshDelay GEOConfigMapsSuggestionsRidesharingUpcomingInitialWeight "
	"GEOConfigMapsSuggestionsRidesharingUpcomingIntervalInSeconds "
	"GEOConfigMapsSuggestionsRidesharingUpdateLookIntervalInSeconds "
	"GEOConfigMapsSuggestionsShortcutManagerBehaviorSetupPlaceholderWhenNoContactsConsent "
	"GEOConfigMapsSuggestionsVirtualGarageSourceEnabled GEOConfigMapsSuggestionsVisitsLoaderAnalyticsOptOut "
	"GEOConfigMapsSuggestionsVisitsLoaderMapItemHydrationTimerInterval "
	"GEOConfigMapsSuggestionsVisitsLoaderMaxMapItemsHydrated GEOConfigMapsSuggestionsVisitsLoaderMaxVisitAge "
	"GEOConfigMapsSuggestionsVisitsLoaderMinimumTimeBetweenRuns "
	"GEOConfigMapsSuggestionsVisitsLoaderSufficientVisitsNotificationMinCategories "
	"GEOConfigMapsSuggestionsVisitsLoaderSufficientVisitsNotificationMinCities "
	"GEOConfigNavdAirportArrivalAnnouncerInsideAirportThreshold GEOConfigRideBookingRideOptionRefreshInterval ";

static void *framework;
static int failures;

static void expect(BOOL right, const char *what)
{
	if (right) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void same(NSString *text, NSString *expected, const char *what)
{
	if (text == expected || [text isEqualToString:expected]) return;
	printf("FAIL: %s is %s\n", what, text ? [text UTF8String] : "nil");
	failures++;
}

// The wording is Darling's own, so on macOS only the presence of a text is checked.
static void worded(NSString *value, NSString *darling, const char *what)
{
#ifdef DARLING
	same(value, darling, what);
#else
	expect([value length] > 0, what);
#endif
}

static void testNames(void)
{
	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		for (NSString *each in [[NSString stringWithUTF8String:classes[i][1]] componentsSeparatedByString:@" "]) {
			if (![each length]) continue;
			// Maps links to the symbol, a registered class is not enough.
			Class class = (Class)dlsym(framework, [[@"OBJC_CLASS_$_" stringByAppendingString:each] UTF8String]);
			expect(class && !strcmp(class_getName(class_getSuperclass(class)), classes[i][0]), [each UTF8String]);
#ifdef DARLING
			// The classes are stubs here: a message that nobody implements gives nil.
			expect(![class performSelector:@selector(darlingTestMessage)]
				&& ![[[[class alloc] init] autorelease] performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
		}
	}
	for (NSString *each in [[NSString stringWithUTF8String:symbols] componentsSeparatedByString:@" "])
		expect(![each length] || dlsym(framework, [each UTF8String]), [each UTF8String]);
}

static void testTypes(void)
{
	static const char *const names[] = { "Unknown", "Home", "Work", "CalendarEvent", "FrequentLocation", "RecentHistory", "OldPreYukonFavorite",
		"ParkedCar", "RestaurantReservation", "Ridesharing", "CarPlayLowEnergy", "ResumeRoute", "AppConnection", "Hotel", "CarRental", "TravelFlight",
		"TicketedEvent", "Portrait", "UserPlace", "School", "VehicleSetup", "RatingRequest", "FavoriteButton", "OrderStatus", "ContactActivity",
		"CurrentLocationOfInterest" };
	NSString *(*entryName)(long) = CALL(NSString *, NSStringFromMapsSuggestionsEntryType, long);
	long (*shortcut)(long) = CALL(long, MapsSuggestionsShortcutTypeFromEntryType, long);
	for (long i = -1; i < 32; i++) {
		same(entryName(i), i >= 0 && i < 26 ? [NSString stringWithUTF8String:names[i]] : nil, "entry type");
		expect(shortcut(i) == (i == 1 ? 2 : i == 2 ? 3 : i == 18 ? 1 : i == 19 ? 5 : i == 22 ? 6 : 0), "shortcut type of an entry type");
	}
	__block long sum = 0, count = 0;
	CALL(void, MapsSuggestionsEntryTypeEnumerate, id)(^(long type) { sum += type; count++; });
	expect(sum == 325 && count == 26, "all entry types");
	sum = count = 0;
	CALL(void, MapsSuggestionsRemovalBehaviorEnumerate, id)(^(long behavior) { sum += behavior; count++; });
	expect(sum == 15 && count == 4, "all removal behaviors");

	static const char *const shortcuts[] = { "UnsupportedType", "Unknown", "MapItem", "Home", "Work", "UnsupportedType", "School", "FavoriteButton", "UnsupportedType" };
	static NSString *const titles[] = { @"Other place", @"Other place", @"Other place", @"Home address", @"Workplace", @"Other place", @"School address", @"Other place", @"Other place" };
	static NSString *const mine[] = { @"Other place", @"Other place", @"Other place", @"Where I live", @"Where I work", @"Other place", @"Where I learn", @"Other place", @"Other place" };
	static const long fromInterest[] = { 1, 2, 3, 5, 1, 0, 0, 0, 0 }, interest[] = { -1, 0, 1, 2, 3, 0, 0, 0, 0 }, transport[] = { 0, 0, 2, 1, 0, 3, 0, 0, 0 };
	for (long i = 0; i < 9; i++) {
		same(CALL(NSString *, NSStringFromMapsSuggestionsShortcutType, long)(i - 1), [NSString stringWithUTF8String:shortcuts[i]], "shortcut type");
		worded(CALL(NSString *, MapsSuggestionsLocalizedTitleForShortcutType, long)(i - 1), titles[i], "title");
		worded(CALL(NSString *, MapsSuggestionsLocalizedMyTitleForShortcutType, long)(i - 1), mine[i], "my title");
		expect(CALL(long, shortcutTypeForLOIType, long)(i - 1) == fromInterest[i], "shortcut type of a location of interest");
		expect(CALL(long, MSgLOITypeForRTLOIType, long)(i - 1) == interest[i], "type of a location of interest");
		expect(CALL(int, GEOTransportTypeFromGEOTransportTypePreference, long)(i - 1) == transport[i], "transport type");
	}
}

static void testTexts(void)
{
	NSString *(*label)(long, id) = CALL(NSString *, MapsSuggestionsRoutineLocalizedLabelLOIType, long, id);
	worded(label(0, nil), @"Home address", "label 0"), worded(label(1, nil), @"Workplace", "label 1"), worded(label(2, nil), @"School address", "label 2");
	worded(label(3, nil), @"Sports", "label 3"), same(label(4, nil), @"", "label 4"), same(label(-1, nil), @"", "label -1"), same(label(0, @"x"), @"x", "own label");
	NSString *(*sub)(id, id) = CALL(NSString *, MapsSuggestionsLocalizedShortcutSubString, id, id);
	worded(sub(@"x", @"y"), @"x, y", "subtitle"), expect([sub(@"x", @"y") hasPrefix:@"x"] && [sub(@"x", @"y") hasSuffix:@"y"], "parts of a subtitle"), worded(sub(@"x", nil), @"x, (null)", "half a subtitle");
	NSString *(*nonNil)(id, id) = CALL(NSString *, MapsSuggestionsNonNilString, id, id);
	same(nonNil(@"", @"b"), @"", "empty text"), same(nonNil(nil, @"b"), @"b", "other text"), same(nonNil(nil, nil), nil, "no text");
	worded(CALL(NSString *, MapsSuggestionsLocalizedAddShortcutString, void)(), @"New shortcut", "add");
	worded(CALL(NSString *, MapsSuggestionsLocalizedNearbyTransitFullString, void)(), @"Buses and trains around you", "nearby transit");
	worded(CALL(NSString *, MapsSuggestionsLocalizedNearbyTransitFullSubtitleString, void)(), @"What leaves soon around you", "nearby transit, subtitle");
	worded(CALL(NSString *, MapsSuggestionsLocalizedNearbyTransitShortString, void)(), @"Buses and trains", "transit");
	worded(CALL(NSString *, MapsSuggestionsLocalizedNearbyTransitShortSubtitleString, void)(), @"Around you", "transit, subtitle");
	worded(CALL(NSString *, MapsSuggestionsSeePlacesYouveVisitedString, void)(), @"Show where you were", "visited places");
	worded(CALL(NSString *, MapsSuggestionsSufficientVisitsMessageString, long, long)(1, 1), @"Look back at your trips, sorted by topic and town.", "recap");
}

static void testPlaces(void)
{
	Coordinate there = CALL(Coordinate, CLLocationCoordinate2DFromGEOLocationCoordinate2D, Coordinate)((Coordinate){ 1.5, 2.5 });
	Coordinate back = CALL(Coordinate, GEOLocationCoordinate2DFromCLLocationCoordinate2D, Coordinate)((Coordinate){ 100, 200 });
	expect(there.latitude == 1.5 && there.longitude == 2.5 && back.latitude == 100 && back.longitude == 200, "coordinates");
	NSString *(*text)(Coordinate) = CALL(NSString *, NSStringFromCLLocationCoordinate, Coordinate);
	same(text((Coordinate){ 37.774929, -122.419416 }), @"<+37.774929,-122.419416>", "text of a coordinate");
	same(text((Coordinate){ 0, 0 }), @"<+0.000000,+0.000000>", "text of 0, 0"), worded(text((Coordinate){ 0, 200 }), @"no place", "text of no place");
	worded(text((Coordinate){ NAN, 1 }), @"no place", "text of a place that is not a number");

	CLLocation *made = CALL(CLLocation *, CLLocationFromGEOLocationCoordinate2D, Coordinate)((Coordinate){ 1.5, 2.5 });
	expect([made coordinate].latitude == 1.5 && [made coordinate].longitude == 2.5 && [made horizontalAccuracy] == 0 && [made verticalAccuracy] == -1, "location");
	CLLocation *empty = CALL(CLLocation *, CLLocationFromGEOLocation, id)(nil);
	expect(empty && [empty coordinate].latitude == 0 && [empty coordinate].longitude == 0 && [empty horizontalAccuracy] == 0
		&& [empty verticalAccuracy] == 0 && [empty speed] == 0 && [empty course] == 0
		&& [[empty timestamp] timeIntervalSinceReferenceDate] == 0, "location from nil");
	BOOL (*valid)(id) = CALL(BOOL, MapsSuggestionsIsValidLocation, id);
	CLLocation *outside = [[[CLLocation alloc] initWithLatitude:91 longitude:0] autorelease];
	CLLocation *unknown = [[[CLLocation alloc] initWithCoordinate:CLLocationCoordinate2DMake(1, 2) altitude:0 horizontalAccuracy:-1 verticalAccuracy:-1
		timestamp:[NSDate date]] autorelease];
	expect(valid(made) && !valid(nil) && !valid(outside) && !valid(unknown), "valid location");

	CLLocation *(*recent)(void) = CALL(CLLocation *, MapsSuggestionsMostRecentLocation, void), *(*best)(void) = CALL(CLLocation *, MapsSuggestionsCurrentBestLocation, void);
	void (*set)(id) = CALL(void, MapsSuggestionsSetMostRecentLocation, id);
	NSString *(*bestText)(void) = CALL(NSString *, NSStringFromMapsSuggestionsCurrentBestLocation, void);
	expect(!recent() && !best(), "location before the first one"), worded(bestText(), @"<no location>", "text of no location");
	set(made);
	expect(recent() == made && best() == made, "most recent location"), same(bestText(), @"<+1.500000,+2.500000>", "text of the best location");
	set(nil);
	expect(recent() == made, "nil replaces the most recent location");
	set(outside);
	expect(recent() == outside, "an invalid location does not replace the most recent one");
}

static void testTimeAndFiles(void)
{
	expect(fabs([CALL(NSDate *, MapsSuggestionsNow, void)() timeIntervalSinceNow]) < 30, "now");
	expect(fabs([CALL(NSDate *, MapsSuggestionsNowWithOffset, double)(600) timeIntervalSinceNow] - 600) < 30, "in ten minutes");
	expect([CALL(NSTimeZone *, MapsSuggestionsTimeZone, void)() isEqual:[NSTimeZone systemTimeZone]], "time zone");

	BOOL (*sameDay)(id, id) = CALL(BOOL, MapsSuggestionsIsSameDayOfYear, id, id);
	NSCalendar *calendar = [NSCalendar currentCalendar];
	NSDate *(^date)(int, int, int) = ^(int year, int month, int day) {
		NSDateComponents *parts = [[[NSDateComponents alloc] init] autorelease];
		[parts setYear:year], [parts setMonth:month], [parts setDay:day], [parts setHour:12];
		return [calendar dateFromComponents:parts];
	};
	expect(sameDay(date(2023, 1, 1), date(2025, 1, 1)) && !sameDay(date(2023, 1, 1), date(2023, 1, 2)), "same day of the year");
	// QUIRK in MapsSuggestionsFunctions.m: the day has the same number in the year, but another date.
	expect(sameDay(date(2023, 3, 1), date(2024, 2, 29)) && !sameDay(date(2023, 3, 1), date(2024, 3, 1)), "same day of a leap year");
	expect(sameDay(nil, nil) && !sameDay(date(2023, 1, 1), nil), "same day without a date");

	// If the directory is empty, remove it first, so that the call has to create it.
	rmdir([[NSHomeDirectory() stringByAppendingPathComponent:@"com.apple.Maps.Suggestions"] fileSystemRepresentation]);
	NSString *directory = CALL(NSString *, MapsSuggestionsDefaultCacheDirectory, void)();
	same(directory, [NSHomeDirectory() stringByAppendingPathComponent:@"com.apple.Maps.Suggestions"], "directory");
	expect([[NSFileManager defaultManager] fileExistsAtPath:directory], "the directory does not exist");

	BOOL (*verbose)(void) = CALL(BOOL, MapsSuggestionsLoggingIsVerbose, void);
	void (*enable)(BOOL) = CALL(void, MapsSuggestionsLoggingEnableVerbose, BOOL);
	expect(!verbose(), "verbose at first");
	enable(YES);
	expect(verbose(), "not verbose");
	enable(NO);
	expect(!verbose(), "still verbose");
	expect(CALL(double, MapsSuggestionsConfidenceDontKnow, void)() == 0, "confidence");
	expect(!CALL(BOOL, isExtensionHidden, id)(@"none") && !CALL(BOOL, isExtensionLocked, id)(@"none"), "hidden or locked application");
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);

	framework = dlopen("/System/Library/PrivateFrameworks/MapsSuggestions.framework/MapsSuggestions", RTLD_NOW);
	if (!framework) {
		printf("FAIL: %s\nFAILED\n", dlerror());
		return 1;
	}
	testNames();
	testTypes();
	testTexts();
	testPlaces();
	testTimeAndFiles();
	puts(failures ? "FAILED" : "PASS");
	[pool drain];
	return failures != 0;
}
