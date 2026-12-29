// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import "HKInternal.h"

static BOOL areNumbers(NSArray *numbers, NSInteger last) {
	if (![numbers isKindOfClass:[NSArray class]])
		return NO;
	for (NSNumber *number in numbers)
		if (![number isKindOfClass:[NSNumber class]] || number.integerValue < 1 || number.integerValue > last)
			return NO;
	return YES;
}

@implementation HKStateOfMind

+ (BOOL)supportsSecureCoding {
	return YES;
}

+ (instancetype)stateOfMindWithDate:(NSDate *)date
                               kind:(HKStateOfMindKind)kind
                            valence:(double)valence
                             labels:(NSArray<NSNumber *> *)labels
                       associations:(NSArray<NSNumber *> *)associations {
	return [self stateOfMindWithDate:date kind:kind valence:valence labels:labels associations:associations metadata:nil];
}

+ (instancetype)stateOfMindWithDate:(NSDate *)date
                               kind:(HKStateOfMindKind)kind
                            valence:(double)valence
                             labels:(NSArray<NSNumber *> *)labels
                       associations:(NSArray<NSNumber *> *)associations
                           metadata:(NSDictionary<NSString *, id> *)metadata {
	HKStateOfMind *state = [[self alloc] initWithType:[HKObjectType stateOfMindType]
	                                        startDate:date
	                                          endDate:date
	                                         metadata:metadata.count ? metadata : nil];
	state->_kind = kind;
	state->_valence = valence;
	state->_labels = [labels copy];
	state->_associations = [associations copy];
	return [state validated];
}

- (instancetype)initWithCoder:(NSCoder *)coder {
	if ((self = [super initWithCoder:coder])) {
		NSSet *classes = [NSSet setWithObjects:[NSArray class], [NSNumber class], nil];
		_kind = [coder decodeIntegerForKey:@"kind"];
		_valence = [coder decodeDoubleForKey:@"valence"];
		_labels = [coder decodeObjectOfClasses:classes forKey:@"labels"];
		_associations = [coder decodeObjectOfClasses:classes forKey:@"associations"];
		if ([self validationFailure])
			return nil;
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder {
	[super encodeWithCoder:coder];
	[coder encodeInteger:self.kind forKey:@"kind"];
	[coder encodeDouble:self.valence forKey:@"valence"];
	[coder encodeObject:self.labels forKey:@"labels"];
	[coder encodeObject:self.associations forKey:@"associations"];
}

// QUIRK: the range from -1 to 1 is cut into seven equal parts, one for each class. Evidence: black-box observation on
// macOS 26.7.3 (tier 2). Test: tests/src/healthkit.m.
- (HKStateOfMindValenceClassification)valenceClassification {
	return MIN((NSInteger)((self.valence + 1) * 3.5) + 1, HKStateOfMindValenceClassificationVeryPleasant);
}

- (NSString *)validationFailure {
	if (self.sampleType != [HKObjectType stateOfMindType])
		return @"the type is not the state of mind type";
	if (self.kind != HKStateOfMindKindMomentaryEmotion && self.kind != HKStateOfMindKindDailyMood)
		return @"the kind is unknown";
	if (!(self.valence >= -1 && self.valence <= 1))
		return @"the valence is not between -1 and 1";
	if (!areNumbers(self.labels, HKStateOfMindLabelSatisfied))
		return @"a label is unknown";
	if (!areNumbers(self.associations, HKStateOfMindAssociationWeather))
		return @"an association is unknown";
	return [super validationFailure];
}

@end
