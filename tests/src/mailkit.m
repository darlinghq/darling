// CFLAGS: -Isrc/frameworks/MailKit/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/Frameworks -framework MailKit -framework AppKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for MailKit.framework (MRC). */

#if !defined(__LP64__)
#error "mailkit.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <MailKit/MailKit.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "mailkit.m must be compiled with MRC (-fno-objc-arc)"
#endif

// The two documented requests answer their completion handler once, with an error, and not before they return.
static int check_reload_handlers(void)
{
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	__block int failed = 0;
	__block int calls = 0;
	void (^handler)(NSError *) = ^(NSError *error) {
		++calls;
		if (![[error domain] isEqualToString: NSCocoaErrorDomain] || [error code] != NSFeatureUnsupportedError)
			failed = 1;
		dispatch_semaphore_signal(done);
	};
	[MEExtensionManager reloadContentBlockerWithIdentifier: @"org.example.blocker" completionHandler: handler];
	if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC))) return 1;
	[MEExtensionManager reloadVisibleMessagesWithCompletionHandler: handler];
	if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC))) return 1;
	dispatch_release(done);
	return failed || calls != 2;
}

static int check_email_address_and_recipients(void)
{
	int f = 0;
	NSMutableString *mut = [NSMutableString stringWithString:@"alice@example.com"];
	MEEmailAddress *a = [[MEEmailAddress alloc] initWithRawString:mut];
	[mut setString:@"mutated@example.org"];
	if (!a || ![[a rawString] isEqualToString:@"alice@example.com"] ||
	    ![[a addressString] isEqualToString:@"alice@example.com"]) { fprintf(stderr, "FAIL email mut\n"); ++f; }

	MEEmailAddress *b = [[MEEmailAddress alloc] initWithRawString:@"alice@example.com"];
	MEEmailAddress *aCopy = [a copy];
	if (![a isEqual:b] || [a hash] != [b hash] || ![a isEqual:aCopy] || [a isEqual:nil] ||
	    [a isEqual:@"alice@example.com"]) { fprintf(stderr, "FAIL email eq/copy\n"); ++f; }
	NSDictionary *dict = [NSDictionary dictionaryWithObject:@"ok" forKey:a];
	if (![[dict objectForKey:b] isEqualToString:@"ok"]) { fprintf(stderr, "FAIL email dict key\n"); ++f; }
	[aCopy release]; [b release]; [a release];

	const struct { NSString *raw; NSString *expected; } cases[] = {
		{ @"  Alice Smith <alice@example.com>  ", @"alice@example.com" },
		{ @"\"Quoted <not>\" <q@example.com>", @"q@example.com" },
		{ @"\"a\\\"b\"@example.com", @"\"a\\\"b\"@example.com" },
		{ @"\"a\\\\\"@example.com", @"\"a\\\\\"@example.com" },
		{ @"Name (a (b <x@y>)) <c@example.com>", @"c@example.com" },
		{ @"Name (a\\) <x@y>) <c@example.com>", @"c@example.com" },
		{ @"user(a(b))@example.com", @"user@example.com" },
		{ @"user(a\\)b)@example.com", @"user@example.com" },
		{ @"user(a\\\\)@example.com", @"user@example.com" },
		{ @"\"local(lit)\"@example.com", @"\"local(lit)\"@example.com" },
		{ @"First <one@example.com> <two@example.com>", nil },
		// A list is not one address: none is taken out of it.
		{ @"Ann <a@x.org>, Bob <b@x.org>", nil }, { @"a@x.org, Bob <b@x.org>", nil }, { @"Ann <a@x.org>, b@x.org", nil },
		{ @"\"Example, Ann\" <a@x.org>", @"a@x.org" }, { @"a@x.org", @"a@x.org" },
		// QUIRK (see EmailAddressing.m): a name with an "@" leaves the address in the brackets.
		{ @"a@x.org Bob <b@x.org>", @"b@x.org" }, { @"bob@x.org <ann@x.org>", @"ann@x.org" },
		{ @"[a@x.org] <b@x.org>", nil },
		{ @"a@x.org\r\nBob <b@x.org>", nil }, { @"a@x.org\uFF0CBob <b@x.org>", nil },
		{ @"Ann \uFF1Ca@x.org\uFF1E\uFF0CBob <b@x.org>", nil }, { @"Team:a@x.org", nil }, { @"mailto:a@x.org", nil },
		{ @"Ann\uFF1Ca@x.org\uFF1E", nil }, { @"a@x.org) <b@x.org>", nil }, { @"Ann :) <a@x.org>", nil },
		{ @"Ann 5\" Doe <a@x.org>", nil }, { @"a@x.org,,", nil },
		{ @"ann@x.org <ann@x.org>", @"ann@x.org" }, { @"O'Brien <o'brien@x.org>", @"o'brien@x.org" },
		{ @"John Q. Public <jqp@x.org>", @"jqp@x.org" }, { @"Ann (Work) <a@x.org>", @"a@x.org" },
		{ @"a@x.org (one (two@y), three:)", @"a@x.org" }, { @"a@x.org,", @"a@x.org" }, { @"Ann <a@x.org>;", @"a@x.org" },
		{ @"Ann@X.org <ann@x.org>", @"ann@x.org" }, { @"a@X.ORG <a@x.org>", @"a@x.org" },
		{ @"a@x.org\uFF1B", nil }, { @"Team\uFF1Aa@x.org", nil }, { @"\uFEFFa@x.org", nil },
		{ @"Ann <a@x\u200B.org>", nil }, { @"a@x.org(c)b", nil },
		{ @"\U0001F600 <emoji@example.com>", @"emoji@example.com" },
		{ @"\"\"@example.com", @"\"\"@example.com" },
		{ @"user@localhost", @"user@localhost" },
		{ @"user@bad(c)domain.com", nil }, { @"a(c)b@example.com", nil },
		{ @"user)@example.com", nil }, { @"user(c))@example.com", nil },
		{ @"a\"b\"c@example.com", nil }, { @"\"a\"b@example.com", nil }, { @"user@\"example.com\"", nil },
		{ @"user\\@example.com", nil }, { @"a,b@example.com", nil }, { @"a;b@example.com", nil },
		{ @".@example.com", nil }, { @"a.@example.com", nil }, { @"user@.example.com", nil },
		{ @"user@a..b.com", nil }, { @"user@example.com.", nil }, { @"a\x01@example.com", nil },
		{ @"<a<b@example.com>", nil }, { @">a@example.com", nil }, { @"a@example.com\\", nil },
		{ @"Alice <a@example.com> \"unclosed", nil }, { @"Alice <a@example.com> (unclosed", nil },
		{ @"not-an-address", nil }, { @"", nil }, { @"   ", nil },
		{ @"@example.com", nil }, { @"user@", nil }, { @"a@b@example.com", nil },
		{ @"user@bad domain.com", nil }, { @"<unclosed@example.com", nil },
		{ @"\"unclosed@example.com", nil }, { @"user(unclosed@example.com", nil }, { @"<>", nil },
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
		MEEmailAddress *e = [[MEEmailAddress alloc] initWithRawString:cases[i].raw];
		NSString *got = [e addressString];
		if (!e || ![[e rawString] isEqualToString:cases[i].raw] ||
		    (cases[i].expected ? ![got isEqualToString:cases[i].expected] : got != nil)) {
			fprintf(stderr, "FAIL email case %zu got=%s\n", i, got ? [got UTF8String] : "(nil)"); ++f;
		}
		[e release];
	}
	MEEmailAddress *bare = [[MEEmailAddress alloc] init];
	MEEmailAddress *nilAddr = [[MEEmailAddress alloc] initWithRawString:nil];
	MEEmailAddress *nonStr = [[MEEmailAddress alloc] initWithRawString:(id)[NSNumber numberWithInt:1]];
	if (!bare || ![[bare rawString] isEqualToString:@""] || [bare addressString] != nil ||
	    !nilAddr || ![[nilAddr rawString] isEqualToString:@""] || [nilAddr addressString] != nil ||
	    !nonStr || ![[nonStr rawString] isEqualToString:@""] || [nonStr addressString] != nil) {
		fprintf(stderr, "FAIL email bare/nil/nonstr\n"); ++f;
	}
	[bare release]; [nilAddr release]; [nonStr release];

	MEMessageRecipients *emptyRec = [[MEMessageRecipients alloc] init];
	if (!emptyRec || [[emptyRec to] count] != 0 || [[emptyRec cc] count] != 0 ||
	    [[emptyRec bcc] count] != 0 || [[emptyRec replyTo] count] != 0) { fprintf(stderr, "FAIL empty rec\n"); ++f; }
	[emptyRec release];

	MEEmailAddress *pre = [[[MEEmailAddress alloc] initWithRawString:@"pre@example.com"] autorelease];
	NSMutableArray *toMut = [NSMutableArray arrayWithObjects:@"To One <to1@example.com>", pre, [NSNumber numberWithInt:7], nil];
	MEMessageRecipients *rec = [[MEMessageRecipients alloc]
		initWithStringsTo:toMut cc:[NSArray arrayWithObject:@"cc@example.com"]
		              bcc:[NSArray arrayWithObject:@"bcc@example.com"]
		          replyTo:[NSArray arrayWithObject:@"rt@example.com"]];
	[toMut removeAllObjects];
	if (!rec || [[rec to] count] != 2 || ![[[[rec to] objectAtIndex:0] addressString] isEqualToString:@"to1@example.com"] ||
	    ![[[rec to] objectAtIndex:1] isEqual:pre] || [[rec cc] count] != 1 ||
	    ![[[[rec cc] objectAtIndex:0] addressString] isEqualToString:@"cc@example.com"] ||
	    [[rec bcc] count] != 1 || ![[[[rec bcc] objectAtIndex:0] addressString] isEqualToString:@"bcc@example.com"] ||
	    [[rec replyTo] count] != 1 || ![[[[rec replyTo] objectAtIndex:0] addressString] isEqualToString:@"rt@example.com"]) {
		fprintf(stderr, "FAIL recipients\n"); ++f;
	}
	[rec release];
	return f;
}

