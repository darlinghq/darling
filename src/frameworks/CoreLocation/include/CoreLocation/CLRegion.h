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

#ifndef _CoreLocation_CLRegion_H_
#define _CoreLocation_CLRegion_H_

#import <Foundation/Foundation.h>
#import <CoreLocation/CLLocation.h>

NS_ASSUME_NONNULL_BEGIN

@interface CLRegion : NSObject <NSCopying, NSSecureCoding>
{
@private
    NSString *_identifier;
    BOOL _notifyOnEntry;
    BOOL _notifyOnExit;
}

@property(readonly, nonatomic, copy) NSString *identifier;
@property(nonatomic) BOOL notifyOnEntry;
@property(nonatomic) BOOL notifyOnExit;

// Deprecated in favour of CLCircularRegion, of which this makes an instance.
- (instancetype)initCircularRegionWithCenter:(CLLocationCoordinate2D)center
                                      radius:(CLLocationDistance)radius
                                  identifier:(NSString *)identifier;

// Deprecated too: zero for a region that is not circular.
@property(readonly, nonatomic) CLLocationCoordinate2D center;
@property(readonly, nonatomic) CLLocationDistance radius;
- (BOOL)containsCoordinate:(CLLocationCoordinate2D)coordinate;

@end

// For the subclasses.
@interface CLRegion (Darling)
- (instancetype)_initWithIdentifier:(nullable NSString *)identifier;
@end

NS_ASSUME_NONNULL_END

#endif
