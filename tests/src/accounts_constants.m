// CFLAGS: -framework Foundation -framework Accounts
// Copyright (C) 2026 Darling developers
//
// Accounts string constants: the values are the ones read from the constants on macOS.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <Accounts/Accounts.h>
#import <Accounts/Accounts_Private.h>
#include <stdio.h>

static int failures;

static void expect_string(const char *name, NSString *value, NSString *expected)
{
	if (![value isEqualToString:expected]) {
		printf("FAIL: %s is \"%s\", expected \"%s\"\n", name, [value UTF8String] ?: "(nil)", [expected UTF8String]);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		expect_string("ACAccountStoreDidChangeNotification", ACAccountStoreDidChangeNotification, @"ACAccountStoreDidChangeNotification");
		expect_string("ACAccountDataclassNotes", ACAccountDataclassNotes, @"com.apple.Dataclass.Notes");
		expect_string("ACAccountTypeIdentifierAol", ACAccountTypeIdentifierAol, @"com.apple.account.aol");
		expect_string("ACAccountTypeIdentifierAppleAccount", ACAccountTypeIdentifierAppleAccount, @"com.apple.account.AppleAccount");
		expect_string("ACAccountTypeIdentifierExchange", ACAccountTypeIdentifierExchange, @"com.apple.account.Exchange");
		expect_string("ACAccountTypeIdentifierGmail", ACAccountTypeIdentifierGmail, @"com.apple.account.Google");
		expect_string("ACAccountTypeIdentifierHotmail", ACAccountTypeIdentifierHotmail, @"com.apple.account.Hotmail");
		expect_string("ACAccountTypeIdentifierIMAP", ACAccountTypeIdentifierIMAP, @"com.apple.account.IMAP");
		expect_string("ACAccountTypeIdentifierIMAPNotes", ACAccountTypeIdentifierIMAPNotes, @"com.apple.account.IMAPNotes");
		expect_string("ACAccountTypeIdentifierYahoo", ACAccountTypeIdentifierYahoo, @"com.apple.account.Yahoo");
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
