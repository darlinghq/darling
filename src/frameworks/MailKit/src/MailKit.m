/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MailKit/MailKit.h>
#import <darling-stub-completion.h>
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
MAILKIT_FWD_CLASS(MEComposeExtensionValidationError)
MAILKIT_FWD_CLASS(MEContentRuleListManager)
MAILKIT_FWD_CLASS(MEDecodeContext)
MAILKIT_FWD_CLASS(MEDecodedMessage)
MAILKIT_FWD_CLASS(MEDecodedMessageBanner)
MAILKIT_FWD_CLASS(MEEncodedOutgoingMessage)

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

MAILKIT_EXPORT @implementation MEExtensionManager
MAILKIT_FWD_METHODS
+ (void)reloadContentBlockerWithIdentifier:(NSString *)identifier completionHandler:(void (^)(NSError *))completionHandler {
	(void)identifier;
	MailKitReportUnsupported(completionHandler);
}
+ (void)reloadVisibleMessagesWithCompletionHandler:(void (^)(NSError *))completionHandler {
	MailKitReportUnsupported(completionHandler);
}
@end
MAILKIT_FWD_CLASS(MEMailComposeToolbarItemInfo)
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
static char kMEMessageStateKey;
static char kMEMessageEncryptionStateKey;
static char kMEMessageSignatureStateKey;
static char kMEMessageSubjectKey;
static char kMEMessageRecipientsKey;
static char kMEMessageFromKey;
static char kMEMessageDateSentKey;
static char kMEMessageDateReceivedKey;
static char kMEMessageHeadersKey;
static char kMEMessageRawDataKey;
static char kMEMessageSenderMetadataKey;
static char kMEContextIDKey;
static char kMEContextActionKey;
static char kMEContextOriginalMessageKey;
static char kMEContextShouldSignKey;
static char kMEContextIsSignedKey;
static char kMEContextShouldEncryptKey;
static char kMEContextIsEncryptedKey;
static char kMESessionIDKey;
static char kMESessionComposeContextKey;
static char kMESessionMailMessageKey;
static char kMEHelperComposeSessionKey;
static char kMEHelperExtensionsControllerKey;
static char kMESecureExtensionsControllerKey;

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

// GUESS: the recipients are To, Cc and Bcc, not Reply-To.
- (NSArray<MEEmailAddress *> *)allRecipients
{
	return [[[self to] arrayByAddingObjectsFromArray:[self cc]] arrayByAddingObjectsFromArray:[self bcc]];
}

- (NSArray<MEEmailAddress *> *)replyTo
{
	NSArray *a = objc_getAssociatedObject(self, &kMERecipientsReplyToKey);
	return a != nil ? a : [NSArray array];
}
@end

MAILKIT_EXPORT @implementation MEAppExtensionsController
MAILKIT_FWD_METHODS
+ (instancetype)sharedInstance
{
	return DarlingStubSharedObject(self);
}

- (id)registerMailAppExtensionsObserver:(id)observer capabilities:(NSUInteger)capabilities includeDisabled:(BOOL)includeDisabled completion:(id)completion
{
	(void)observer;
	(void)capabilities;
	(void)includeDisabled;
	DARLING_NOT_IMPLEMENTED();
	DarlingStubFailCompletion(completion);
	return nil;
}

- (BOOL)hasSecurityExtensionsEnabled
{
	return NO;
}
@end

static NSDictionary<NSString *, NSArray<NSString *> *> *MailKitCopyHeaders(NSDictionary *headers)
{
	if (![headers isKindOfClass:[NSDictionary class]]) return nil;
	NSMutableDictionary *out = [NSMutableDictionary dictionaryWithCapacity:[headers count]];
	for (id key in headers) {
		if (![key isKindOfClass:[NSString class]]) continue;
		id val = [headers objectForKey:key];
		if (![val isKindOfClass:[NSArray class]]) continue;
		NSMutableArray *vals = [NSMutableArray arrayWithCapacity:[val count]];
		for (id item in (NSArray *)val) {
			if ([item isKindOfClass:[NSString class]]) [vals addObject:[[item copy] autorelease]];
		}
		[out setObject:[[vals copy] autorelease] forKey:[[key copy] autorelease]];
	}
	return [[out copy] autorelease];
}

