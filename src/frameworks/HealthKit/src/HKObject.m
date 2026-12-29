// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import "HKInternal.h"

@implementation HKObject

+ (BOOL)supportsSecureCoding {
	return YES;
}

- (instancetype)initWithMetadata:(NSDictionary<NSString *, id> *)metadata {
	if ((self = [super init])) {
		_UUID = [NSUUID UUID];
		_metadata = [metadata copy];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder {
	if ((self = [super init])) {
		_UUID = [coder decodeObjectOfClass:[NSUUID class] forKey:@"UUID"];
		NSSet *classes = [NSSet setWithObjects:[NSDictionary class], [NSString class], [NSNumber class], [NSDate class], nil];
		_metadata = [coder decodeObjectOfClasses:classes forKey:@"metadata"];
		if (![_UUID isKindOfClass:[NSUUID class]] || (_metadata && ![_metadata isKindOfClass:[NSDictionary class]]))
			return nil;
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder {
	[coder encodeObject:self.UUID forKey:@"UUID"];
	[coder encodeObject:self.metadata forKey:@"metadata"];
}

- (NSString *)validationFailure {
	for (id key in self.metadata) {
		id value = self.metadata[key];
		if (![key isKindOfClass:[NSString class]]
			|| !([value isKindOfClass:[NSString class]] || [value isKindOfClass:[NSNumber class]]
				|| [value isKindOfClass:[NSDate class]]))
			return [NSString stringWithFormat:@"the metadata for %@ is not a string, a number or a date", key];
	}
	return nil;
}

- (instancetype)validated {
	NSString *failure = [self validationFailure];
	// QUIRK: not NSInvalidArgumentException. Evidence: crash reports of applications, for example
	// https://github.com/29ki/29k/issues/6878, compared on macOS 26.7.3 (tier 2). Test: tests/src/healthkit.m.
	if (failure)
		[NSException raise:@"_HKObjectValidationFailureException" format:@"%@: %@", [self class], failure];
	return self;
}

- (BOOL)isEqual:(id)object {
	return object == self || ([object isKindOfClass:[HKObject class]] && [self.UUID isEqual:[object UUID]]);
}

- (NSUInteger)hash {
	return self.UUID.hash;
}

@end
