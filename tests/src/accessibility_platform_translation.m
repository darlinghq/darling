/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Compile with ARC and link AppKit and Foundation.
 */

#import <AppKit/AppKit.h>
#import <dlfcn.h>
#include <stdio.h>

@protocol Translator
+ (id)sharedInstance;
- (void)setBridgeTokenDelegate:(id)delegate;
- (id)frontmostApplicationWithDisplayId:(uint32_t)display bridgeDelegateToken:(NSString *)token;
- (id)macPlatformElementFromTranslation:(id)translation;
@end

@protocol Request
- (NSDictionary *)parameters;
@end

@protocol Response
+ (id)emptyResponse;
- (void)setResultData:(id)result;
- (uint64_t)error;
- (void)setError:(uint64_t)error;
@end

@protocol PlatformElement
- (id)translation;
@end

typedef id (^BridgeCallback)(id<Request>);

@interface FixtureDelegate : NSObject
{
	id _translation;
	NSUInteger _calls;
	BOOL _requestMatches;
}
@property (strong) id translation;
@property NSUInteger calls;
@property BOOL requestMatches;
@end

@implementation FixtureDelegate
@synthesize translation = _translation, calls = _calls, requestMatches = _requestMatches;
- (BridgeCallback)accessibilityTranslationDelegateBridgeCallbackWithToken:(NSString *)token
{
	return ^id(id<Request> request) {
		self.calls++;
		self.requestMatches = [token isEqualToString:@"DarlingFixture"] &&
			[[request parameters][@"displayId"] isEqual:@37];
		id<Response> response = [(Class<Response>)NSClassFromString(@"AXPTranslatorResponse") emptyResponse];
		[response setResultData:self.translation];
		return response;
	};
}

- (NSRect)accessibilityTranslationConvertPlatformFrameToSystem:(NSRect)frame withToken:(NSString *)token
{
	return frame;
}

- (id)accessibilityTranslationRootParentWithToken:(NSString *)token
{
	return nil;
}
@end

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "FAIL: %s\n", #condition); \
		return 1; \
	} \
} while (0)

int main(void)
{
	@autoreleasepool {
		const char *path = "/System/Library/PrivateFrameworks/AccessibilityPlatformTranslation.framework/"
			"Versions/A/AccessibilityPlatformTranslation";
		if (!dlopen(path, RTLD_NOW | RTLD_LOCAL)) {
			fprintf(stderr, "%s\n", dlerror());
			return 1;
		}

		Class<Translator> translatorClass = (Class<Translator>)NSClassFromString(@"AXPTranslator");
		id<Translator> translator = [translatorClass sharedInstance];
		CHECK(translator && translator == [translatorClass sharedInstance]);

		Class<Response> responseClass = (Class<Response>)NSClassFromString(@"AXPTranslatorResponse");
		id<Response> empty = [responseClass emptyResponse];
		CHECK(empty && empty != [responseClass emptyResponse]);
		NSData *bytes = [NSKeyedArchiver archivedDataWithRootObject:empty requiringSecureCoding:YES error:NULL];
		CHECK(bytes && [NSKeyedUnarchiver unarchivedObjectOfClass:responseClass fromData:bytes error:NULL]);
		[empty setError:42];
		bytes = [NSKeyedArchiver archivedDataWithRootObject:empty requiringSecureCoding:YES error:NULL];
		CHECK(bytes);
		id<Response> decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:responseClass fromData:bytes error:NULL];
		CHECK(decoded && [decoded error] == 42);

		FixtureDelegate *delegate = [FixtureDelegate new];
		[translator setBridgeTokenDelegate:delegate];
		CHECK([translator frontmostApplicationWithDisplayId:37 bridgeDelegateToken:@"DarlingFixture"] == nil);
		CHECK(delegate.calls == 1 && delegate.requestMatches);

		delegate.translation = [NSClassFromString(@"AXPTranslationObject") new];
		id translation = [translator frontmostApplicationWithDisplayId:37 bridgeDelegateToken:@"DarlingFixture"];
		CHECK(translation && translation == delegate.translation);
		CHECK(delegate.calls == 2 && delegate.requestMatches);
		NSAccessibilityElement<PlatformElement> *element = [translator macPlatformElementFromTranslation:translation];
		CHECK([element isKindOfClass:[NSAccessibilityElement class]] && [element translation] == translation);

		__weak FixtureDelegate *weakDelegate = delegate;
		delegate = nil;
		CHECK(weakDelegate == nil);
		[translator setBridgeTokenDelegate:nil];
		puts("PASS: accessibility delegate dispatch and response");
		return 0;
	}
}
