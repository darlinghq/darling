// CFLAGS: -fobjc-arc -framework Foundation -F/System/Library/PrivateFrameworks -framework AppleMediaServices
/* A bag whose settings can't be loaded, as on macOS 26.7.3: the bag and its values exist, and asking for a value
 * gives an error. */
#import <Foundation/Foundation.h>
#include <stdio.h>

@interface AMSBagValue : NSObject
@property (readonly) NSString *key;
@property (readonly) NSUInteger valueType;
- (BOOL)isLoaded;
- (id)valueWithError:(NSError **)error;
- (void)valueWithCompletion:(void (^)(id value, BOOL flag, NSError *error))completion;
@end

@interface AMSBag : NSObject
@property (readonly) NSString *profile;
@property (readonly) NSString *profileVersion;
@property (readonly) NSDate *expirationDate;
+ (id)bagForProfile:(NSString *)profile profileVersion:(NSString *)version;
- (BOOL)isLoaded;
- (BOOL)isExpired;
- (AMSBagValue *)arrayForKey:(NSString *)key;
- (AMSBagValue *)boolForKey:(NSString *)key;
- (AMSBagValue *)doubleForKey:(NSString *)key;
- (AMSBagValue *)integerForKey:(NSString *)key;
- (AMSBagValue *)stringForKey:(NSString *)key;
- (AMSBagValue *)URLForKey:(NSString *)key;
- (AMSBagValue *)dictionaryForKey:(NSString *)key;
@end

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

static BOOL raises(NSString *profile, NSString *version)
{
	@try {
		[AMSBag bagForProfile:profile profileVersion:version];
	} @catch (NSException *exception) {
		return [exception.name isEqual:NSInternalInconsistencyException];
	}
	return NO;
}

static BOOL value(AMSBagValue *value, NSUInteger type)
{
	return [value isKindOfClass:[AMSBagValue class]] && value.valueType == type && [value.key isEqual:@"some-key"] && !value.isLoaded;
}

int main(void)
{
	@autoreleasepool {
		AMSBag *bag = [AMSBag bagForProfile:@"darling-no-such-profile" profileVersion:@"1"];
		CHECK([bag isKindOfClass:[AMSBag class]]);
		CHECK([bag.profile isEqual:@"darling-no-such-profile"] && [bag.profileVersion isEqual:@"1"]);
		CHECK(bag != nil && bag == [AMSBag bagForProfile:@"darling-no-such-profile" profileVersion:@"1"]);
		CHECK(bag != [AMSBag bagForProfile:@"darling-no-such-profile" profileVersion:@"2"] && bag != [AMSBag bagForProfile:@"other" profileVersion:@"1"]);
		CHECK(raises(nil, @"1") && raises(@"darling-no-such-profile", nil));
		CHECK(!bag.isLoaded && bag.isExpired && bag.expirationDate == nil);

		CHECK(value([bag arrayForKey:@"some-key"], 0) && value([bag boolForKey:@"some-key"], 1) && value([bag doubleForKey:@"some-key"], 2));
		CHECK(value([bag integerForKey:@"some-key"], 3) && value([bag stringForKey:@"some-key"], 4));
		CHECK(value([bag URLForKey:@"some-key"], 5) && value([bag dictionaryForKey:@"some-key"], 6));

		NSError *error = nil;
		CHECK([[bag stringForKey:@"some-key"] valueWithError:&error] == nil && [error.domain isEqual:@"AMSErrorDomain"] && error.code == 203);

		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		__block BOOL right = NO;
		[[bag stringForKey:@"some-key"] valueWithCompletion:^(id value, BOOL flag, NSError *error) {
			right = value == nil && !flag && [error.domain isEqual:@"AMSErrorDomain"] && error.code == 203 && ![NSThread isMainThread];
			dispatch_semaphore_signal(done);
		}];
		CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 60 * NSEC_PER_SEC)) == 0 && right);
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
