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
#import <CoreMedia/CMTime.h>
#import <CoreMedia/CMTimeMapping.h>
#import <CoreMedia/CMTimeRange.h>

NS_ASSUME_NONNULL_BEGIN

@interface NSValue (NSValueAVFoundationExtensions)
+ (NSValue *)valueWithCMTime:(CMTime)time NS_SWIFT_NAME(init(time:));
@property (readonly) CMTime CMTimeValue NS_SWIFT_NAME(timeValue);
+ (NSValue *)valueWithCMTimeRange:(CMTimeRange)timeRange NS_SWIFT_NAME(init(timeRange:));
@property (readonly) CMTimeRange CMTimeRangeValue NS_SWIFT_NAME(timeRangeValue);
+ (NSValue *)valueWithCMTimeMapping:(CMTimeMapping)timeMapping NS_SWIFT_NAME(init(timeMapping:));
@property (readonly) CMTimeMapping CMTimeMappingValue NS_SWIFT_NAME(timeMappingValue);
@end

NS_ASSUME_NONNULL_END