MAILKIT_EXPORT @implementation MEMessage
MAILKIT_FWD_METHODS
- (instancetype)initWithState:(NSInteger)state
              encryptionState:(NSInteger)encryptionState
               signatureState:(NSInteger)signatureState
                      subject:(NSString *)subject
                   recipients:(MEMessageRecipients *)recipients
                         from:(id)from
                     dataSent:(NSDate *)dateSent
                 dateReceived:(NSDate *)dateReceived
                      headers:(NSDictionary<NSString *, NSArray<NSString *> *> *)headers
                      rawData:(NSData *)rawData
               senderMetadata:(MEMessageSenderMetadata *)senderMetadata
{
	self = [super init];
	if (self == nil) return nil;
	objc_setAssociatedObject(self, &kMEMessageStateKey, [NSNumber numberWithInteger:state], OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMEMessageEncryptionStateKey, [NSNumber numberWithInteger:encryptionState], OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMEMessageSignatureStateKey, [NSNumber numberWithInteger:signatureState], OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMEMessageSubjectKey, [subject isKindOfClass:[NSString class]] ? subject : nil, OBJC_ASSOCIATION_COPY);
	objc_setAssociatedObject(self, &kMEMessageRecipientsKey, [recipients isKindOfClass:[MEMessageRecipients class]] ? recipients : nil, OBJC_ASSOCIATION_RETAIN);
	MEEmailAddress *fromAddr = nil;
	if ([from isKindOfClass:[MEEmailAddress class]]) {
		fromAddr = from;
	} else if ([from isKindOfClass:[NSString class]]) {
		fromAddr = [[[MEEmailAddress alloc] initWithRawString:(NSString *)from] autorelease];
	}
	objc_setAssociatedObject(self, &kMEMessageFromKey, fromAddr, OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMEMessageDateSentKey, [dateSent isKindOfClass:[NSDate class]] ? dateSent : nil, OBJC_ASSOCIATION_COPY);
	objc_setAssociatedObject(self, &kMEMessageDateReceivedKey, [dateReceived isKindOfClass:[NSDate class]] ? dateReceived : nil, OBJC_ASSOCIATION_COPY);
	objc_setAssociatedObject(self, &kMEMessageHeadersKey, MailKitCopyHeaders(headers), OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMEMessageRawDataKey, [rawData isKindOfClass:[NSData class]] ? rawData : nil, OBJC_ASSOCIATION_COPY);
	objc_setAssociatedObject(self, &kMEMessageSenderMetadataKey, senderMetadata, OBJC_ASSOCIATION_RETAIN);
	return self;
}

- (NSInteger)state { return [objc_getAssociatedObject(self, &kMEMessageStateKey) integerValue]; }
- (NSInteger)encryptionState { return [objc_getAssociatedObject(self, &kMEMessageEncryptionStateKey) integerValue]; }
- (NSInteger)signatureState { return [objc_getAssociatedObject(self, &kMEMessageSignatureStateKey) integerValue]; }
- (NSString *)subject { return objc_getAssociatedObject(self, &kMEMessageSubjectKey); }
- (MEMessageRecipients *)recipients { return objc_getAssociatedObject(self, &kMEMessageRecipientsKey); }
- (MEEmailAddress *)fromAddress { return objc_getAssociatedObject(self, &kMEMessageFromKey); }
- (NSArray<MEEmailAddress *> *)toAddresses { MEMessageRecipients *r = [self recipients]; return r ? [r to] : [NSArray array]; }
- (NSArray<MEEmailAddress *> *)ccAddresses { MEMessageRecipients *r = [self recipients]; return r ? [r cc] : [NSArray array]; }
- (NSArray<MEEmailAddress *> *)bccAddresses { MEMessageRecipients *r = [self recipients]; return r ? [r bcc] : [NSArray array]; }
- (NSArray<MEEmailAddress *> *)replyToAddresses { MEMessageRecipients *r = [self recipients]; return r ? [r replyTo] : [NSArray array]; }

- (NSArray<MEEmailAddress *> *)allRecipientAddresses
{
	NSArray *to = [self toAddresses], *cc = [self ccAddresses], *bcc = [self bccAddresses];
	NSMutableArray *all = [NSMutableArray arrayWithCapacity:[to count] + [cc count] + [bcc count]];
	[all addObjectsFromArray:to];
	[all addObjectsFromArray:cc];
	[all addObjectsFromArray:bcc];
	return [[all copy] autorelease];
}

- (NSDate *)dateSent { return objc_getAssociatedObject(self, &kMEMessageDateSentKey); }
- (NSDate *)dateReceived { return objc_getAssociatedObject(self, &kMEMessageDateReceivedKey); }
- (NSDictionary<NSString *, NSArray<NSString *> *> *)headers { return objc_getAssociatedObject(self, &kMEMessageHeadersKey); }
- (NSData *)rawData { return objc_getAssociatedObject(self, &kMEMessageRawDataKey); }
- (MEMessageSenderMetadata *)senderMetadata { return objc_getAssociatedObject(self, &kMEMessageSenderMetadataKey); }
@end

