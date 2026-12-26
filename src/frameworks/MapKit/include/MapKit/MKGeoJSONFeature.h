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

#ifndef _MKGeoJSONFeature_H_
#define _MKGeoJSONFeature_H_

#import <MapKit/MKGeoJSONObject.h>
#import <MapKit/MKShape.h>

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(ios(13.0), macos(10.15), tvos(13.0), watchos(6.0))
@interface MKGeoJSONFeature : NSObject <MKGeoJSONObject>
{
@private
    NSString *_identifier;
    NSData *_properties;
    NSArray<__kindof MKShape<MKGeoJSONObject> *> *_geometry;
}

@property (nonatomic, readonly, nullable) NSString *identifier;
// The "properties" member as JSON.
@property (nonatomic, readonly, nullable) NSData *properties;
@property (nonatomic, readonly) NSArray<__kindof MKShape<MKGeoJSONObject> *> *geometry;

@end

NS_ASSUME_NONNULL_END

#endif
