/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <Foundation/Foundation.h>
#import <MapKit/MKPlacemark.h>
#import <MapKit/MKPointOfInterestCategory.h>

@class MKMapItemIdentifier;

NS_ASSUME_NONNULL_BEGIN

FOUNDATION_EXPORT NSString * const MKLaunchOptionsCameraKey;
FOUNDATION_EXPORT NSString * const MKLaunchOptionsDirectionsModeKey;
FOUNDATION_EXPORT NSString * const MKLaunchOptionsMapCenterKey;
FOUNDATION_EXPORT NSString * const MKLaunchOptionsMapSpanKey;
FOUNDATION_EXPORT NSString * const MKLaunchOptionsDirectionsModeDefault;
FOUNDATION_EXPORT NSString * const MKLaunchOptionsDirectionsModeDriving;
FOUNDATION_EXPORT NSString * const MKLaunchOptionsDirectionsModeWalking;
FOUNDATION_EXPORT NSString * const MKLaunchOptionsDirectionsModeTransit;
FOUNDATION_EXPORT NSString * const MKLaunchOptionsDirectionsModeCycling;
FOUNDATION_EXPORT NSString * const MKMapItemTypeIdentifier;

@interface MKMapItem : NSObject <NSSecureCoding>
{
@private
    MKPlacemark *_placemark;
    BOOL _isCurrentLocation;
    NSString *_name;
    NSString *_phoneNumber;
    NSURL *_url;
    NSTimeZone *_timeZone;
    MKPointOfInterestCategory _pointOfInterestCategory;
}

@property (nonatomic, readonly, nullable) MKMapItemIdentifier *identifier;
@property (nonatomic, readonly) MKPlacemark *placemark;
@property (nonatomic, readonly) CLLocation *location;
@property (nonatomic, readonly) BOOL isCurrentLocation;
@property (nonatomic, copy, nullable) NSString *name;
@property (nonatomic, copy, nullable) NSString *phoneNumber;
@property (nonatomic, strong, nullable) NSURL *url;
@property (nonatomic, copy, nullable) NSTimeZone *timeZone;
@property (nonatomic, copy, nullable) MKPointOfInterestCategory pointOfInterestCategory;

+ (MKMapItem *)mapItemForCurrentLocation;
+ (BOOL)openMapsWithItems:(NSArray<MKMapItem *> *)mapItems launchOptions:(nullable NSDictionary<NSString *, id> *)launchOptions;
+ (void)openMapsWithItems:(NSArray<MKMapItem *> *)mapItems launchOptions:(nullable NSDictionary<NSString *, id> *)launchOptions completionHandler:(void (^_Nullable)(BOOL success))completion;

- (instancetype)initWithPlacemark:(MKPlacemark *)placemark;
- (BOOL)openInMapsWithLaunchOptions:(nullable NSDictionary<NSString *, id> *)launchOptions;
- (void)openInMapsWithLaunchOptions:(nullable NSDictionary<NSString *, id> *)launchOptions completionHandler:(void (^_Nullable)(BOOL success))completion;

@end

NS_ASSUME_NONNULL_END
