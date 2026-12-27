// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <CoreLocation/CoreLocation.h>
#import <Foundation/Foundation.h>
#include <math.h>
#include <pthread.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

typedef struct { double latitude, longitude; } GEOCoordinate;

#pragma mark Types

static NSString *const entryTypes[] = { @"Unknown", @"Home", @"Work", @"CalendarEvent", @"FrequentLocation", @"RecentHistory",
	@"OldPreYukonFavorite", @"ParkedCar", @"RestaurantReservation", @"Ridesharing", @"CarPlayLowEnergy", @"ResumeRoute", @"AppConnection",
	@"Hotel", @"CarRental", @"TravelFlight", @"TicketedEvent", @"Portrait", @"UserPlace", @"School", @"VehicleSetup", @"RatingRequest",
	@"FavoriteButton", @"OrderStatus", @"ContactActivity", @"CurrentLocationOfInterest" };
static const NSInteger entryTypeCount = sizeof(entryTypes) / sizeof(entryTypes[0]);

EXPORT NSString *NSStringFromMapsSuggestionsEntryType(NSInteger type)
{
	return type >= 0 && type < entryTypeCount ? entryTypes[type] : nil;
}

EXPORT void MapsSuggestionsEntryTypeEnumerate(void (^block)(NSInteger type))
{
	for (NSInteger type = 0; type < entryTypeCount; type++) block(type);
}

// What the four behaviors are is not known.
EXPORT void MapsSuggestionsRemovalBehaviorEnumerate(void (^block)(NSInteger behavior))
{
	for (NSInteger behavior = 1; behavior <= 8; behavior *= 2) block(behavior);
}

EXPORT NSInteger MapsSuggestionsShortcutTypeFromEntryType(NSInteger type)
{
	switch (type) {
		case 1: return 2; // Home
		case 2: return 3; // Work
		case 18: return 1; // UserPlace, MapItem
		case 19: return 5; // School
		case 22: return 6; // FavoriteButton
		default: return 0;
	}
}

EXPORT NSString *NSStringFromMapsSuggestionsShortcutType(NSInteger type)
{
	switch (type) {
		case 0: return @"Unknown";
		case 1: return @"MapItem";
		case 2: return @"Home";
		case 3: return @"Work";
		case 5: return @"School";
		case 6: return @"FavoriteButton";
		default: return @"UnsupportedType";
	}
}

// Locations of interest: 0 is home, 1 work, 2 school, 3 gym
EXPORT NSInteger shortcutTypeForLOIType(NSInteger type)
{
	switch (type) {
		case -1: return 1;
		case 0: return 2;
		case 1: return 3;
		case 2: return 5;
		case 3: return 1;
		default: return 0;
	}
}

EXPORT NSInteger MSgLOITypeForRTLOIType(NSInteger type)
{
	return type >= -1 && type <= 3 ? type : 0;
}

EXPORT int32_t GEOTransportTypeFromGEOTransportTypePreference(NSInteger preference)
{
	switch (preference) {
		case 1: return 2;
		case 2: return 1;
		case 4: return 3;
		default: return 0;
	}
}

#pragma mark Texts, in English only and in Darling's own wording

EXPORT NSString *MapsSuggestionsLocalizedTitleForShortcutType(NSInteger type)
{
	switch (type) {
		case 2: return @"Home address";
		case 3: return @"Workplace";
		case 5: return @"School address";
		default: return @"Other place";
	}
}

EXPORT NSString *MapsSuggestionsLocalizedMyTitleForShortcutType(NSInteger type)
{
	switch (type) {
		case 2: return @"Where I live";
		case 3: return @"Where I work";
		case 5: return @"Where I learn";
		default: return @"Other place";
	}
}

EXPORT NSString *MapsSuggestionsRoutineLocalizedLabelLOIType(NSInteger type, NSString *label)
{
	static NSString *const labels[] = { @"Home address", @"Workplace", @"School address", @"Sports" };
	return label ?: type >= 0 && type < 4 ? labels[type] : @"";
}

EXPORT NSString *MapsSuggestionsLocalizedShortcutSubString(NSString *first, NSString *second)
{
	return [NSString stringWithFormat:@"%@, %@", first, second];
}

