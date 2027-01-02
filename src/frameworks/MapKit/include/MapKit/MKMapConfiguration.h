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

#ifndef _MKMapConfiguration_H_
#define _MKMapConfiguration_H_

#import <Foundation/Foundation.h>

@class MKMapConfiguration;

typedef NS_ENUM(NSInteger, MKMapElevationStyle) {
    MKMapElevationStyleFlat = 0,
    MKMapElevationStyleRealistic,
} NS_SWIFT_NAME(MKMapConfiguration.ElevationStyle);

NS_ASSUME_NONNULL_BEGIN

@interface MKMapConfiguration : NSObject <NSSecureCoding, NSCopying>
{
@private
    MKMapElevationStyle _elevationStyle;
}

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@property (nonatomic) MKMapElevationStyle elevationStyle;

@end

NS_ASSUME_NONNULL_END

#endif
