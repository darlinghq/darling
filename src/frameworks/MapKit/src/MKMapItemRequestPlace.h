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

#import <MapKit/MKMapItemRequest.h>

NS_ASSUME_NONNULL_BEGIN

// For the Swift API, which makes requests from place descriptors.
@interface MKMapItemRequest ()

// The map item is the answer; without one, no place is found.
- (instancetype)initWithPlace:(id)place mapItem:(nullable MKMapItem *)mapItem;

@property (nonatomic, readonly, nullable) id _place;

@end

NS_ASSUME_NONNULL_END