#define TEXT(name, text) EXPORT NSString *name(void) { return text; }
TEXT(MapsSuggestionsLocalizedAddShortcutString, @"New shortcut")
TEXT(MapsSuggestionsLocalizedNearbyTransitFullString, @"Buses and trains around you")
TEXT(MapsSuggestionsLocalizedNearbyTransitFullSubtitleString, @"What leaves soon around you")
TEXT(MapsSuggestionsLocalizedNearbyTransitShortString, @"Buses and trains")
TEXT(MapsSuggestionsLocalizedNearbyTransitShortSubtitleString, @"Around you")
TEXT(MapsSuggestionsSeePlacesYouveVisitedString, @"Show where you were")
TEXT(MapsSuggestionsSufficientVisitsMessageString, @"Look back at your trips, sorted by topic and town.")

EXPORT NSString *MapsSuggestionsNonNilString(NSString *text, NSString *other)
{
	return text ?: other;
}

#pragma mark Places

EXPORT CLLocationCoordinate2D CLLocationCoordinate2DFromGEOLocationCoordinate2D(GEOCoordinate coordinate)
{
	return (CLLocationCoordinate2D){ coordinate.latitude, coordinate.longitude };
}

EXPORT GEOCoordinate GEOLocationCoordinate2DFromCLLocationCoordinate2D(CLLocationCoordinate2D coordinate)
{
	return (GEOCoordinate){ coordinate.latitude, coordinate.longitude };
}

EXPORT CLLocation *CLLocationFromGEOLocationCoordinate2D(GEOCoordinate coordinate)
{
	return [[[CLLocation alloc] initWithLatitude:coordinate.latitude longitude:coordinate.longitude] autorelease];
}

// How to read a location of GeoServices is not known: that part is a stub. For nil, macOS returns this empty location.
EXPORT CLLocation *CLLocationFromGEOLocation(id location)
{
	if (location) {
		NSLog(@"MapsSuggestions: CLLocationFromGEOLocation is a stub");
		return nil;
	}
	return [[[CLLocation alloc] initWithCoordinate:CLLocationCoordinate2DMake(0, 0) altitude:0 horizontalAccuracy:0 verticalAccuracy:0
		course:0 speed:0 timestamp:[NSDate dateWithTimeIntervalSinceReferenceDate:0]] autorelease];
}

EXPORT NSString *NSStringFromCLLocationCoordinate(CLLocationCoordinate2D coordinate)
{
	if (!CLLocationCoordinate2DIsValid(coordinate)) return @"no place";
	return [NSString stringWithFormat:@"<%+f,%+f>", coordinate.latitude, coordinate.longitude];
}

EXPORT BOOL MapsSuggestionsIsValidLocation(CLLocation *location)
{
	return location && CLLocationCoordinate2DIsValid([location coordinate]) && [location horizontalAccuracy] >= 0;
}

static pthread_mutex_t locationLock = PTHREAD_MUTEX_INITIALIZER;
static CLLocation *mostRecentLocation;

// Nil does not replace the last location, an older or invalid one does.
EXPORT void MapsSuggestionsSetMostRecentLocation(CLLocation *location)
{
	if (!location) return;
	pthread_mutex_lock(&locationLock);
	CLLocation *previous = mostRecentLocation;
	mostRecentLocation = [location retain];
	pthread_mutex_unlock(&locationLock);
	[previous release];
}

EXPORT CLLocation *MapsSuggestionsMostRecentLocation(void)
{
	pthread_mutex_lock(&locationLock);
	CLLocation *location = [mostRecentLocation retain];
	pthread_mutex_unlock(&locationLock);
	return [location autorelease];
}

// No other source of a location is known here.
EXPORT CLLocation *MapsSuggestionsCurrentBestLocation(void)
{
	return MapsSuggestionsMostRecentLocation();
}

EXPORT NSString *NSStringFromMapsSuggestionsCurrentBestLocation(void)
{
	CLLocation *location = MapsSuggestionsCurrentBestLocation();
	return location ? NSStringFromCLLocationCoordinate([location coordinate]) : @"<no location>";
}

#pragma mark Time, files and settings

EXPORT NSDate *MapsSuggestionsNow(void)
{
	return [NSDate date];
}

EXPORT NSDate *MapsSuggestionsNowWithOffset(NSTimeInterval seconds)
{
	return [NSDate dateWithTimeIntervalSinceNow:seconds];
}

