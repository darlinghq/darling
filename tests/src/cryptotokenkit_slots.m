// CryptoTokenKit TKErrorDomain, the smart card slot classes and TKSmartCard.
// The first part is what should hold on a Mac: the documented answers for a slot name that does not exist, and
// the value of TKErrorDomain, which the documentation does not give. It is inferred, and a Mac run is meant to
// confirm it. Build with -DCONTRACT_ONLY to run only that part there, and sign the tool with the
// com.apple.security.smartcard entitlement: without it there is no slot manager, the checks that need one are
// skipped and the run does not pass. The second part is what Darling answers without a smart card service.
// Classes are looked up at run time, so this builds against a CryptoTokenKit that does not have them.
// Prints nothing to stdout on success; the exit code is the number of failed or skipped checks.
#import <CryptoTokenKit/CryptoTokenKit.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wnonnull" // some replies are nil on purpose

static int failures;
static int skipped;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static dispatch_time_t after(double seconds)
{
	return dispatch_time(DISPATCH_TIME_NOW, (int64_t)(seconds * NSEC_PER_SEC));
}

// `call` passes its reply on to `replied`, saying whether the arguments were the expected ones. The reply must
// come exactly once, on another thread than the one that asked for it.
static void check_reply(int line, void (^call)(void (^replied)(BOOL expected)))
{
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	__block pthread_t replier = pthread_self();
	__block BOOL good = NO;

	call(^(BOOL expected) {
		good = expected;
		replier = pthread_self();
		dispatch_semaphore_signal(done);
	});
	BOOL once = dispatch_semaphore_wait(done, after(10)) == 0 && dispatch_semaphore_wait(done, after(0.5)) != 0;
	if (!once || !good || pthread_equal(replier, pthread_self())) {
		printf("FAIL line %d: reply (once %d, expected arguments %d, other thread %d)\n", line, once, good,
			!pthread_equal(replier, pthread_self()));
		failures++;
	}
}

static void contract(Class managerClass)
{
	TKSmartCardSlotManager *manager = [managerClass performSelector:@selector(defaultManager)];
	if (manager == nil) {
		// The documented answer without the com.apple.security.smartcard entitlement.
		printf("SKIP: slotNamed: of an unknown name, no slot manager\n");
		printf("SKIP: getSlotWithName:reply: of an unknown name, no slot manager\n");
		skipped += 2;
		return;
	}

	NSString *name = [[NSProcessInfo processInfo] globallyUniqueString];
	CHECK([manager slotNamed:name] == nil);
	check_reply(__LINE__, ^(void (^replied)(BOOL)) {
		[manager getSlotWithName:name reply:^(TKSmartCardSlot *slot) { replied(slot == nil); }];
	});
}

#ifndef CONTRACT_ONLY
// The properties named here are atomic in the SDK header.
static void atomic_properties(Class cls, NSString *names)
{
	for (NSString *name in [names componentsSeparatedByString:@" "]) {
		objc_property_t property = class_getProperty(cls, name.UTF8String);
		CHECK(property != NULL && strstr(property_getAttributes(property), ",N") == NULL);
	}
}

static void slots(Class managerClass, Class slotClass)
{
	TKSmartCardSlotManager *manager = [managerClass performSelector:@selector(defaultManager)];
	CHECK(manager != nil);
	if (manager == nil)
		return;
	CHECK([managerClass performSelector:@selector(defaultManager)] == manager);
	CHECK([manager respondsToSelector:@selector(slotNames)]);
	CHECK([manager respondsToSelector:@selector(getSlotWithName:reply:)]);
	CHECK([manager respondsToSelector:@selector(slotNamed:)]);
	atomic_properties(managerClass, @"slotNames");
	atomic_properties(slotClass, @"state ATR");
	CHECK(manager.slotNames != nil && manager.slotNames.count == 0);

	// A nil reply is ignored; a call of it on another queue would crash while we sleep.
	[manager getSlotWithName:@"none" reply:nil];
	usleep(500000);

	TKSmartCardSlot *slot = [[slotClass alloc] init];
	CHECK(slot != nil);
	if (slot == nil)
		return;
	CHECK([slot respondsToSelector:@selector(state)]);
	CHECK([slot respondsToSelector:@selector(ATR)]);
	CHECK([slot respondsToSelector:@selector(name)]);
	CHECK([slot respondsToSelector:@selector(maxInputLength)]);
	CHECK([slot respondsToSelector:@selector(maxOutputLength)]);
	CHECK([slot respondsToSelector:@selector(makeSmartCard)]);
	CHECK(slot.state == TKSmartCardSlotStateMissing);
	CHECK(slot.ATR == nil);
	CHECK(slot.name != nil);
	CHECK(slot.maxInputLength == 0 && slot.maxOutputLength == 0);
	CHECK([slot makeSmartCard] == nil);
	[slot release];
}

static BOOL contextReleased;

@interface Context : NSObject
@end

@implementation Context
- (void)dealloc
{
	contextReleased = YES;
	[super dealloc];
}
@end

static BOOL no_card(NSError *error)
{
	return [error.domain isEqualToString:@"CryptoTokenKit"] && error.code == TKErrorCodeCommunicationError;
}

static void card_properties(TKSmartCard *card)
{
	CHECK(!card.valid);
	CHECK(card.slot == nil);
	CHECK(card.currentProtocol == TKSmartCardProtocolNone);

	CHECK(card.allowedProtocols == TKSmartCardProtocolAny);
	CHECK(!card.sensitive);
	CHECK(card.cla == 0);
	CHECK(!card.useExtendedLength);
	CHECK(!card.useCommandChaining);
	CHECK(card.context == nil);
	card.allowedProtocols = TKSmartCardProtocolT1;
	card.sensitive = YES;
	card.cla = 0x80;
	card.useExtendedLength = YES;
	card.useCommandChaining = YES;
	CHECK(card.allowedProtocols == TKSmartCardProtocolT1);
	CHECK(card.sensitive);
	CHECK(card.cla == 0x80);
	CHECK(card.useExtendedLength);
	CHECK(card.useCommandChaining);
}

