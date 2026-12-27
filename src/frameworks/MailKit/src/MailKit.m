/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MailKit/MailKit.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "MailKit.m must be compiled with MRC (-fno-objc-arc)"
#endif

MAILKIT_EXPORT NSString * const MEComposeSessionErrorDomain = @"MEComposeSessionErrorDomain";
MAILKIT_EXPORT NSString * const MEContentBlockerMangerReload = @"MEContentBlockerMangerReload";
MAILKIT_EXPORT NSString * const MEMailAppExtensionsEnabledStateChanged = @"MEMailAppExtensionsEnabledStateChanged";
MAILKIT_EXPORT NSString * const MEMailExtensionCapabilitiesKey = @"MEExtensionCapabilities";
MAILKIT_EXPORT NSString * const MEMailExtensionCapabilityComposeSession = @"MEComposeSessionHandler";
MAILKIT_EXPORT NSString * const MEMailExtensionCapabilityContentBlocking = @"MEContentBlocker";
MAILKIT_EXPORT NSString * const MEMailExtensionCapabilityMessageActions = @"MEMessageActionHandler";
MAILKIT_EXPORT NSString * const MEMailExtensionCapabilityMessageSecurity = @"MEMessageSecurityHandler";
MAILKIT_EXPORT NSString * const MEMailExtensionErrorDomain = @"MEMailExtensionErrorDomain";
MAILKIT_EXPORT NSString * const MEMailExtensionErrorExtensionIdentifierKey = @"MEMailExtensionErrorExtensionIdentifierKey";
MAILKIT_EXPORT NSString * const MEMailExtensionIsErrorHandlerKey = @"MEMailExtensionIsErrorHandlerKey";
MAILKIT_EXPORT NSString * const MEMessageSecurityErrorDomain = @"MEMessageSecurityErrorDomain";
MAILKIT_EXPORT NSString * const MEVisibleMessagesReload = @"MEVisibleMessagesReload";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define MAILKIT_STUB_FN(fn) MAILKIT_EXPORT void *fn(void) { return NULL; }
MAILKIT_STUB_FN(MEMailExtensionsLog)
#undef MAILKIT_STUB_FN

static inline void MailKitForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define MAILKIT_FWD_CLASS(Cls) \
	MAILKIT_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { MailKitForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { MailKitForwardInvocation(self, inv); } \
	@end

MAILKIT_FWD_CLASS(MEAddressAnnotation)
MAILKIT_FWD_CLASS(MEAppExtensionsController)
MAILKIT_FWD_CLASS(MEComposeContext)
MAILKIT_FWD_CLASS(MEComposeExtensionValidationError)
MAILKIT_FWD_CLASS(MEComposeExtensionsHelper)
MAILKIT_FWD_CLASS(MEComposeSession)
MAILKIT_FWD_CLASS(MEContentRuleListManager)
MAILKIT_FWD_CLASS(MEDecodeContext)
MAILKIT_FWD_CLASS(MEDecodedMessage)
MAILKIT_FWD_CLASS(MEDecodedMessageBanner)
MAILKIT_FWD_CLASS(MEEmailAddress)
MAILKIT_FWD_CLASS(MEEncodedOutgoingMessage)
MAILKIT_FWD_CLASS(MEExtensionManager)

/* Darling has no Mail extensions, so neither request can be carried out. The handler is still answered,
   as its caller waits for it. The documentation names no error for these methods. */
static void MailKitReportUnsupported(void (^handler)(NSError *))
{
	if (handler == nil) {
		return;
	}
	dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		@autoreleasepool {
			handler([NSError errorWithDomain: NSCocoaErrorDomain code: NSFeatureUnsupportedError userInfo: nil]);
		}
	});
}

@implementation MEExtensionManager (CompletionHandlers)
+ (void)reloadContentBlockerWithIdentifier:(NSString *)identifier completionHandler:(void (^)(NSError *))completionHandler {
	MailKitReportUnsupported(completionHandler);
}
+ (void)reloadVisibleMessagesWithCompletionHandler:(void (^)(NSError *))completionHandler {
	MailKitReportUnsupported(completionHandler);
}
@end
MAILKIT_FWD_CLASS(MEMailComposeToolbarItemInfo)
MAILKIT_FWD_CLASS(MEMessage)
MAILKIT_FWD_CLASS(MEMessageAction)
MAILKIT_FWD_CLASS(MEMessageActionDecision)
MAILKIT_FWD_CLASS(MEMessageActionDestination)
MAILKIT_FWD_CLASS(MEMessageActionFlagChange)
MAILKIT_FWD_CLASS(MEMessageEncodingResult)
MAILKIT_FWD_CLASS(MEMessageRecipients)
MAILKIT_FWD_CLASS(MEMessageSecurityInformation)
MAILKIT_FWD_CLASS(MEMessageSenderMetadata)
MAILKIT_FWD_CLASS(MEMessageSigner)
MAILKIT_FWD_CLASS(MEOutgoingMessageEncodingStatus)
MAILKIT_FWD_CLASS(MERemoteExtension)
MAILKIT_FWD_CLASS(MESecureMessageCompositionHandler)
MAILKIT_FWD_CLASS(MEExtensionHostContext)
MAILKIT_FWD_CLASS(MEExtensionViewController)
MAILKIT_FWD_CLASS(MERemoteExtensionContext)

#undef MAILKIT_FWD_CLASS