static int check_compose_models(void)
{
	int f = 0;
	MEAppExtensionsController *ctrl1 = [MEAppExtensionsController sharedInstance];
	MEAppExtensionsController *ctrl2 = [MEAppExtensionsController sharedInstance];
	MEAppExtensionsController *ctrlAlloc = [[MEAppExtensionsController alloc] init];
	NSMethodSignature *secSig = [ctrl1 methodSignatureForSelector:@selector(hasSecurityExtensionsEnabled)];
	const char *secRet = secSig ? [secSig methodReturnType] : "";
	if (!ctrl1 || ctrl1 != ctrl2 || ![ctrl1 isKindOfClass:[MEAppExtensionsController class]] ||
	    !ctrlAlloc || ![ctrl1 respondsToSelector:@selector(hasSecurityExtensionsEnabled)] ||
	    !secSig || [secSig numberOfArguments] != 2 ||
	    (strcmp(secRet, @encode(BOOL)) != 0) ||
	    [ctrl1 hasSecurityExtensionsEnabled] || [ctrlAlloc hasSecurityExtensionsEnabled]) {
		fprintf(stderr, "FAIL MEAppExtensionsController sharedInstance/hasSecurityExtensionsEnabled\n"); ++f;
	}
	[ctrlAlloc release];

	MEMessageRecipients *rec = [[[MEMessageRecipients alloc]
		initWithStringsTo:[NSArray arrayWithObjects:@"to1@example.com", @"to2@example.com", nil]
		               cc:[NSArray arrayWithObject:@"cc1@example.com"]
		              bcc:[NSArray arrayWithObject:@"bcc1@example.com"]
		          replyTo:[NSArray arrayWithObject:@"rt1@example.com"]] autorelease];
	NSMutableString *subj = [NSMutableString stringWithString:@"Hello"];
	NSMutableString *fromMut = [NSMutableString stringWithString:@"From <from@example.com>"];
	NSMutableString *hstr = [NSMutableString stringWithString:@"v1"];
	NSMutableArray *hvals = [NSMutableArray arrayWithObject:hstr];
	NSMutableDictionary *hdrs = [NSMutableDictionary dictionaryWithObject:hvals forKey:@"x-test"];
	NSMutableData *raw = [NSMutableData dataWithBytes:"abc" length:3];
	NSDate *sent = [NSDate dateWithTimeIntervalSince1970:1000], *rcvd = [NSDate dateWithTimeIntervalSince1970:2000];
	MEMessageSenderMetadata *meta = [[[MEMessageSenderMetadata alloc] init] autorelease];

	MEMessage *msg = [[MEMessage alloc] initWithState:(NSInteger)0x100000001LL encryptionState:-2
		signatureState:(NSInteger)0x200000003LL subject:subj recipients:rec from:fromMut
		dataSent:sent dateReceived:rcvd headers:hdrs rawData:raw senderMetadata:meta];
	[subj setString:@"Mut"]; [fromMut setString:@"bad@example.org"]; [hstr setString:@"v2"];
	[hvals removeAllObjects]; [hdrs removeAllObjects]; [raw replaceBytesInRange:NSMakeRange(0, 1) withBytes:"X"];
	NSArray *all = [msg allRecipientAddresses];
	if (!msg || [msg state] != (NSInteger)0x100000001LL || [msg encryptionState] != -2 ||
	    [msg signatureState] != (NSInteger)0x200000003LL || ![[msg subject] isEqualToString:@"Hello"] ||
	    [msg recipients] != rec || ![[[msg fromAddress] addressString] isEqualToString:@"from@example.com"] ||
	    [[msg toAddresses] count] != 2 || ![[[[msg toAddresses] objectAtIndex:0] addressString] isEqualToString:@"to1@example.com"] ||
	    ![[[[msg ccAddresses] objectAtIndex:0] addressString] isEqualToString:@"cc1@example.com"] ||
	    ![[[[msg bccAddresses] objectAtIndex:0] addressString] isEqualToString:@"bcc1@example.com"] ||
	    ![[[[msg replyToAddresses] objectAtIndex:0] addressString] isEqualToString:@"rt1@example.com"] ||
	    [all count] != 4 || ![[[all objectAtIndex:0] addressString] isEqualToString:@"to1@example.com"] ||
	    ![[[all objectAtIndex:1] addressString] isEqualToString:@"to2@example.com"] ||
	    ![[[all objectAtIndex:2] addressString] isEqualToString:@"cc1@example.com"] ||
	    ![[[all objectAtIndex:3] addressString] isEqualToString:@"bcc1@example.com"] ||
	    ![[msg dateSent] isEqualToDate:sent] || ![[msg dateReceived] isEqualToDate:rcvd] ||
	    ![[[[msg headers] objectForKey:@"x-test"] objectAtIndex:0] isEqualToString:@"v1"] ||
	    ![[msg rawData] isEqualToData:[NSData dataWithBytes:"abc" length:3]] || [msg senderMetadata] != meta) {
		fprintf(stderr, "FAIL MEMessage full\n"); ++f;
	}

	NSNumber *bad = [NSNumber numberWithInt:1];
	MEEmailAddress *fromObj = [[[MEEmailAddress alloc] initWithRawString:@"f2@example.com"] autorelease];
	MEMessage *msg2 = [[MEMessage alloc] initWithState:0 encryptionState:0 signatureState:0
		subject:(id)bad recipients:(id)bad from:fromObj dataSent:(id)bad dateReceived:(id)bad
		headers:(id)bad rawData:(id)bad senderMetadata:nil];
	MEMessage *msgBadFrom = [[MEMessage alloc] initWithState:0 encryptionState:0 signatureState:0
		subject:nil recipients:nil from:bad dataSent:nil dateReceived:nil headers:nil rawData:nil senderMetadata:nil];
	MEMessage *bareMsg = [[MEMessage alloc] init];
	if (!msg2 || [msg2 fromAddress] != fromObj || [msg2 subject] != nil || [msg2 recipients] != nil ||
	    [msg2 dateSent] != nil || [msg2 dateReceived] != nil || [msg2 headers] != nil || [msg2 rawData] != nil ||
	    [msg2 senderMetadata] != nil || [[msg2 allRecipientAddresses] count] != 0 ||
	    !msgBadFrom || [msgBadFrom fromAddress] != nil || !bareMsg || [bareMsg state] != 0 ||
	    [bareMsg encryptionState] != 0 || [bareMsg signatureState] != 0 || [bareMsg fromAddress] != nil ||
	    [[bareMsg toAddresses] count] != 0 || [[bareMsg ccAddresses] count] != 0 ||
	    [[bareMsg bccAddresses] count] != 0 || [[bareMsg replyToAddresses] count] != 0) {
		fprintf(stderr, "FAIL MEMessage nil/bad/bare\n"); ++f;
	}

	NSMutableSet *seenCids = [NSMutableSet set];
	MEComposeContext *ctx1 = nil;
	for (int bit = 0; bit < 4; ++bit) {
		NSInteger act = (NSInteger)0x100000001LL + bit;
		MEComposeContext *c = [[MEComposeContext alloc] initWithAction:act originalMessage:(bit == 0 ? msg : nil)
			shouldSign:(bit == 0) isSigned:(bit == 1) shouldEncrypt:(bit == 2) isEncrypted:(bit == 3)];
		NSUUID *cid = [c contextID];
		if (!c || !cid || cid != [c contextID] || [seenCids containsObject:cid] ||
		    [c action] != act || [c originalMessage] != (bit == 0 ? msg : nil) ||
		    [c shouldSign] != (bit == 0) || [c isSigned] != (bit == 1) ||
		    [c shouldEncrypt] != (bit == 2) || [c isEncrypted] != (bit == 3)) {
			fprintf(stderr, "FAIL MEComposeContext bit=%d\n", bit); ++f;
		}
		if (cid) [seenCids addObject:cid];
		if (bit == 0) ctx1 = c; else [c release];
	}
	MEComposeContext *bareCtx = [[MEComposeContext alloc] init];
	NSUUID *raceCidsArr[8] = {0};
	NSUUID **raceCids = raceCidsArr;
	dispatch_apply(8, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^(size_t idx) {
		raceCids[idx] = [bareCtx contextID];
	});
	if (!bareCtx || !raceCids[0] || [bareCtx action] != 0 || [bareCtx originalMessage] != nil ||
	    [bareCtx shouldSign] || [bareCtx isSigned] || [bareCtx shouldEncrypt] || [bareCtx isEncrypted]) {
		fprintf(stderr, "FAIL bare MEComposeContext\n"); ++f;
	}
	for (int i = 1; i < 8; ++i)
		if (raceCids[i] != raceCids[0]) { fprintf(stderr, "FAIL contextID race\n"); ++f; }

	NSUUID *sid = [NSUUID UUID];
	MEComposeSession *sess = [[MEComposeSession alloc] initWithSessionID:sid composeContext:ctx1 mailMessage:msg];
	MEComposeSession *badSess = [[MEComposeSession alloc] initWithSessionID:(id)bad composeContext:nil mailMessage:nil];
	MEComposeSession *bareSess = [[MEComposeSession alloc] init];
	if (!sess || ![[sess sessionID] isEqual:sid] || [sess composeContext] != ctx1 || [sess mailMessage] != msg ||
	    !badSess || [badSess sessionID] != nil || !bareSess || [bareSess sessionID] != nil ||
	    [bareSess composeContext] != nil || [bareSess mailMessage] != nil) {
		fprintf(stderr, "FAIL MEComposeSession\n"); ++f;
	}

	NSObject *reloader = [[[NSObject alloc] init] autorelease];
	MEComposeExtensionsHelper *helper = [[MEComposeExtensionsHelper alloc]
		initWithComposeSession:sess extensionsController:ctrl1 iconReloader:reloader];
	MEComposeExtensionsHelper *bareHelper = [[MEComposeExtensionsHelper alloc] init];
	MESecureMessageCompositionHandler *sec = [[MESecureMessageCompositionHandler alloc]
		initWithSMIMEImplementation:reloader extensionsController:ctrl1];
	MESecureMessageCompositionHandler *bareSec = [[MESecureMessageCompositionHandler alloc] init];
	if (!helper || [helper composeSession] != sess || [helper extensionsController] != ctrl1 ||
	    !bareHelper || [bareHelper composeSession] != nil || [bareHelper extensionsController] != nil ||
	    !sec || [sec extensionsController] != ctrl1 || !bareSec || [bareSec extensionsController] != nil) {
		fprintf(stderr, "FAIL helper/secure handler\n"); ++f;
	}

	[bareSec release]; [sec release]; [bareHelper release]; [helper release];
	[bareSess release]; [badSess release]; [sess release];
	[bareCtx release]; [ctx1 release]; [bareMsg release]; [msgBadFrom release]; [msg2 release]; [msg release];
	return f;
}

