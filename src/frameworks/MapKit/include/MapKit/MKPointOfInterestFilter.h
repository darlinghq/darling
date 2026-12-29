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

#ifndef _MKPointOfInterestFilter_H_
#define _MKPointOfInterestFilter_H_

#import <Foundation/Foundation.h>
#import <MapKit/MKPointOfInterestCategory.h>

NS_ASSUME_NONNULL_BEGIN

@interface MKPointOfInterestFilter : NSObject <NSSecureCoding, NSCopying>
{
@private
    NSSet *_categories;
    BOOL _excluding;
}

@property (class, nonatomic, readonly) MKPointOfInterestFilter *filterIncludingAllCategories NS_SWIFT_NAME(includingAll);
@property (class, nonatomic, readonly) MKPointOfInterestFilter *filterExcludingAllCategories NS_SWIFT_NAME(excludingAll);

- (instancetype)initIncludingCategories:(NSArray<MKPointOfInterestCategory> *)categories NS_SWIFT_NAME(init(including:));
- (instancetype)initExcludingCategories:(NSArray<MKPointOfInterestCategory> *)categories NS_SWIFT_NAME(init(excluding:));

- (BOOL)includesCategory:(MKPointOfInterestCategory)category NS_SWIFT_NAME(includes(_:));
- (BOOL)excludesCategory:(MKPointOfInterestCategory)category NS_SWIFT_NAME(excludes(_:));

@end

NS_ASSUME_NONNULL_END

#endif
