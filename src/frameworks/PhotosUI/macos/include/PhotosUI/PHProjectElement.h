/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import <AppKit/AppKit.h>
#import <CoreLocation/CLLocation.h>
#import <MapKit/MKAnnotation.h>
#import <MapKit/MKTypes.h>

NS_ASSUME_NONNULL_BEGIN

@class PHCloudIdentifier, PHProjectRegionOfInterest;

API_AVAILABLE(macos(10.13))
@interface PHProjectElement : NSObject <NSSecureCoding>
@property (nonatomic, readonly) double weight;
@property (nonatomic, readonly) CGRect placement;
- (instancetype)init NS_UNAVAILABLE;
@end

API_AVAILABLE(macos(10.13))
@interface PHProjectAssetElement : PHProjectElement <NSSecureCoding>
@property (nonatomic, readonly, copy) PHCloudIdentifier *cloudAssetIdentifier;
@property (nonatomic, readonly, copy) NSString *annotation;
@property (nonatomic, readonly) CGRect cropRect;
@property (nonatomic, readonly, copy) NSArray<PHProjectRegionOfInterest *> *regionsOfInterest;
@property (nonatomic, readonly) BOOL horizontallyFlipped API_AVAILABLE(macos(10.14));
@property (nonatomic, readonly) BOOL verticallyFlipped API_AVAILABLE(macos(10.14));
@end

typedef NS_ENUM(NSInteger, PHProjectTextElementType) {
    PHProjectTextElementTypeBody = 0,
    PHProjectTextElementTypeTitle,
    PHProjectTextElementTypeSubtitle,
} API_AVAILABLE(macos(10.13));

API_AVAILABLE(macos(10.13))
@interface PHProjectTextElement : PHProjectElement <NSSecureCoding>
@property (nonatomic, readonly, copy) NSString *text;
@property (nonatomic, readonly, copy, nullable) NSAttributedString *attributedText;
@property (nonatomic, readonly) PHProjectTextElementType textElementType;
@end

API_AVAILABLE(macos(10.13))
@interface PHProjectJournalEntryElement : PHProjectElement <NSSecureCoding>
@property (nonatomic, readonly) NSDate *date;
@property (nonatomic, readonly, nullable) PHProjectAssetElement *assetElement;
@property (nonatomic, readonly, nullable) PHProjectTextElement *textElement;
@end

API_AVAILABLE(macos(10.14))
@interface PHProjectMapElement : PHProjectElement <NSSecureCoding>
@property (nonatomic, readonly) MKMapType mapType;
@property (nonatomic, readonly) CLLocationCoordinate2D centerCoordinate;
@property (nonatomic, readonly) CLLocationDirection heading;
@property (nonatomic, readonly) CGFloat pitch;
@property (nonatomic, readonly) CLLocationDistance altitude;
@property (nonatomic, readonly, copy) NSArray<id<MKAnnotation>> *annotations;
@end

typedef NSString *PHProjectRegionOfInterestIdentifier NS_EXTENSIBLE_STRING_ENUM;

API_AVAILABLE(macos(10.13))
@interface PHProjectRegionOfInterest : NSObject <NSSecureCoding>
@property (nonatomic, readonly) CGRect rect;
@property (nonatomic, readonly) double weight;
@property (nonatomic, readonly) double quality API_AVAILABLE(macos(10.14));
@property (nonatomic, readonly) PHProjectRegionOfInterestIdentifier identifier;
- (instancetype)init NS_UNAVAILABLE;
@end

NS_ASSUME_NONNULL_END
