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

#import <Vision/VNImageAestheticsScoresObservation.h>

// The keys are our own, as in VNObservation.
static NSString * const kOverallScoreKey = @"VNOverallScore";
static NSString * const kIsUtilityKey = @"VNIsUtility";

@implementation VNImageAestheticsScoresObservation

@synthesize overallScore = _overallScore;
@synthesize isUtility = _isUtility;

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder: coder])) {
        _overallScore = [coder decodeFloatForKey: kOverallScoreKey];
        _isUtility = [coder decodeBoolForKey: kIsUtilityKey];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder: coder];
    [coder encodeFloat: _overallScore forKey: kOverallScoreKey];
    [coder encodeBool: _isUtility forKey: kIsUtilityKey];
}

@end