static const char *const kInstallName = "/System/Library/Frameworks/MailKit.framework/Versions/A/MailKit";
static const char *const kTail = "/MailKit.framework/Versions/A/MailKit"; /* also when loaded from another folder */
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_MEComposeSessionErrorDomain", "_MEContentBlockerMangerReload", "_MEMailAppExtensionsEnabledStateChanged", "_MEMailExtensionCapabilitiesKey",
	"_MEMailExtensionCapabilityComposeSession", "_MEMailExtensionCapabilityContentBlocking", "_MEMailExtensionCapabilityMessageActions",
	"_MEMailExtensionCapabilityMessageSecurity", "_MEMailExtensionErrorDomain", "_MEMailExtensionErrorExtensionIdentifierKey",
	"_MEMailExtensionIsErrorHandlerKey", "_MEMailExtensionsLog", "_MEMessageSecurityErrorDomain", "_MEVisibleMessagesReload",
	"_OBJC_CLASS_$_MEAddressAnnotation", "_OBJC_CLASS_$_MEAppExtensionsController", "_OBJC_CLASS_$_MEComposeContext",
	"_OBJC_CLASS_$_MEComposeExtensionValidationError", "_OBJC_CLASS_$_MEComposeExtensionsHelper", "_OBJC_CLASS_$_MEComposeSession",
	"_OBJC_CLASS_$_MEContentRuleListManager", "_OBJC_CLASS_$_MEDecodeContext", "_OBJC_CLASS_$_MEDecodedMessage", "_OBJC_CLASS_$_MEDecodedMessageBanner",
	"_OBJC_CLASS_$_MEEmailAddress", "_OBJC_CLASS_$_MEEncodedOutgoingMessage", "_OBJC_CLASS_$_MEExtensionHostContext", "_OBJC_CLASS_$_MEExtensionManager",
	"_OBJC_CLASS_$_MEExtensionViewController", "_OBJC_CLASS_$_MEMailComposeToolbarItemInfo", "_OBJC_CLASS_$_MEMessage", "_OBJC_CLASS_$_MEMessageAction",
	"_OBJC_CLASS_$_MEMessageActionDecision", "_OBJC_CLASS_$_MEMessageActionDestination", "_OBJC_CLASS_$_MEMessageActionFlagChange",
	"_OBJC_CLASS_$_MEMessageEncodingResult", "_OBJC_CLASS_$_MEMessageRecipients", "_OBJC_CLASS_$_MEMessageSecurityInformation",
	"_OBJC_CLASS_$_MEMessageSenderMetadata", "_OBJC_CLASS_$_MEMessageSigner", "_OBJC_CLASS_$_MEOutgoingMessageEncodingStatus",
	"_OBJC_CLASS_$_MERemoteExtension", "_OBJC_CLASS_$_MERemoteExtensionContext", "_OBJC_CLASS_$_MESecureMessageCompositionHandler",
	"_OBJC_METACLASS_$_MEAddressAnnotation", "_OBJC_METACLASS_$_MEAppExtensionsController", "_OBJC_METACLASS_$_MEComposeContext",
	"_OBJC_METACLASS_$_MEComposeExtensionValidationError", "_OBJC_METACLASS_$_MEComposeExtensionsHelper", "_OBJC_METACLASS_$_MEComposeSession",
	"_OBJC_METACLASS_$_MEContentRuleListManager", "_OBJC_METACLASS_$_MEDecodeContext", "_OBJC_METACLASS_$_MEDecodedMessage",
	"_OBJC_METACLASS_$_MEDecodedMessageBanner", "_OBJC_METACLASS_$_MEEmailAddress", "_OBJC_METACLASS_$_MEEncodedOutgoingMessage",
	"_OBJC_METACLASS_$_MEExtensionHostContext", "_OBJC_METACLASS_$_MEExtensionManager", "_OBJC_METACLASS_$_MEExtensionViewController",
	"_OBJC_METACLASS_$_MEMailComposeToolbarItemInfo", "_OBJC_METACLASS_$_MEMessage", "_OBJC_METACLASS_$_MEMessageAction",
	"_OBJC_METACLASS_$_MEMessageActionDecision", "_OBJC_METACLASS_$_MEMessageActionDestination", "_OBJC_METACLASS_$_MEMessageActionFlagChange",
	"_OBJC_METACLASS_$_MEMessageEncodingResult", "_OBJC_METACLASS_$_MEMessageRecipients", "_OBJC_METACLASS_$_MEMessageSecurityInformation",
	"_OBJC_METACLASS_$_MEMessageSenderMetadata", "_OBJC_METACLASS_$_MEMessageSigner", "_OBJC_METACLASS_$_MEOutgoingMessageEncodingStatus",
	"_OBJC_METACLASS_$_MERemoteExtension", "_OBJC_METACLASS_$_MERemoteExtensionContext", "_OBJC_METACLASS_$_MESecureMessageCompositionHandler",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"MEComposeSessionErrorDomain", "MEComposeSessionErrorDomain"}, {"MEContentBlockerMangerReload", "MEContentBlockerMangerReload"},
	{"MEMailAppExtensionsEnabledStateChanged", "MEMailAppExtensionsEnabledStateChanged"}, {"MEMailExtensionCapabilitiesKey", "MEExtensionCapabilities"},
	{"MEMailExtensionCapabilityComposeSession", "MEComposeSessionHandler"}, {"MEMailExtensionCapabilityContentBlocking", "MEContentBlocker"},
	{"MEMailExtensionCapabilityMessageActions", "MEMessageActionHandler"}, {"MEMailExtensionCapabilityMessageSecurity", "MEMessageSecurityHandler"},
	{"MEMailExtensionErrorDomain", "MEMailExtensionErrorDomain"},
	{"MEMailExtensionErrorExtensionIdentifierKey", "MEMailExtensionErrorExtensionIdentifierKey"},
	{"MEMailExtensionIsErrorHandlerKey", "MEMailExtensionIsErrorHandlerKey"}, {"MEMessageSecurityErrorDomain", "MEMessageSecurityErrorDomain"},
	{"MEVisibleMessagesReload", "MEVisibleMessagesReload"},
};

