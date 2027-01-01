// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import "HKInternal.h"

@implementation HKSample

// Darling's unarchiver wants this in every class that has its own -initWithCoder:.
+ (BOOL)supportsSecureCoding {
	return YES;
}

- (instancetype)initWithType:(HKSampleType *)type
                   startDate:(NSDate *)startDate
                     endDate:(NSDate *)endDate
                    metadata:(NSDictionary<NSString *, id> *)metadata {
	if ((self = [super initWithMetadata:metadata])) {
		_sampleType = type;
		_startDate = [startDate copy];
		_endDate = [endDate copy];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder {
	if ((self = [super initWithCoder:coder])) {
		_sampleType = [coder decodeObjectOfClass:[HKSampleType class] forKey:@"sampleType"];
		_startDate = [coder decodeObjectOfClass:[NSDate class] forKey:@"startDate"];
		_endDate = [coder decodeObjectOfClass:[NSDate class] forKey:@"endDate"];
		if (![_sampleType isKindOfClass:[HKSampleType class]] || ![_startDate isKindOfClass:[NSDate class]]
			|| ![_endDate isKindOfClass:[NSDate class]])
			return nil;
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder {
	[super encodeWithCoder:coder];
	[coder encodeObject:self.sampleType forKey:@"sampleType"];
	[coder encodeObject:self.startDate forKey:@"startDate"];
	[coder encodeObject:self.endDate forKey:@"endDate"];
}

- (NSString *)validationFailure {
	if (![self.sampleType isKindOfClass:[HKSampleType class]])
		return @"the type is not the type of a sample";
	if (![self.startDate isKindOfClass:[NSDate class]] || ![self.endDate isKindOfClass:[NSDate class]])
		return @"a date is missing";
	NSTimeInterval duration = [self.endDate timeIntervalSinceDate:self.startDate];
	if (duration < 0)
		return @"it ends before it starts";
	if (self.sampleType.isMaximumDurationRestricted && duration > self.sampleType.maximumAllowedDuration)
		return @"it is too long";
	return [super validationFailure];
}

- (BOOL)hasUndeterminedDuration {
	return [self.endDate isEqual:[NSDate distantFuture]];
}

@end
