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
#import <MapKit/MKAnnotationView.h>
#import <MapKit/_MKTableViewController.h>
#import <MapKit/_MKUILabel.h>
#import <UIKit/UIKit.h>
#import <darling-stub-forwarding.h>

// Private MapKit names that the Maps app links, and that exist only in the Mac Catalyst framework or are UIKit views there (some are NSViews on macOS; our macOS framework lacks them). Darling has no map, place or guides service behind the classes, so
// unknown messages are logged and answered with nil. Values and behaviour as on macOS 26.7.3.
// Test: tests/src/mapkit_catalyst.m

const CGFloat _MKAttributionBadgePaddingVertical = 4;
NSString * const MKApplicationStateDidEnterBackgroundNotification = @"MKApplicationStateDidEnterBackgroundNotification";
NSString * const MKApplicationStateWillEnterForegroundNotification = @"MKApplicationStateWillEnterForegroundNotification";

// The values of the direction are not named. Measured for 0 to 299.
BOOL MKLaneDirectionIsToTheLeft(NSUInteger direction)
{
	switch (direction) {
	case 0: case 1: case 2: case 4: case 8: case 256:
		return NO;
	default:
		return YES;
	}
}

// The controls here have one size.
void MKSetControlsShouldUseMapsAppSpecificNonStandardControlSizeResolution(BOOL use) { }

// What these take and return is not known. nil is wrong for a caller that expects a structure.
#define UNKNOWN(name) id name(void) { NSLog(@"Stub called: " #name); return nil; }
UNKNOWN(ImageForArtwork)
UNKNOWN(ImageForArtworkDataSource)
UNKNOWN(MKCreateBezierPathsForLane)
UNKNOWN(MKManeuverArrowImage)

CGRect MKCGRectFittingImageWithinSize(void)
{
	NSLog(@"Stub called: MKCGRectFittingImageWithinSize");
	return CGRectZero;
}

#define PLACEHOLDER(name) \
@implementation name \
- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector { return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector); } \
- (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); } \
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector { return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector); } \
+ (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); }

@interface _MKPuckAnnotationView : MKAnnotationView
@end
PLACEHOLDER(_MKPuckAnnotationView)
@end

@interface _MKUserLocationView : _MKPuckAnnotationView
@end
PLACEHOLDER(_MKUserLocationView)
@end

// These two are for MapsUI, which subclasses them.
@interface _MKGradientView : UIView
@end
PLACEHOLDER(_MKGradientView)
@end

@interface MKUGCCallToActionViewAppearance : NSObject
@end
PLACEHOLDER(MKUGCCallToActionViewAppearance)
@end

@interface MKAppLaunchController : NSObject
@end
PLACEHOLDER(MKAppLaunchController)
@end

@interface MKApplicationStateMonitor : NSObject
@end
PLACEHOLDER(MKApplicationStateMonitor)
@end

@interface MKArtworkLabelView : _MKUILabel
@end
PLACEHOLDER(MKArtworkLabelView)
@end

@interface MKCatalystButton : UIButton
@end
PLACEHOLDER(MKCatalystButton)
@end

@interface MKCollectionBatchCell : UICollectionViewCell
@end
PLACEHOLDER(MKCollectionBatchCell)
@end

@interface MKCollectionsCarouselView : UIView
@end
PLACEHOLDER(MKCollectionsCarouselView)
@end

@interface MKExploreGuidesReusableView : UICollectionReusableView
@end
PLACEHOLDER(MKExploreGuidesReusableView)
@end

@interface MKIncidentsViewController : _MKTableViewController
@end
PLACEHOLDER(MKIncidentsViewController)
@end

@interface MKLookAroundContainerView : UIView
@end
PLACEHOLDER(MKLookAroundContainerView)
@end

@interface MKLookAroundView : UIView
@end
PLACEHOLDER(MKLookAroundView)
@end

@interface MKMapsSuggestionsPredictor : NSObject
@end
PLACEHOLDER(MKMapsSuggestionsPredictor)
@end

@interface MKPlaceCollectionCell : UICollectionViewCell
@end
PLACEHOLDER(MKPlaceCollectionCell)
@end

@interface MKPlaceCollectionImageProvider : NSObject
@end
PLACEHOLDER(MKPlaceCollectionImageProvider)
@end

@interface MKPlaceCollectionsLogicController : NSObject
@end
PLACEHOLDER(MKPlaceCollectionsLogicController)
@end

@interface MKPlaceCollectionsPublisherIconManager : NSObject
@end
PLACEHOLDER(MKPlaceCollectionsPublisherIconManager)
@end

@interface MKPlaceCollectionsSizeController : NSObject
@end
PLACEHOLDER(MKPlaceCollectionsSizeController)
@end

@interface MKPlaceCollectionViewModel : NSObject
@end
PLACEHOLDER(MKPlaceCollectionViewModel)
@end

@interface MKPlaceCompactCollectionCell : UICollectionViewCell
@end
PLACEHOLDER(MKPlaceCompactCollectionCell)
@end

@interface MKPlaceCompactCollectionSizeController : NSObject
@end
PLACEHOLDER(MKPlaceCompactCollectionSizeController)
@end

@interface MKPlaceCompactCollectionsLogicController : NSObject
@end
PLACEHOLDER(MKPlaceCompactCollectionsLogicController)
@end

@interface MKPlaceCompactCollectionViewModel : NSObject
@end
PLACEHOLDER(MKPlaceCompactCollectionViewModel)
@end

@interface MKTransitInfoPreloader : NSObject
@end
PLACEHOLDER(MKTransitInfoPreloader)
@end

@interface MKTransitItemIncidentView : UIView
@end
PLACEHOLDER(MKTransitItemIncidentView)
@end

@interface _MKURLBuilder : NSObject
@end
PLACEHOLDER(_MKURLBuilder)
@end

@interface _MKURLHandler : NSObject
@end
PLACEHOLDER(_MKURLHandler)
@end

@interface _MKUserTrackingButton : UIButton
@end
PLACEHOLDER(_MKUserTrackingButton)
@end
