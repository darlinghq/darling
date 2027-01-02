// CFLAGS: -fno-objc-arc -Wall -Wextra -Werror -framework AppKit -framework Foundation -framework MailKit -F/System/Library/PrivateFrameworks -framework Mail -framework MailUI -framework Email
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

// Sends our own objects messages that stock Mail sent them in a Darling guest run on 2027-01-01, in that order: the user and
// host name of the local account came about one second after launch, the others while it made a compose window. None
// may raise, and what was set must come back. The argument values are our own.

#import <AppKit/AppKit.h>
#include <stdio.h>

@interface NSObject (MailComposeMessages)
- (id)username;
- (id)hostname;
- (void)setTokenAddressDelegate:(id)delegate;
- (void)setStyle:(NSInteger)style;
- (void)setDelegate:(id)delegate;
- (void)setAddressChangeDelegate:(id)delegate;
- (void)setSenderAddressHandler:(id)handler;
- (id)tokenField;
- (BOOL)isEmpty;
- (void)setAddresses:(NSArray *)addresses;
- (NSArray *)addresses;
- (id)selectionIndexes;
- (void)isConfigured:(id)argument;
- (void)isAvailable:(id)argument;
- (void)setAccountIdentifier:(NSString *)identifier;
- (void)setSenderAddress:(NSString *)address;
- (void)setSenderDomain:(NSString *)domain;
- (id)initWithStringsTo:(NSArray *)to cc:(NSArray *)cc bcc:(NSArray *)bcc replyTo:(NSArray *)replyTo;
- (NSArray *)allRecipients;
- (NSString *)rawString;
@end

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static NSObject *make(NSString *name)
{
	Class class = NSClassFromString(name);
	CHECK(class != Nil);
	return [[[class alloc] init] autorelease];
}

static void send(void)
{
	NSObject *account = make(@"MFLocalAccount");
	CHECK([[account username] isEqual:NSUserName()]);
	CHECK([[account hostname] isEqual:@"localhost"]);

	NSObject *field = make(@"MUIAddressField");
	[field setTokenAddressDelegate:account];
	[field setStyle:1];
	[field setDelegate:account];
	[field setAddressChangeDelegate:account];
	[field setSenderAddressHandler:nil];
	CHECK([field tokenField] == nil);
	CHECK([field isEmpty]);
	CHECK([[field addresses] count] == 0);
	NSMutableArray *addresses = [NSMutableArray arrayWithObject:@"a@example.org"];
	[field setAddresses:addresses];
	[addresses removeAllObjects];
	CHECK([[field addresses] isEqual:[NSArray arrayWithObject:@"a@example.org"]]);
	CHECK(![field isEmpty]);
	[field setAddresses:nil];
	CHECK([field isEmpty]);

	CHECK([make(@"MUICollectionView") selectionIndexes] == nil);
	NSObject *hidden = make(@"EMHideMyEmail");
	[hidden isConfigured:nil];
	[hidden isAvailable:nil];
	[field setAccountIdentifier:@"LocalAccountId"];
	[field setSenderAddress:@"a@example.org"];
	[field setSenderDomain:@"example.org"];

	Class recipientsClass = NSClassFromString(@"MEMessageRecipients");
	CHECK(recipientsClass != Nil);
	id recipients = [[[recipientsClass alloc] initWithStringsTo:[NSArray arrayWithObject:@"a@example.org"]
		cc:[NSArray arrayWithObject:@"b@example.org"] bcc:[NSArray arrayWithObject:@"c@example.org"]
		replyTo:[NSArray arrayWithObject:@"d@example.org"]] autorelease];
	NSArray *all = [recipients allRecipients];
	CHECK([all count] == 3);
	if ([all count] == 3) {
		CHECK([[[all objectAtIndex:0] rawString] isEqual:@"a@example.org"]);
		CHECK([[[all objectAtIndex:2] rawString] isEqual:@"c@example.org"]);
	}
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		@try {
			send();
		} @catch (NSException *exception) {
			printf("FAIL %s: %s\n", [[exception name] UTF8String], [[exception reason] UTF8String]);
			failures++;
		}
	}
	printf("%s mail_compose_messages (%d failures)\n", failures ? "FAIL" : "PASS", failures);
	return failures != 0;
}
