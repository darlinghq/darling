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

#ifndef _CoreLocation_CLPlacemark_H_
#define _CoreLocation_CLPlacemark_H_

#import <Foundation/Foundation.h>
#import <CoreLocation/CLLocation.h>
#import <CoreLocation/CLRegion.h>

@class CNPostalAddress;

NS_ASSUME_NONNULL_BEGIN

@interface CLPlacemark : NSObject <NSCopying, NSSecureCoding>
{
@private
    CLLocation *_location;
    CLRegion *_region;
    NSDictionary *_addressDictionary;
}

- (instancetype)initWithPlacemark:(CLPlacemark *)placemark;

@property(nonatomic, readonly, copy, nullable) CLLocation *location;
@property(nonatomic, readonly, copy, nullable) CLRegion *region;
@property(nonatomic, readonly, copy, nullable) NSTimeZone *timeZone;
@property(nonatomic, readonly, copy, nullable) NSDictionary *addressDictionary;
@property(nonatomic, readonly, copy, nullable) NSString *name;
@property(nonatomic, readonly, copy, nullable) NSString *thoroughfare;
@property(nonatomic, readonly, copy, nullable) NSString *subThoroughfare;
@property(nonatomic, readonly, copy, nullable) NSString *locality;
@property(nonatomic, readonly, copy, nullable) NSString *subLocality;
@property(nonatomic, readonly, copy, nullable) NSString *administrativeArea;
@property(nonatomic, readonly, copy, nullable) NSString *subAdministrativeArea;
@property(nonatomic, readonly, copy, nullable) NSString *postalCode;
@property(nonatomic, readonly, copy, nullable) NSString *ISOcountryCode;
@property(nonatomic, readonly, copy, nullable) NSString *country;
@property(nonatomic, readonly, copy, nullable) NSString *inlandWater;
@property(nonatomic, readonly, copy, nullable) NSString *ocean;
@property(nonatomic, readonly, copy, nullable) NSArray<NSString *> *areasOfInterest;

@end

@interface CLPlacemark (ContactsAdditions)
@property(nonatomic, readonly, nullable) CNPostalAddress *postalAddress;
@end

// For the other frameworks that make placemarks (MapKit, Intents).
@interface CLPlacemark (Darling)
- (instancetype)_initWithLocation:(nullable CLLocation *)location region:(nullable CLRegion *)region addressDictionary:(nullable NSDictionary *)addressDictionary;
+ (nullable NSDictionary *)_addressDictionaryWithPostalAddress:(nullable CNPostalAddress *)address;
@end

NS_ASSUME_NONNULL_END

#endif
