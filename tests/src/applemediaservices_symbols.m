// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// Classes and constants of AppleMediaServices that Mac apps import.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static const char image[] = "/AppleMediaServices.framework/Versions/A/AppleMediaServices";
static int failures;

#define CHECK(ok, ...) \
	do { \
		if (!(ok)) { \
			failures++; \
			printf("FAIL " __VA_ARGS__); \
			printf("\n"); \
		} \
	} while (0)

@interface NSObject (StubProbe)
+ (id)darlingStubClassProbe:(id)first second:(id)second;
- (id)darlingStubInstanceProbe:(id)first second:(id)second;
@end

static const struct { const char *name, *superclass; BOOL coding, copying; } classes[] = {
	{ "AMSTask", "NSObject", 0, 0 },
	{ "AMSURLProtocolHandler", "NSObject", 0, 0 },
	{ "AMSAcknowledgePrivacyTask", "AMSTask", 0, 0 },
	{ "AMSAuthenticateOptions", "NSObject", 1, 1 },
	{ "AMSAuthenticateRequest", "NSObject", 1, 0 },
	{ "AMSAuthorizeMachineTask", "AMSTask", 0, 0 },
	{ "AMSBagKeySet", "NSObject", 1, 1 },
	{ "AMSDefaults", "NSObject", 0, 0 },
	{ "AMSDevice", "NSObject", 0, 0 },
	{ "AMSDialogAction", "NSObject", 1, 1 },
	{ "AMSDialogRequest", "NSObject", 1, 1 },
	{ "AMSEngagement", "NSObject", 0, 0 },
	{ "AMSEngagementMessageEvent", "NSObject", 0, 0 },
	{ "AMSEngagementMessageEventServiceResponse", "NSObject", 0, 0 },
	{ "AMSEngagementMessageRequest", "NSObject", 0, 0 },
	{ "AMSEphemeralDefaults", "NSObject", 0, 0 },
	{ "AMSFamilyMember", "NSObject", 0, 0 },
	{ "AMSFraudReportOptions", "NSObject", 1, 0 },
	{ "AMSFraudReportTask", "AMSTask", 0, 0 },
	{ "AMSLogConfig", "NSObject", 0, 1 },
	{ "AMSLookup", "AMSTask", 0, 0 },
	{ "AMSMediaProtocolHandler", "AMSURLProtocolHandler", 0, 0 },
	{ "AMSMediaRequestEncoder", "NSObject", 0, 0 },
	{ "AMSMediaTask", "AMSTask", 0, 0 },
	{ "AMSMediaTokenService", "NSObject", 0, 0 },
	{ "AMSMescal", "NSObject", 0, 0 },
	{ "AMSMetrics", "NSObject", 0, 0 },
	{ "AMSMetricsEvent", "NSObject", 1, 1 },
	{ "AMSMetricsIdentifierStore", "NSObject", 0, 0 },
	{ "AMSMutableBagKeySet", "AMSBagKeySet", 1, 1 },
	{ "AMSMutableLogConfig", "AMSLogConfig", 0, 1 },
	{ "AMSNetworkConstraints", "NSObject", 0, 0 },
	{ "AMSProcessInfo", "NSObject", 1, 1 },
	{ "AMSPromise", "NSObject", 0, 0 },
	{ "AMSPromiseResult", "NSObject", 0, 0 },
	{ "AMSRestrictions", "NSObject", 0, 0 },
	{ "AMSSharedStoreReview", "NSObject", 0, 0 },
	{ "AMSURLParser", "NSObject", 0, 0 },
	{ "AMSURLRequestEncoder", "NSObject", 0, 0 },
	{ "AMSURLResult", "NSObject", 0, 0 },
	{ "AMSURLSession", "NSObject", 0, 0 },
	{ "AMSUserAgent", "NSObject", 0, 0 },
	{ "AMSUserNotification", "NSObject", 0, 0 },
	{ "AMSUserNotificationAuthorizationTask", "AMSTask", 0, 0 },
	{ "AMSMutablePromise", "AMSPromise", 0, 0 },
};

