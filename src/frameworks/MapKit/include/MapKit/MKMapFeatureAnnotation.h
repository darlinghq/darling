/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _MKMapFeatureAnnotation_H_
#define _MKMapFeatureAnnotation_H_

#import <Foundation/Foundation.h>
#import <MapKit/MKAnnotation.h>
#import <MapKit/MKIconStyle.h>
#import <MapKit/MKPointOfInterestCategory.h>

// Numbers: macOS SDK, MapKit/MKMapFeatureAnnotation.h under System/iOSSupport.
typedef NS_ENUM(NSInteger, MKMapFeatureType) {
    MKMapFeatureTypePointOfInterest = 0,
    MKMapFeatureTypeTerritory,
    MKMapFeatureTypePhysicalFeature,
};

NS_ASSUME_NONNULL_BEGIN

// Only MapKit creates these, for features selected on a map. MKMapView has
// no map data, so it never does.
@interface MKMapFeatureAnnotation : NSObject <MKAnnotation>
{
@private
    CLLocationCoordinate2D _coordinate;
    NSString *_title;
    NSString *_subtitle;
    MKMapFeatureType _featureType;
    MKIconStyle *_iconStyle;
    MKPointOfInterestCategory _pointOfInterestCategory;
}

@property (nonatomic, readonly) CLLocationCoordinate2D coordinate;
@property (nonatomic, copy, readonly, nullable) NSString *title;
@property (nonatomic, copy, readonly, nullable) NSString *subtitle;
@property (nonatomic, readonly) MKMapFeatureType featureType;
@property (nonatomic, readonly, nullable) MKIconStyle *iconStyle;
@property (nonatomic, readonly, nullable) MKPointOfInterestCategory pointOfInterestCategory;

@end

NS_ASSUME_NONNULL_END

#endif