MAILKIT_EXPORT @implementation MEComposeContext
MAILKIT_FWD_METHODS
- (instancetype)initWithAction:(NSInteger)action
               originalMessage:(MEMessage *)originalMessage
                    shouldSign:(BOOL)shouldSign
                      isSigned:(BOOL)isSigned
                 shouldEncrypt:(BOOL)shouldEncrypt
                   isEncrypted:(BOOL)isEncrypted
{
	self = [super init];
	if (self == nil) return nil;
	objc_setAssociatedObject(self, &kMEContextIDKey, [NSUUID UUID], OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMEContextActionKey, [NSNumber numberWithInteger:action], OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMEContextOriginalMessageKey, originalMessage, OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMEContextShouldSignKey, [NSNumber numberWithBool:shouldSign], OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMEContextIsSignedKey, [NSNumber numberWithBool:isSigned], OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMEContextShouldEncryptKey, [NSNumber numberWithBool:shouldEncrypt], OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMEContextIsEncryptedKey, [NSNumber numberWithBool:isEncrypted], OBJC_ASSOCIATION_RETAIN);
	return self;
}

- (NSUUID *)contextID
{
	NSUUID *cid = objc_getAssociatedObject(self, &kMEContextIDKey);
	if (cid != nil) return cid;
	@synchronized (self) {
		cid = objc_getAssociatedObject(self, &kMEContextIDKey);
		if (cid == nil) {
			cid = [NSUUID UUID];
			objc_setAssociatedObject(self, &kMEContextIDKey, cid, OBJC_ASSOCIATION_RETAIN);
		}
		return cid;
	}
}

- (NSInteger)action { return [objc_getAssociatedObject(self, &kMEContextActionKey) integerValue]; }
- (MEMessage *)originalMessage { return objc_getAssociatedObject(self, &kMEContextOriginalMessageKey); }
- (BOOL)shouldSign { return [objc_getAssociatedObject(self, &kMEContextShouldSignKey) boolValue]; }
- (BOOL)isSigned { return [objc_getAssociatedObject(self, &kMEContextIsSignedKey) boolValue]; }
- (BOOL)shouldEncrypt { return [objc_getAssociatedObject(self, &kMEContextShouldEncryptKey) boolValue]; }
- (BOOL)isEncrypted { return [objc_getAssociatedObject(self, &kMEContextIsEncryptedKey) boolValue]; }
@end

MAILKIT_EXPORT @implementation MEComposeSession
MAILKIT_FWD_METHODS
- (instancetype)initWithSessionID:(NSUUID *)sessionID
                   composeContext:(MEComposeContext *)composeContext
                      mailMessage:(MEMessage *)mailMessage
{
	self = [super init];
	if (self == nil) return nil;
	objc_setAssociatedObject(self, &kMESessionIDKey, [sessionID isKindOfClass:[NSUUID class]] ? sessionID : nil, OBJC_ASSOCIATION_COPY);
	objc_setAssociatedObject(self, &kMESessionComposeContextKey, composeContext, OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMESessionMailMessageKey, mailMessage, OBJC_ASSOCIATION_RETAIN);
	return self;
}

- (NSUUID *)sessionID { return objc_getAssociatedObject(self, &kMESessionIDKey); }
- (MEComposeContext *)composeContext { return objc_getAssociatedObject(self, &kMESessionComposeContextKey); }
- (MEMessage *)mailMessage { return objc_getAssociatedObject(self, &kMESessionMailMessageKey); }
@end

MAILKIT_EXPORT @implementation MEComposeExtensionsHelper
MAILKIT_FWD_METHODS
- (instancetype)initWithComposeSession:(MEComposeSession *)composeSession
                  extensionsController:(MEAppExtensionsController *)extensionsController
                          iconReloader:(id)iconReloader
{
	(void)iconReloader;
	self = [super init];
	if (self == nil) return nil;
	objc_setAssociatedObject(self, &kMEHelperComposeSessionKey, composeSession, OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kMEHelperExtensionsControllerKey, extensionsController, OBJC_ASSOCIATION_RETAIN);
	return self;
}

- (MEComposeSession *)composeSession { return objc_getAssociatedObject(self, &kMEHelperComposeSessionKey); }
- (MEAppExtensionsController *)extensionsController { return objc_getAssociatedObject(self, &kMEHelperExtensionsControllerKey); }
@end

MAILKIT_EXPORT @implementation MESecureMessageCompositionHandler
MAILKIT_FWD_METHODS
- (instancetype)initWithSMIMEImplementation:(id)smimeImplementation
                       extensionsController:(MEAppExtensionsController *)extensionsController
{
	(void)smimeImplementation;
	self = [super init];
	if (self == nil) return nil;
	objc_setAssociatedObject(self, &kMESecureExtensionsControllerKey, extensionsController, OBJC_ASSOCIATION_RETAIN);
	return self;
}

- (MEAppExtensionsController *)extensionsController { return objc_getAssociatedObject(self, &kMESecureExtensionsControllerKey); }
@end

#undef MAILKIT_FWD_METHODS
