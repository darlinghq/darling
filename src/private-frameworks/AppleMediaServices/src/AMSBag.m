/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AppleMediaServices/AppleMediaServices.h>
#import <darling-stub-forwarding.h>

NSErrorDomain const AMSErrorDomain = @"AMSErrorDomain";

// What macOS reports when the bag could not be loaded.
static const NSInteger bagLoadFailed = 203;

const NSInteger AMSLookupMaximumBatchSize = 50;

NSString *NSStringFromBagValueType(AMSBagValueType type)
{
	switch (type) {
	case AMSBagValueTypeArray:
		return @"Array";
	case AMSBagValueTypeBool:
		return @"Bool";
	case AMSBagValueTypeDouble:
		return @"Double";
	case AMSBagValueTypeInteger:
		return @"Integer";
	case AMSBagValueTypeString:
		return @"String";
	case AMSBagValueTypeURL:
		return @"URL";
	case AMSBagValueTypeDictionary:
		return @"Dictionary";
	}
	return nil;
}

@implementation AMSBagValue

- (instancetype)initWithKey:(NSString *)key valueType:(AMSBagValueType)valueType
{
	if ((self = [super init])) {
		_key = [key copy];
		_valueType = valueType;
	}
	return self;
}

- (id)valueWithError:(NSError **)error
{
	if (error)
		*error = [NSError errorWithDomain:AMSErrorDomain code:bagLoadFailed userInfo:nil];
	return nil;
}

- (void)valueWithCompletion:(void (^)(id, BOOL, NSError *))completion
{
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
		NSError *error;
		id value = [self valueWithError:&error];
		completion(value, NO, error);
	});
}

- (AMSPromise *)valuePromise
{
	AMSMutablePromise *promise = [AMSMutablePromise new];
	[self valueWithCompletion:^(id value, BOOL flag, NSError *error) {
		[promise finishWithResult:value error:error];
	}];
	return promise;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end

@implementation AMSBag

+ (instancetype)bagForProfile:(NSString *)profile profileVersion:(NSString *)profileVersion
{
	if (profile == nil || profileVersion == nil)
		[NSException raise:NSInternalInconsistencyException format:@"Unexpected nil reference: %s", profile == nil ? "profile" : "profileVersion"];

	static NSMutableDictionary<NSArray *, AMSBag *> *bags;
	@synchronized ([AMSBag class]) {
		if (bags == nil)
			bags = [NSMutableDictionary new];
		NSArray *key = @[ [profile copy], [profileVersion copy] ];
		AMSBag *bag = bags[key];
		if (bag == nil) {
			bag = [AMSBag new];
			bag->_profile = key[0];
			bag->_profileVersion = key[1];
			bags[key] = bag;
		}
		return bag;
	}
}

- (BOOL)isExpired
{
	return YES;
}

- (AMSBagValue *)arrayForKey:(NSString *)key
{
	return [[AMSBagValue alloc] initWithKey:key valueType:AMSBagValueTypeArray];
}

- (AMSBagValue *)boolForKey:(NSString *)key
{
	return [[AMSBagValue alloc] initWithKey:key valueType:AMSBagValueTypeBool];
}

- (AMSBagValue *)doubleForKey:(NSString *)key
{
	return [[AMSBagValue alloc] initWithKey:key valueType:AMSBagValueTypeDouble];
}

- (AMSBagValue *)integerForKey:(NSString *)key
{
	return [[AMSBagValue alloc] initWithKey:key valueType:AMSBagValueTypeInteger];
}

- (AMSBagValue *)stringForKey:(NSString *)key
{
	return [[AMSBagValue alloc] initWithKey:key valueType:AMSBagValueTypeString];
}

- (AMSBagValue *)URLForKey:(NSString *)key
{
	return [[AMSBagValue alloc] initWithKey:key valueType:AMSBagValueTypeURL];
}

- (AMSBagValue *)dictionaryForKey:(NSString *)key
{
	return [[AMSBagValue alloc] initWithKey:key valueType:AMSBagValueTypeDictionary];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end
