/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
#import <MapKit/MKMapConfiguration.h>
#import <MapKit/MKGeometry.h>
#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>
#include <math.h>

// Private MapKit names that the Maps app links. Darling has no map, place or guides service behind the classes, so
// unknown messages are logged and answered with nil. Values and behaviour as on macOS 26.7.3.
// Test: tests/src/mapkit_maps_app_names.m

// Keys of GeoServices settings: a number, then a pointer to the setting's description there, which is missing here.
typedef struct {
    uint64_t number;
    const void *description;
} MapKitConfigKey;

const MapKitConfigKey MapKitConfig_ArrowDrawingUseUpdatedGuidanceManeuverMetrics = { 93, NULL };
const MapKitConfigKey MapKitConfig_AutocompleteMinResponseTimeOverride = { 20, NULL };
const MapKitConfigKey MapKitConfig_Debug_AllowOverridingPhotoSlideshowCounts = { 66, NULL };
const MapKitConfigKey MapKitConfig_Debug_PhotoSlideshowOverrideCount = { 67, NULL };
const MapKitConfigKey MapKitConfig_DisableTransitReferenceDateUpdater = { 76, NULL };
const MapKitConfigKey MapKitConfig_ForceElevatedTerrainForStandardMap = { 81, NULL };
const MapKitConfigKey MapKitConfig_HTMLRenderedWebModulesDefaultHeight = { 82, NULL };
const MapKitConfigKey MapKitConfig_HTMLRenderedWebModuleShowsLoadingIndicator = { 84, NULL };
const MapKitConfigKey MapKitConfig_HTMLRenderedWebModulesShowCTAOverlay = { 85, NULL };
const MapKitConfigKey MapKitConfig_LocationManagerAssumeAccurateLocations = { 21, NULL };
const MapKitConfigKey MapKitConfig_MapItemURLExtraStorageEnabled = { 88, NULL };
const MapKitConfigKey MapKitConfig_MapTextSize = { 1, NULL };
const MapKitConfigKey MapKitConfig_MKHasUserGivenInformedConsentToAddContributions = { 64, NULL };
const MapKitConfigKey MapKitConfig_MKUseSerializedMapItemStorage = { 74, NULL };
const MapKitConfigKey MapKitConfig_MKWebContentDefaultHeight = { 70, NULL };
const MapKitConfigKey MapKitConfig_NewPuckEnabled = { 58, NULL };
const MapKitConfigKey MapKitConfig_PlaceCardCustomLayout = { 9, NULL };
const MapKitConfigKey MapKitConfig_PlaceLayoutDebugEnabled = { 8, NULL };
const MapKitConfigKey MapKitConfig_PlaceLayoutLogEnabled = { 10, NULL };
const MapKitConfigKey MapKitConfig_RAPFlowReportSomethingMissing = { 101, NULL };
const MapKitConfigKey MapKitConfig_RAPForceOverrideServerConfig = { 55, NULL };
const MapKitConfigKey MapKitConfig_RAPForceShowSuggestAnEditButton = { 48, NULL };
const MapKitConfigKey MapKitConfig_RideBookingShouldAutomaticallyEnableExtensions = { 12, NULL };
const MapKitConfigKey MapKitConfig_SearchCompleteRequestInterval = { 3, NULL };
const MapKitConfigKey MapKitConfig_SearchCompleteRequestIntervalCellular = { 2, NULL };
const MapKitConfigKey MapKitConfig_UserConsentState = { 73, NULL };
const MapKitConfigKey MapKitConfig_UserLocation_MinAccuracyRadius = { 60, NULL };
const MapKitConfigKey MapKitConfig_UserLocation_MinAccuracyUncertainty = { 61, NULL };
const MapKitConfigKey MapKitConfig_VectorKitDebugConsoleEnabled = { 103, NULL };

const CLLocationCoordinate2D MKCoordinateInvalid = { -180, -180 };
const MKCoordinateRegion MKCoordinateRegionInvalid = { { -180, -180 }, { NAN, NAN } };
const NSInteger MKLookAroundTTRButtonTag = 1001;
const NSInteger MKLookAroundCompassTag = 1002;
#if MAPKIT_UIKIT
const CGFloat MKPopoverSmallCalloutHeight = 50;
#else
const CGFloat MKPopoverSmallCalloutHeight = 48;
#endif
const CGFloat MKTransitArtworkIncidentBadgeBottomOffset = 2;
const CGFloat MKTransitArtworkIncidentBadgeTrailingOffset = 6;
const CGFloat MKTransitInfoLabelViewNoMaxWidth = -1;
const double _MKURLHandlerDefaultZoomLevel = 16;
NSNumber *MKMenuSeperatorIdentifier;

