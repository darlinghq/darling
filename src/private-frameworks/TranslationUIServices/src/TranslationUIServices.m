/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <TranslationUIServices/TranslationUIServices.h>
#import <darling-stub-forwarding.h>

#if __has_feature(objc_arc)
#error "TranslationUIServices.m must be compiled with MRC (-fno-objc-arc)"
#endif

#define LTUI_EXPORT __attribute__((visibility("default")))

LTUI_EXPORT NSString *const LTUIErrorDomain = @"TranslationUIServicesErrorDomain";
LTUI_EXPORT NSString *const kLTUICPLIntervalIDParameterKey = @"CPLIntervalID";
LTUI_EXPORT NSString *const kLTUIConsentDisplayOnlyParameterKey = @"ConsentDisplayOnly";
LTUI_EXPORT NSString *const kLTUIIgnoredAttributesParameterKey = @"IgnoredAttributes";
LTUI_EXPORT NSString *const kLTUIReplacementAvailableParameterKey = @"ReplacementAvailable";
LTUI_EXPORT NSString *const kLTUISkipFirstUseParameterKey = @"SkipFirstUse";
LTUI_EXPORT NSString *const kLTUISourceLocaleParameterKey = @"SourceLocale";
LTUI_EXPORT NSString *const kLTUISourceMetaParameterKey = @"SourceMeta";
LTUI_EXPORT NSString *const kLTUITargetLocaleParameterKey = @"TargetLocale";
LTUI_EXPORT NSString *const kLTUIViewServiceProtocol = @"com.apple.private.translation-ui";

LTUI_EXPORT
@implementation LTUIExtensionVendorViewController

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return DarlingStubMethodSignature(selector);
}

+ (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return DarlingStubMethodSignature(selector);
}

- (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

@end

LTUI_EXPORT
@implementation LTUISourceMeta

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return DarlingStubMethodSignature(selector);
}

+ (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return DarlingStubMethodSignature(selector);
}

- (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

@end

LTUI_EXPORT
@implementation LTUITranslationViewController

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return DarlingStubMethodSignature(selector);
}

+ (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return DarlingStubMethodSignature(selector);
}

- (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

@end