static const struct { const char *name, *value; } constants[] = {
	{ "AMSAccountCookiesChangedNotificationName", "com.apple.AppleMediaServices.cookieschanged" },
	{ "AMSAccountFlagPersonalization", "personalization" },
	{ "AMSAccountFlagUnderThirteen", "underThirteen" },
	{ "AMSAccountMediaTypeAppStore", "com.apple.AppleMediaServices.accountmediatype.appstore" },
	{ "AMSAccountMediaTypeAppStoreSandbox", "com.apple.AppleMediaServices.accountmediatype.appstore.sandbox" },
	{ "AMSAccountMediaTypeBooks", "com.apple.AppleMediaServices.accountmediatype.books" },
	{ "AMSAccountMediaTypePodcasts", "com.apple.AppleMediaServices.accountmediatype.itunes" },
	{ "AMSBagChangedNotification", "AMSBagChangedNotification" },
	{ "AMSBagInvalidatedNotification", "AMSBagInvalidatedNotification" },
	{ "AMSErrorUserInfoKeyStatusCode", "AMSStatusCode" },
	{ "AMSFamilyContentDeletionNotification", "com.apple.StoreServices.SSVFamilyContentDeletionNotification" },
	{ "AMSLookupKeyProfileLockup", "lockup" },
	{ "AMSLookupKeyProfileProduct", "product" },
	{ "AMSLookupKeyProfileURL", "url" },
	{ "AMSLookupPropertyIsAuthenticated", "isAuthenticated" },
	{ "AMSLookupPropertyItemIdentifier", "id" },
	{ "AMSLookupPropertyResults", "results" },
	{ "AMSLookupPropertyStatus", "status" },
};

static BOOL inFramework(const void *address)
{
	Dl_info info = { 0 };
	const char *found = dladdr(address, &info) && info.dli_fname ? strstr(info.dli_fname, image) : NULL;
	return found != NULL && strcmp(found, image) == 0;
}

static void checkClass(void *handle, const char *name, const char *superclass, BOOL coding, BOOL copying)
{
	Class cls = objc_getClass(name);
	CHECK(cls != Nil, "%s: no such class", name);
	if (cls == Nil)
		return;
#if __OBJC2__
	NSString *symbol = [NSString stringWithFormat:@"OBJC_CLASS_$_%s", name];
	CHECK(dlsym(handle, [symbol UTF8String]) == (void *)cls, "%s: not exported", name);
#endif
	CHECK(inFramework(cls), "%s: in another image", name);
	CHECK(strcmp(class_getName(class_getSuperclass(cls)), superclass) == 0, "%s: superclass %s", name, class_getName(class_getSuperclass(cls)));
	CHECK([cls conformsToProtocol:@protocol(NSSecureCoding)] == coding, "%s: NSSecureCoding is not %d", name, coding);
	CHECK([cls conformsToProtocol:@protocol(NSCopying)] == copying, "%s: NSCopying is not %d", name, copying);

	id object = [[cls alloc] init];
	CHECK(object != nil, "%s: init returned nil", name);
	if (coding) {
		CHECK([cls supportsSecureCoding], "%s: supportsSecureCoding is NO", name);
		CHECK([[cls alloc] initWithCoder:nil] == nil, "%s: decoded an object from nothing", name);
	}
	if (copying) {
		id copy = [object copy];
		CHECK([copy isKindOfClass:cls], "%s: copy failed", name);
		[copy release];
	}
	// A placeholder answers messages that it doesn't implement with nil.
	CHECK(![object respondsToSelector:@selector(darlingStubInstanceProbe:second:)], "%s: responds to everything", name);
	@try {
		CHECK([cls darlingStubClassProbe:@"a" second:@"b"] == nil, "%s: class message not nil", name);
		CHECK([object darlingStubInstanceProbe:@"a" second:@"b"] == nil, "%s: message not nil", name);
	} @catch (NSException *exception) {
		CHECK(NO, "%s: raised %s", name, [[exception name] UTF8String]);
	}
	[object release];
}

static void checkConstant(void *handle, const char *name, const char *value)
{
	NSString *const *address = dlsym(handle, name);
	CHECK(address != NULL, "%s: no such constant", name);
	if (address == NULL)
		return;
	CHECK(inFramework(address), "%s: in another image", name);
	CHECK([*address isEqual:[NSString stringWithUTF8String:value]], "%s has length %lu", name, (unsigned long)[*address length]);
}

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	void *handle = dlopen("/System/Library/PrivateFrameworks/AppleMediaServices.framework/Versions/A/AppleMediaServices", RTLD_NOW);
	CHECK(handle != NULL, "dlopen: %s", dlerror());
	if (handle != NULL) {
		for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++)
			checkClass(handle, classes[i].name, classes[i].superclass, classes[i].coding, classes[i].copying);
		for (size_t i = 0; i < sizeof(constants) / sizeof(constants[0]); i++)
			checkConstant(handle, constants[i].name, constants[i].value);
	}
	if (failures == 0)
		printf("PASS\n");
	[pool release];
	return failures != 0;
}
