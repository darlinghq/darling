// CFLAGS: -framework Foundation -framework Contacts
// Copyright (C) 2026 Darling developers
//
// Contacts string constants: the values are the ones read from the constants on macOS.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <Contacts/Contacts.h>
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
		expect_string("CNContactIdentifierKey", CNContactIdentifierKey, @"identifier");
		expect_string("CNContactCropRectKey", CNContactCropRectKey, @"cropRect");
		expect_string("CNContactStoreDidChangeNotification", CNContactStoreDidChangeNotification, @"CNContactStoreDidChangeNotification");
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
