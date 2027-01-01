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

#ifndef _MKPointAnnotation_H_
#define _MKPointAnnotation_H_

#import <MapKit/MKGeoJSONObject.h>
#import <MapKit/MKShape.h>

NS_ASSUME_NONNULL_BEGIN

@interface MKPointAnnotation : MKShape <MKGeoJSONObject>
{
@private
    CLLocationCoordinate2D _coordinate;
}

// GUESS: an annotation created with -init is at latitude 0, longitude 0.
- (instancetype)initWithCoordinate:(CLLocationCoordinate2D)coordinate API_AVAILABLE(ios(13.0), macos(10.15), tvos(13.0), watchos(6.0));
- (instancetype)initWithCoordinate:(CLLocationCoordinate2D)coordinate
                             title:(nullable NSString *)title
                          subtitle:(nullable NSString *)subtitle API_AVAILABLE(ios(13.0), macos(10.15), tvos(13.0), watchos(6.0));

@property (nonatomic, assign) CLLocationCoordinate2D coordinate;

@end

NS_ASSUME_NONNULL_END

#endif
