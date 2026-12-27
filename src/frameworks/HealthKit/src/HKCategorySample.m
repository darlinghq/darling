// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import "HKInternal.h"

@implementation HKCategorySample

+ (BOOL)supportsSecureCoding {
	return YES;
}

+ (instancetype)categorySampleWithType:(HKCategoryType *)type
                                 value:(NSInteger)value
                             startDate:(NSDate *)startDate
                               endDate:(NSDate *)endDate {
	return [self categorySampleWithType:type value:value startDate:startDate endDate:endDate metadata:nil];
}

+ (instancetype)categorySampleWithType:(HKCategoryType *)type
                                 value:(NSInteger)value
                             startDate:(NSDate *)startDate
                               endDate:(NSDate *)endDate
                              metadata:(NSDictionary<NSString *, id> *)metadata {
	HKCategorySample *sample = [[self alloc] initWithType:type startDate:startDate endDate:endDate metadata:metadata];
	sample->_value = value;
	return [sample validated];
}

- (instancetype)initWithCoder:(NSCoder *)coder {
	if ((self = [super initWithCoder:coder])) {
		_value = [coder decodeIntegerForKey:@"value"];
		if ([self validationFailure])
			return nil;
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder {
	[super encodeWithCoder:coder];
	[coder encodeInteger:self.value forKey:@"value"];
}

- (HKCategoryType *)categoryType {
	return (HKCategoryType *)self.sampleType;
}

- (NSString *)validationFailure {
	if (![self.sampleType isKindOfClass:[HKCategoryType class]])
		return @"the type is not a category type";
	struct HKCategoryLimits limits = self.categoryType.limits;
	if (self.value < limits.minimumValue || self.value > limits.maximumValue)
		return [NSString stringWithFormat:@"%ld is not a value of %@", (long)self.value, self.categoryType];
	if ([self.categoryType.identifier isEqual:HKCategoryTypeIdentifierMenstrualFlow]
		&& ![self.metadata[HKMetadataKeyMenstrualCycleStart] isKindOfClass:[NSNumber class]])
		return @"the metadata do not say whether a cycle starts";
	return [super validationFailure];
}

@end