EXPORT NSTimeZone *MapsSuggestionsTimeZone(void)
{
	return [NSTimeZone systemTimeZone];
}

// Compares the number of the day in the year. The year itself does not count.
// QUIRK: on macOS 26.7.3, after the end of February of a leap year, this is another date than in other years: March 1, 2023 and
// February 29, 2024 are the same day (black-box observation, tier 2: run 52042551835 in PROVENANCE.md, tests/src/mapssuggestions.m).
EXPORT BOOL MapsSuggestionsIsSameDayOfYear(NSDate *a, NSDate *b)
{
	if (!a || !b) return a == b;
	NSCalendar *calendar = [NSCalendar currentCalendar];
	return [calendar ordinalityOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitYear forDate:a]
		== [calendar ordinalityOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitYear forDate:b];
}

// The directory is there after the first call.
EXPORT NSString *MapsSuggestionsDefaultCacheDirectory(void)
{
	static NSString *directory;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		directory = [[NSHomeDirectory() stringByAppendingPathComponent:@"com.apple.Maps.Suggestions"] copy];
		[[NSFileManager defaultManager] createDirectoryAtPath:directory withIntermediateDirectories:YES attributes:nil error:NULL];
	});
	return directory;
}

static BOOL verbose;

EXPORT BOOL MapsSuggestionsLoggingIsVerbose(void)
{
	return verbose;
}

EXPORT void MapsSuggestionsLoggingEnableVerbose(BOOL enable)
{
	verbose = enable;
}

EXPORT double MapsSuggestionsConfidenceDontKnow(void)
{
	return 0;
}

// Darling does not reduce the accuracy of locations.
EXPORT BOOL MapsSuggestionsIsInCoarseLocation(void)
{
	return NO;
}

// Darling cannot hide or lock applications.
EXPORT BOOL isExtensionHidden(NSString *identifier)
{
	return NO;
}

EXPORT BOOL isExtensionLocked(NSString *identifier)
{
	return NO;
}

#pragma mark Stubs

// The content of an entry, a visit or a map item is not known here. With nil, macOS returns the same.
#define STUB(name) EXPORT void *name(void) { NSLog(@"MapsSuggestions: %s is a stub", #name); return NULL; }
#define STUB_NUMBER(name, type, value) EXPORT type name(void) { NSLog(@"MapsSuggestions: %s is a stub", #name); return value; }

STUB(GEOMapItemFromMapsSuggestionsEntry)
STUB(MapsSuggestionsLocationForMapItem)
STUB(MapsSuggestionsMapItemCityName)
STUB(MapsSuggestionsMapItemConvertIfNeeded)
STUB(MapsSuggestionsMapItemShortAddress)
STUB(MapsSuggestionsMapItemStreetWithNumber)
STUB_NUMBER(isLikelyMeetup, BOOL, NO)
STUB_NUMBER(isLikelyMeetupThroughFindMy, BOOL, NO)
STUB_NUMBER(isLikelyMeetupThroughMessages, BOOL, NO)
STUB_NUMBER(isRecentlyShared, BOOL, NO)
STUB_NUMBER(MapsSuggestionsEntryIsNearbyTransit, BOOL, NO)
STUB_NUMBER(MapsSuggestionsIsValidVisit, BOOL, NO)
// The numbers that macOS gave in every try. Setting the second one had no effect there.
STUB_NUMBER(MapsSuggestionsTransportModeForOriginAndDestination, int32_t, 4)
STUB_NUMBER(MapsSuggestionsGetTransportationModeDebugPanelSetting, NSInteger, 1)
STUB(MapsSuggestionsSetTransportationModeDebugPanelSetting)

// macOS returns a GEOFeatureStyleAttributes, which GeoServices does not implement here.
STUB(MapsSuggestionsShortcutTypeStyleAttributes)

// What macOS returns is not known. An unknown distance is not a number, so that it is neither near nor far.
STUB_NUMBER(MapsSuggestionsDistanceBetweenEntries, double, NAN)
STUB_NUMBER(MapsSuggestionsDistanceFromHereToEntry, double, NAN)
STUB(MapsSuggestionsLogPredictedTransportMode)
STUB(MapsSuggestionsShortcutSplit)
STUB(MapsSuggestionsShortcutUniqueIdentifier)
