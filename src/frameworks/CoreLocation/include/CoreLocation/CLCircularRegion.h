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

#ifndef _CoreLocation_CLCircularRegion_H_
#define _CoreLocation_CLCircularRegion_H_

#import <CoreLocation/CLRegion.h>

NS_ASSUME_NONNULL_BEGIN

@interface CLCircularRegion : CLRegion
{
@private
    CLLocationCoordinate2D _center;
    CLLocationDistance _radius;
}

- (instancetype)initWithCenter:(CLLocationCoordinate2D)center
                        radius:(CLLocationDistance)radius
                    identifier:(NSString *)identifier;

@property(readonly, nonatomic) CLLocationCoordinate2D center;
@property(readonly, nonatomic) CLLocationDistance radius;

@end

NS_ASSUME_NONNULL_END

#endif