__attribute__((constructor)) static void initSeparator(void)
{
    MKMenuSeperatorIdentifier = [[NSNumber alloc] initWithUnsignedInteger:NSUIntegerMax];
}

BOOL MapKitIdiomIsMacCatalyst(void) { return NO; }
BOOL _MKIsIOSARMAppOnMac(void) { return NO; }
BOOL _MKMapViewUseModernControls(void) { return YES; }

// The wording is ours.
NSString *MKLocalizedStringForApproximateLocation(void) { return @"Approximate Position"; }
NSString *MKLocalizedStringForCurrentLocation(void) { return @"Your Position"; }

// A symbol of more than one character ("CHF", "kr") becomes "$".
NSString *MKCurrencySymbolForLocale(NSLocale *locale)
{
    NSString *symbol = [locale objectForKey:NSLocaleCurrencySymbol];
    return [symbol length] == 1 ? symbol : @"$";
}

// Zoom level 21 is one map point per screen point.
double MKZoomLevelForScaleF(double scale)
{
    double level = 21 + log2(scale);
    return level < 0 ? 0 : level;
}

MKMapRect MKMapRectMakeWithZoomLevel(MKMapPoint center, double zoomLevel, CGSize size)
{
    double scale = exp2(21 - zoomLevel), width = size.width * scale, height = size.height * scale;
    return MKMapRectMake(center.x - width / 2, center.y - height / 2, width, height);
}

// There is no account to keep the consent in; on macOS it also reads NO after it was set without one.
BOOL MKGetHasUserConsentedToAddingContributions(void) { return NO; }
void MKSetHasUserConsentedToAddingContributions(BOOL consented)
{
    NSLog(@"Stub called: MKSetHasUserConsentedToAddingContributions");
}

// 0: no failure
NSInteger MKCurrentNetworkConnectionFailureDiagnosis(void) { return 0; }

typedef struct {
    BOOL first;
    void *second;
    BOOL third, fourth, fifth;
    NSTimeInterval now;
} MKFormattedStringOptions;

MKFormattedStringOptions MKFormattedStringOptionsMakeDefault(void)
{
    return (MKFormattedStringOptions) { .first = YES, .now = [NSDate timeIntervalSinceReferenceDate] };
}

typedef struct {
    int64_t values[7];
} MKCartographicConfiguration;

MKCartographicConfiguration _MKCartographicConfigurationDefault(void)
{
    return (MKCartographicConfiguration) { { 0, 1, 0, 0, 1, 0, 0 } };
}

// Sizes for drawing junctions and arrows. The names of the fields are not known.
typedef struct {
    BOOL compact;
    double sizes[13];
    int64_t count;
    double arrow[27];
    BOOL flags[4];
    double rest[19];
} MKManeuverMetrics;
#if __LP64__
_Static_assert(sizeof(MKManeuverMetrics) == 496, "size on macOS");
#endif

MKManeuverMetrics MKDefaultCompactManeuverMetrics(void)
{
    return (MKManeuverMetrics) {
        YES, { 35, 30, 2.5, 6, 0, 12.880000114440918, 8, 2.5, 45, 8, 0, 12, 7 }, 3,
        { 8.25, 5.75, 9, 19.5, 7, 30, 11.5, 5, 5, 6.000000089406967, 12.090909034013748, 9.5, 0,
          5.454545617103577, 12.727273106575012, 12, 3.4963636100292206, 3.8945452868938446, 16.36363685131073, 2, 10, 5, 0, 3.4963636100292206, 3.8945452868938446, 12, 42.5 },
        { YES, NO, YES, YES }, { 0 }
    };
}