static void card_operations(TKSmartCard *card)
{
	NSData *apdu = [NSData dataWithBytes:"\0\xa4\4\0" length:4];

	check_reply(__LINE__, ^(void (^replied)(BOOL)) {
		[card beginSessionWithReply:^(BOOL success, NSError *error) { replied(!success && no_card(error)); }];
	});
	check_reply(__LINE__, ^(void (^replied)(BOOL)) {
		[card transmitRequest:apdu reply:^(NSData *response, NSError *error) { replied(response == nil && no_card(error)); }];
	});
	check_reply(__LINE__, ^(void (^replied)(BOOL)) {
		[card sendIns:0xa4 p1:4 p2:0 data:nil le:nil reply:^(NSData *data, UInt16 sw, NSError *error) {
			replied(data == nil && sw == 0 && no_card(error));
		}];
	});
	[card beginSessionWithReply:nil];
	[card transmitRequest:apdu reply:nil];
	[card sendIns:0xa4 p1:4 p2:0 data:nil le:nil reply:nil];
	usleep(500000);
	[card endSession];

	UInt16 sw = 0x9000;
	NSError *error = nil;
	CHECK([card sendIns:0xa4 p1:4 p2:0 data:nil le:nil sw:&sw error:&error] == nil);
	CHECK(sw == 0);
	CHECK(no_card(error));
	CHECK([card sendIns:0xa4 p1:4 p2:0 data:nil le:nil sw:NULL error:NULL] == nil);

	__block BOOL ran = NO;
	error = nil;
	CHECK(![card inSessionWithError:&error executeBlock:^BOOL(NSError **e) { ran = YES; return YES; }]);
	CHECK(no_card(error));
	CHECK(![card inSessionWithError:NULL executeBlock:^BOOL(NSError **e) { ran = YES; return YES; }]);
	CHECK(!ran);

	TKSmartCardPINFormat *noFormat = nil;
	CHECK([card userInteractionForSecurePINVerificationWithPINFormat:noFormat APDU:apdu PINByteOffset:0] == nil);
	CHECK([card userInteractionForSecurePINChangeWithPINFormat:noFormat APDU:apdu currentPINByteOffset:0 newPINByteOffset:8] == nil);

	// No operation made the card valid, put it in a slot or started a session.
	CHECK(!card.valid);
	CHECK(card.slot == nil);
	CHECK(card.currentProtocol == TKSmartCardProtocolNone);
}

static void cards(Class cardClass)
{
	static const char *const members[] = {
		"slot", "valid", "allowedProtocols", "setAllowedProtocols:", "currentProtocol", "sensitive", "setSensitive:",
		"context", "setContext:", "cla", "setCla:", "useExtendedLength", "setUseExtendedLength:", "useCommandChaining",
		"setUseCommandChaining:", "beginSessionWithReply:", "endSession", "transmitRequest:reply:",
		"sendIns:p1:p2:data:le:reply:", "sendIns:p1:p2:data:le:sw:error:", "inSessionWithError:executeBlock:",
		"userInteractionForSecurePINVerificationWithPINFormat:APDU:PINByteOffset:",
		"userInteractionForSecurePINChangeWithPINFormat:APDU:currentPINByteOffset:newPINByteOffset:",
	};
	TKSmartCard *card = [[cardClass alloc] init];
	int i, missing = 0;

	CHECK(card != nil);
	if (card == nil)
		return;
	for (i = 0; i < (int)(sizeof(members) / sizeof(members[0])); i++) {
		if (![card respondsToSelector:sel_registerName(members[i])]) {
			printf("FAIL: TKSmartCard does not respond to %s\n", members[i]);
			missing++;
		}
	}
	failures += missing;
	if (missing == 0) {
		card_properties(card);
		card_operations(card);
		atomic_properties(cardClass, @"valid allowedProtocols currentProtocol sensitive context cla useExtendedLength useCommandChaining");

		Context *first = [[Context alloc] init];
		card.context = first;
		[first release];
		card.context = first;
		CHECK(!contextReleased);
		// The getter keeps the object alive for its caller, so it outlives being cleared until this pool drains.
		NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
		CHECK(card.context == first);
		card.context = nil;
		CHECK(!contextReleased);
		[pool drain];
		CHECK(contextReleased);

		contextReleased = NO;
		Context *second = [[Context alloc] init];
		card.context = second;
		[second release];
		CHECK(!contextReleased);
		[card release];
		CHECK(contextReleased);
	}
}
#endif

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

	NSString **domain = (NSString **)dlsym(RTLD_DEFAULT, "TKErrorDomain");
	CHECK(domain != NULL && [*domain isEqualToString:@"CryptoTokenKit"]);

	Class managerClass = NSClassFromString(@"TKSmartCardSlotManager");
	Class slotClass = NSClassFromString(@"TKSmartCardSlot");
	Class cardClass = NSClassFromString(@"TKSmartCard");
	CHECK(managerClass != Nil && slotClass != Nil && cardClass != Nil);
	if (managerClass == Nil || slotClass == Nil || cardClass == Nil)
		return failures;

	contract(managerClass);
#ifndef CONTRACT_ONLY
	slots(managerClass, slotClass);
	cards(cardClass);
#endif

	[pool drain];
	if (skipped != 0)
		printf("NOT PASSED: %d checks skipped, is the tool signed with the smartcard entitlement?\n", skipped);
	return failures + skipped;
}
