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

// Darling has no low-latency super resolution processor: the configuration reports it unsupported and cannot be
// created, which the documentation asks programs to check.
@interface VTLowLatencySuperResolutionScalerConfiguration : NSObject
@end

@implementation VTLowLatencySuperResolutionScalerConfiguration

+ (BOOL)isSupported
{
    return NO;
}

- (instancetype)initWithFrameWidth:(NSInteger)frameWidth frameHeight:(NSInteger)frameHeight scaleFactor:(float)scaleFactor
{
    [self release];
    return nil;
}

@end

@interface VTLowLatencySuperResolutionScalerParameters : NSObject
@end

@implementation VTLowLatencySuperResolutionScalerParameters

- (instancetype)initWithSourceFrame:(id)sourceFrame destinationFrame:(id)destinationFrame
{
    [self release];
    return nil;
}

@end
