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

#define MAILKIT_FWD_METHODS \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { MailKitForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { MailKitForwardInvocation(self, inv); }

#define MAILKIT_FWD_CLASS(Cls) \
	MAILKIT_EXPORT @implementation Cls \
	MAILKIT_FWD_METHODS \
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

static char kMEEmailRawStringKey;
static char kMEEmailAddressStringKey;
static char kMERecipientsToKey;
static char kMERecipientsCcKey;
static char kMERecipientsBccKey;
static char kMERecipientsReplyToKey;

static BOOL MailKitIsCommentBoundary(unichar c, NSCharacterSet *ws)
{
	return c == '@' || c == '.' || c == '"' || [ws characterIsMember:c];
}

static BOOL MailKitIsForbiddenUnquoted(unichar c, NSCharacterSet *ws)
{
	return c < 0x20 || c == 0x7f || [ws characterIsMember:c] ||
	       c == '\\' || c == '(' || c == ')' || c == '<' || c == '>' ||
	       c == ',' || c == ';' || c == ':' || c == '[' || c == ']';
}

static NSString *MailKitStripComments(NSString *input, NSCharacterSet *ws, BOOL *ok)
{
	NSUInteger len = [input length], spanStart = 0, commentStart = 0;
	NSMutableString *out = nil;
	BOOL inQuote = NO, escaped = NO;
	NSInteger commentDepth = 0;

	for (NSUInteger i = 0; i < len; ++i) {
		unichar c = [input characterAtIndex:i];
		if (commentDepth > 0) {
			if (escaped) { escaped = NO; }
			else if (c == '\\') { escaped = YES; }
			else if (c == '(') { ++commentDepth; }
			else if (c == ')') {
				--commentDepth;
				if (commentDepth == 0) {
					if (commentStart > 0 && i + 1 < len &&
					    !MailKitIsCommentBoundary([input characterAtIndex:commentStart - 1], ws) &&
					    !MailKitIsCommentBoundary([input characterAtIndex:i + 1], ws)) {
						*ok = NO;
						return nil;
					}
					spanStart = i + 1;
				}
			}
		} else if (inQuote) {
			if (escaped) { escaped = NO; }
			else if (c == '\\') { escaped = YES; }
			else if (c == '"') { inQuote = NO; }
		} else if (c == '"') {
			inQuote = YES;
		} else if (c == ')') {
			*ok = NO;
			return nil;
		} else if (c == '(') {
			if (out == nil) out = [NSMutableString stringWithCapacity:len];
			if (i > spanStart) [out appendString:[input substringWithRange:NSMakeRange(spanStart, i - spanStart)]];
			commentStart = i;
			commentDepth = 1;
		}
	}
	if (inQuote || escaped || commentDepth != 0) { *ok = NO; return nil; }
	*ok = YES;
	if (out == nil) return input;
	if (len > spanStart) [out appendString:[input substringWithRange:NSMakeRange(spanStart, len - spanStart)]];
	return out;
}

static NSString *MailKitExtractAddressString(NSString *raw)
{
	if (raw == nil || ![raw isKindOfClass:[NSString class]]) return nil;
	NSCharacterSet *ws = [NSCharacterSet whitespaceAndNewlineCharacterSet];
	NSString *trimmed = [raw stringByTrimmingCharactersInSet:ws];
	NSUInteger len = [trimmed length];
	if (len == 0) return nil;

	NSUInteger angleStart = NSNotFound, angleEnd = NSNotFound;
	BOOL inQuote = NO, escaped = NO;
	NSInteger commentDepth = 0;
	for (NSUInteger i = 0; i < len; ++i) {
		unichar c = [trimmed characterAtIndex:i];
		if (commentDepth > 0) {
			if (escaped) { escaped = NO; }
			else if (c == '\\') { escaped = YES; }
			else if (c == '(') { ++commentDepth; }
			else if (c == ')') { --commentDepth; }
		} else if (inQuote) {
			if (escaped) { escaped = NO; }
			else if (c == '\\') { escaped = YES; }
			else if (c == '"') { inQuote = NO; }
		} else if (c == '"') {
			inQuote = YES;
		} else if (c == '(') {
			commentDepth = 1;
		} else if (c == ')') {
			return nil;
		} else if (c == '<') {
			if (angleStart == NSNotFound) angleStart = i;
		} else if (c == '>') {
			if (angleStart == NSNotFound) return nil;
			if (angleEnd == NSNotFound) angleEnd = i;
		}
	}
	if (inQuote || escaped || commentDepth != 0 || (angleStart != NSNotFound && angleEnd == NSNotFound)) return nil;

	NSString *cand = (angleStart != NSNotFound)
		? [trimmed substringWithRange:NSMakeRange(angleStart + 1, angleEnd - angleStart - 1)]
		: trimmed;
	BOOL ok = NO;
	cand = MailKitStripComments(cand, ws, &ok);
	if (!ok || cand == nil) return nil;
	cand = [cand stringByTrimmingCharactersInSet:ws];
	NSUInteger clen = [cand length];
	if (clen == 0) return nil;

	NSUInteger atIdx = NSNotFound;
	inQuote = NO;
	escaped = NO;
	for (NSUInteger i = 0; i < clen; ++i) {
		unichar c = [cand characterAtIndex:i];
		if (c < 0x20 || c == 0x7f) return nil;
		if (inQuote) {
			if (escaped) { escaped = NO; }
			else if (c == '\\') { escaped = YES; }
			else if (c == '"') {
				inQuote = NO;
				if (i + 1 >= clen) return nil;
				unichar next = [cand characterAtIndex:i + 1];
				if (next != '@' && next != '.') return nil;
			}
		} else if (c == '"') {
			if (atIdx != NSNotFound || (i > 0 && [cand characterAtIndex:i - 1] != '.')) return nil;
			inQuote = YES;
		} else if (c == '@') {
			if (atIdx != NSNotFound) return nil;
			atIdx = i;
		} else if (c == '.') {
			if (i == 0 || i + 1 == clen) return nil;
			unichar prev = [cand characterAtIndex:i - 1], next = [cand characterAtIndex:i + 1];
			if (prev == '.' || prev == '@' || next == '@') return nil;
		} else if (MailKitIsForbiddenUnquoted(c, ws)) {
			return nil;
		}
	}
	if (inQuote || escaped || atIdx == NSNotFound || atIdx == 0 || atIdx + 1 >= clen) return nil;
	return cand;
}