MKManeuverMetrics MKDefaultJunctionManeuverMetrics(void)
{
    return (MKManeuverMetrics) {
        NO, { 56, 56, 7, 7, 0, 30, 18.639999389648438, 4, 45, 8, 12, 22, 11 }, 3,
        { 18, 11, 35, 41, 0, 30, 16, 5, 5, 15.272727727890015, 30.54545545578003, 16, 16,
          13.236363530158997, 30.54545545578003, 23, 10.18181848526001, 6.1090909242630005, 30.54545545578003, 2, 15, 10, 0, 10.18181848526001, 6.1090909242630005, 30, 42.5 },
        { YES, NO, NO, YES }, { 0, 0, 0, 0, 0, 8 }
    };
}

// Scales most of the sizes on macOS. What gives the scale is not known, nor whether that argument comes first, so the
// sizes stay as they are.
MKManeuverMetrics MKGuidanceManeuverArrowMetricsApplyScaleForContent(MKManeuverMetrics metrics)
{
    NSLog(@"Stub called: MKGuidanceManeuverArrowMetricsApplyScaleForContent");
    return metrics;
}

// What these take and return is not known. nil is wrong for a caller that expects a structure.
#define UNKNOWN(name) id name(void) { NSLog(@"Stub called: " #name); return nil; }
UNKNOWN(MKServiceGapDescription)
UNKNOWN(MKTransitLiveDepartureColorForLiveStatus)
UNKNOWN(MKTransitLiveDepartureColorForViewWithLiveStatus)

#define PLACEHOLDER(name) \
@implementation name \
- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector { return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector); } \
- (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); } \
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector { return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector); } \
+ (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); }

@interface MKTransitItemReferenceDateUpdater : NSObject
@end
PLACEHOLDER(MKTransitItemReferenceDateUpdater)
@end

@interface MKAppleMediaServices : NSObject
@end
PLACEHOLDER(MKAppleMediaServices)
@end

@interface _MKCartographicMapConfiguration : MKMapConfiguration
@end
PLACEHOLDER(_MKCartographicMapConfiguration)
@end

@interface MKClipServices : NSObject
@end
PLACEHOLDER(MKClipServices)
@end

@interface MKCollectionStorageRefiner : NSObject
@end
PLACEHOLDER(MKCollectionStorageRefiner)
@end

@interface MKExploreGuidesRequest : NSObject
@end
PLACEHOLDER(MKExploreGuidesRequest)
@end

@interface MKFontManager : NSObject
@end
PLACEHOLDER(MKFontManager)
@end

@interface MKHapticEngine : NSObject
@end
PLACEHOLDER(MKHapticEngine)
@end

@interface MKLookAroundEntryPoint : NSObject
@end
PLACEHOLDER(MKLookAroundEntryPoint)
@end

@interface MKMapSnapshotCustomFeatureAnnotation : NSObject <NSSecureCoding>
@end
PLACEHOLDER(MKMapSnapshotCustomFeatureAnnotation)
// Nothing is kept: an archive written elsewhere loses its contents here, so reading one is logged.
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithCoder:(NSCoder *)coder { NSLog(@"Stub called: contents of an archived %@ are ignored", [self class]); return [self init]; }
- (void)encodeWithCoder:(NSCoder *)coder { }
@end

@interface MKPlaceActionEnvironment : NSObject
@end
PLACEHOLDER(MKPlaceActionEnvironment)
@end

@interface MKPlaceCardMenuBuildingOptions : NSObject
@end
PLACEHOLDER(MKPlaceCardMenuBuildingOptions)
@end

@interface MKPlaceCollectionMapItem : NSObject
@end
PLACEHOLDER(MKPlaceCollectionMapItem)
@end

@interface MKPOIEnrichmentAvailibility : NSObject
@end
PLACEHOLDER(MKPOIEnrichmentAvailibility)
@end

@interface MKPunchoutOptions : NSObject
@end
PLACEHOLDER(MKPunchoutOptions)
@end

@interface MKRatingStringBuilder : NSObject
@end
PLACEHOLDER(MKRatingStringBuilder)
@end

@interface MKRouteContextBuilder : NSObject
@end
PLACEHOLDER(MKRouteContextBuilder)
@end

@interface MKTransitMapItemUpdater : MKTransitItemReferenceDateUpdater
@end
PLACEHOLDER(MKTransitMapItemUpdater)
@end

@interface MKTransitText : NSObject
@end
PLACEHOLDER(MKTransitText)
@end

@interface MKURLContext : NSObject
@end
PLACEHOLDER(MKURLContext)
@end

@interface _MKURLParser : NSObject
@end
PLACEHOLDER(_MKURLParser)
@end