static const char *const kFunctions[] = {
	"MEMailExtensionsLog",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 30,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int dup2_eintr(int a, int b) { int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc; }
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ea = 0, has_ext = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || strcmp(nm, kInstallName) != 0 ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else if (strstr(nm, "/AppKit.framework/") && ends_with(nm, "/AppKit")) ++has_ext;
				else if (strstr(nm, "/EmailAddressing.framework/") && ends_with(nm, "/EmailAddressing")) ++has_ea;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 5 || has_ea != 1 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ea, has_ext, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

static int check_nsstring(void *h, const void *fbase, const char *sym, const char *expected_utf8)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	NSString *val = *(NSString * const *)p, *exp = [NSString stringWithUTF8String:expected_utf8];
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!val || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:exp] ||
	    dladdr((const void *)val, &di) == 0 || di.dli_fbase != fbase) { fprintf(stderr, "FAIL nsstring %s\n", sym); return 1; }
	return 0;
}

static int count_substr(const char *hay, const char *needle) {
	int n = 0; size_t nl = strlen(needle);
	for (const char *p = hay; nl > 0 && (p = strstr(p, needle)) != NULL; p += nl) ++n;
	return n;
}

static int check_fwd_pipe(id target, SEL sel, int is_direct, const char *cname)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0, after1 = 0, after2 = 0, rfail = 0;
	void *ret1 = (void *)(uintptr_t)0x1, *ret2 = (void *)(uintptr_t)0x1;
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { fprintf(stderr, "FAIL sig %s\n", cname); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { fprintf(stderr, "FAIL inv %s\n", cname); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd); if (pfd[0] >= 0) close(pfd[0]); if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", cname); return 1;
	}
	close(pfd[1]);
	@try {
		[inv setReturnValue:&ret1]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after1 = errno; [inv getReturnValue:&ret1]; }
		else { ret1 = (void *)[target performSelector:sel]; after1 = errno; }
		[inv setReturnValue:&ret2]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after2 = errno; [inv getReturnValue:&ret2]; }
		else { ret2 = (void *)[target performSelector:sel]; after2 = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr); clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char cap[4096] = {0}, chunk[4096]; size_t total = 0;
	if (rrc >= 0) {
		for (;;) {
			ssize_t n = read(pfd[0], chunk, sizeof(chunk));
			if (n < 0) { if (errno == EINTR) continue; rfail = 1; break; }
			if (n == 0) break;
			if (total < sizeof(cap) - 1) {
				size_t take = (size_t)n < (sizeof(cap) - 1) - total ? (size_t)n : (sizeof(cap) - 1) - total;
				memcpy(cap + total, chunk, take); total += take; cap[total] = '\0';
			}
		}
	}
	close(pfd[0]);
	char tag[256]; snprintf(tag, sizeof(tag), "Stub called: %s in %s\n", sel_getName(sel), cname);
	int hits = count_substr(cap, tag);
	if (rrc < 0 || rfail || threw || ret1 != NULL || ret2 != NULL ||
	    (is_direct && (after1 != EACCES || after2 != EACCES)) || hits != 2) {
		fprintf(stderr, "FAIL pipe %s dir=%d hits=%d threw=%d ret=%p/%p errno=%d/%d\n", tag, is_direct, hits, threw, ret1, ret2, after1, after2);
		return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int sfd = -1, threw = 0, after = 0;
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { close(sfd); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { close(sfd); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1; [inv setReturnValue:&ret];
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO), rerr = errno;
	close(sfd);
	if (rrc < 0) { printf("FAIL closed %s restore errno=%d\n", label, rerr); fflush(stdout); return 1; }
	if (threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL closed %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"MEExtensionHostContext", "NSExtensionContext"},
	{"MEExtensionViewController", "NSViewController"},
	{"MERemoteExtensionContext", "NSExtensionContext"},
};

static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"mePipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"mePipeClsIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"meClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"meClosedClsIndSel"), 0, name);
	id inst = nil;
	@try { inst = [[cls alloc] init]; } @catch (NSException *e) { fprintf(stderr, "%s init: %s\n", name, [[e name] UTF8String]); }
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe(inst, NSSelectorFromString(@"mePipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"mePipeInstIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"meClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"meClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

static int check_mail_start(void)
{
	int f = 0;
	MEAppExtensionsController *controller = [NSClassFromString(@"MEAppExtensionsController") sharedInstance];
	if (![controller respondsToSelector:@selector(registerMailAppExtensionsObserver:capabilities:includeDisabled:completion:)]) {
		fprintf(stderr, "FAIL no registerMailAppExtensionsObserver:\n"); return 1;
	}
	dispatch_semaphore_t called = dispatch_semaphore_create(0);
	__block NSError *failure = nil;
	void (^completion)(NSError *) = ^(NSError *error) { failure = [error retain]; dispatch_semaphore_signal(called); };
	if ([controller registerMailAppExtensionsObserver:nil capabilities:0 includeDisabled:NO completion:completion] != nil ||
	    dispatch_semaphore_wait(called, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) != 0 ||
	    dispatch_semaphore_wait(called, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC / 2)) == 0 || ![failure isKindOfClass:NSError.class]) {
		fprintf(stderr, "FAIL completion of registerMailAppExtensionsObserver:\n"); ++f;
	}
	[failure release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL mailkit_test: %d\n", f); return 1; }
		if (check_reload_handlers()) { fprintf(stderr, "FAIL completion handlers\n"); return 1; }
		if (check_email_address_and_recipients()) { fprintf(stderr, "FAIL email/recipients\n"); return 1; }
		if (check_compose_models()) { fprintf(stderr, "FAIL compose models\n"); return 1; }
		if (check_mail_start()) return 1;
		printf("PASS: mailkit_test\n");
		return 0;
	}
}