static NSArray<MEEmailAddress *> *MailKitEmailAddressesFromInput(NSArray *items)
{
	if (items == nil || ![items isKindOfClass:[NSArray class]] || [items count] == 0) {
		return [NSArray array];
	}
	NSMutableArray<MEEmailAddress *> *out = [NSMutableArray arrayWithCapacity:[items count]];
	for (id item in items) {
		if ([item isKindOfClass:[MEEmailAddress class]]) {
			[out addObject:item];
		} else if ([item isKindOfClass:[NSString class]]) {
			MEEmailAddress *addr = [[MEEmailAddress alloc] initWithRawString:(NSString *)item];
			if (addr != nil) {
				[out addObject:addr];
				[addr release];
			}
		}
	}
	return [[out copy] autorelease];
}

MAILKIT_EXPORT @implementation MEEmailAddress
MAILKIT_FWD_METHODS
- (instancetype)initWithRawString:(NSString *)rawString
{
	self = [super init];
	if (self == nil) {
		return nil;
	}
	NSString *raw = [rawString isKindOfClass:[NSString class]] ? [(NSString *)rawString copy] : [@"" copy];
	objc_setAssociatedObject(self, &kMEEmailRawStringKey, raw, OBJC_ASSOCIATION_RETAIN);
	NSString *addr = MailKitExtractAddressString(raw);
	objc_setAssociatedObject(self, &kMEEmailAddressStringKey, addr, OBJC_ASSOCIATION_COPY);
	[raw release];
	return self;
}

- (NSString *)rawString
{
	NSString *raw = objc_getAssociatedObject(self, &kMEEmailRawStringKey);
	return raw != nil ? raw : @"";
}

- (NSString *)addressString
{
	return objc_getAssociatedObject(self, &kMEEmailAddressStringKey);
}

- (id)copyWithZone:(NSZone *)zone
{
	(void)zone;
	return [self retain];
}

- (BOOL)isEqual:(id)object
{
	if (object == self) {
		return YES;
	}
	if (![object isKindOfClass:[MEEmailAddress class]]) {
		return NO;
	}
	return [[self rawString] isEqualToString:[(MEEmailAddress *)object rawString]];
}

- (NSUInteger)hash
{
	return [[self rawString] hash];
}
@end

MAILKIT_EXPORT @implementation MEMessageRecipients
MAILKIT_FWD_METHODS
- (instancetype)initWithStringsTo:(NSArray<NSString *> *)to
                               cc:(NSArray<NSString *> *)cc
                              bcc:(NSArray<NSString *> *)bcc
                          replyTo:(NSArray<NSString *> *)replyTo
{
	self = [super init];
	if (self == nil) {
		return nil;
	}
	objc_setAssociatedObject(self, &kMERecipientsToKey, MailKitEmailAddressesFromInput(to), OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMERecipientsCcKey, MailKitEmailAddressesFromInput(cc), OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMERecipientsBccKey, MailKitEmailAddressesFromInput(bcc), OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMERecipientsReplyToKey, MailKitEmailAddressesFromInput(replyTo), OBJC_ASSOCIATION_RETAIN);
	return self;
}

- (NSArray<MEEmailAddress *> *)to
{
	NSArray *a = objc_getAssociatedObject(self, &kMERecipientsToKey);
	return a != nil ? a : [NSArray array];
}

- (NSArray<MEEmailAddress *> *)cc
{
	NSArray *a = objc_getAssociatedObject(self, &kMERecipientsCcKey);
	return a != nil ? a : [NSArray array];
}

- (NSArray<MEEmailAddress *> *)bcc
{
	NSArray *a = objc_getAssociatedObject(self, &kMERecipientsBccKey);
	return a != nil ? a : [NSArray array];
}

- (NSArray<MEEmailAddress *> *)replyTo
{
	NSArray *a = objc_getAssociatedObject(self, &kMERecipientsReplyToKey);
	return a != nil ? a : [NSArray array];
}
@end

#undef MAILKIT_FWD_METHODS
