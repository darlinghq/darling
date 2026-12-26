// CFLAGS: -fobjc-arc -framework Foundation -F/System/Library/PrivateFrameworks -framework AppleMediaServices
/* The push configuration and handler that News creates while it starts, as on macOS 26.7.3. */
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

@interface AMSPushConfiguration : NSObject
@property (weak) id delegate;
@property (strong) NSSet *enabledActionTypes;
@property (strong) NSString *engagementPushTopic;
@property (strong) NSString *userNotificationExtensionId;
- (instancetype)initWithEnabledActionTypes:(NSSet *)actionTypes;
@end

@interface AMSBag : NSObject
+ (id)bagForProfile:(NSString *)profile profileVersion:(NSString *)version;
@end

@interface AMSPushHandler : NSObject
@property (readonly) AMSPushConfiguration *configuration;
@property (readonly) AMSBag *bag;
@property (weak) id delegate;
- (instancetype)initWithConfiguration:(AMSPushConfiguration *)configuration bag:(AMSBag *)bag;
- (BOOL)shouldHandleNotification:(NSDictionary *)notification;
@end

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

int main(void)
{
	@autoreleasepool {
		AMSPushConfiguration *plain = [AMSPushConfiguration new];
		CHECK(plain != nil && plain.delegate == nil && plain.enabledActionTypes == nil && plain.engagementPushTopic == nil && plain.userNotificationExtensionId == nil);

		NSSet *types = [NSSet setWithObject:@"type"];
		AMSPushConfiguration *configuration = [[AMSPushConfiguration alloc] initWithEnabledActionTypes:types];
		configuration.engagementPushTopic = @"topic";
		configuration.userNotificationExtensionId = @"extension";
		CHECK([configuration.enabledActionTypes isEqual:types] && [configuration.engagementPushTopic isEqual:@"topic"] && [configuration.userNotificationExtensionId isEqual:@"extension"]);

		AMSBag *bag = [AMSBag bagForProfile:@"darling-no-such-profile" profileVersion:@"1"];
		AMSPushHandler *handler = [[AMSPushHandler alloc] initWithConfiguration:configuration bag:bag];
		CHECK(bag != nil && handler.configuration == configuration && handler.bag == bag && handler.delegate == nil);

		NSObject *delegate = [NSObject new], *other = [NSObject new];
		handler.delegate = delegate;
		CHECK(handler.delegate == delegate && configuration.delegate == delegate);
		configuration.delegate = other;
		CHECK(handler.delegate == other);
		@autoreleasepool {
			configuration.delegate = [NSObject new];
		}
		CHECK(configuration.delegate == nil && handler.delegate == nil);

		unsigned count;
		objc_property_t *properties = class_copyPropertyList([AMSPushConfiguration class], &count);
		BOOL atomicAndNotCopied = count == 4;
		for (unsigned i = 0; i < count; i++)
			atomicAndNotCopied = atomicAndNotCopied && strstr(property_getAttributes(properties[i]), ",N") == NULL && strstr(property_getAttributes(properties[i]), ",C") == NULL;
		free(properties);
		CHECK(atomicAndNotCopied);

		CHECK(![handler shouldHandleNotification:@{}] && ![handler shouldHandleNotification:@{ @"aps" : @{ @"alert" : @"text" } }]);
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
