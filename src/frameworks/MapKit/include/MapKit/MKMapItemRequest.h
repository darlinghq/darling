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

#import <Foundation/Foundation.h>
#import <MapKit/MKMapItem.h>
#import <MapKit/MKMapItemIdentifier.h>

NS_ASSUME_NONNULL_BEGIN

@interface MKMapItemRequest : NSObject
{
@private
    MKMapItemIdentifier *_mapItemIdentifier;
    id _place;
    MKMapItem *_mapItem;
    BOOL _cancelled;
    BOOL _loading;
}

- (instancetype)initWithMapItemIdentifier:(MKMapItemIdentifier *)identifier;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

- (void)getMapItemWithCompletionHandler:(void (^)(MKMapItem *_Nullable mapItem, NSError *_Nullable error))completionHandler;
- (void)cancel;

@property (nonatomic, readonly, nullable) MKMapItemIdentifier *mapItemIdentifier;
@property (nonatomic, readonly, getter=isCancelled) BOOL cancelled;
@property (nonatomic, readonly, getter=isLoading) BOOL loading;

@end

NS_ASSUME_NONNULL_END
