// Copyright (C) 2026 Lubos Dolezel
//
// A sandboxed application that is the first process of its user to need the keychain
// gets the login keychain without a prompt, as it finds the one of the login window on
// macOS: SecItemAdd without a keychain succeeds and the item can be read and deleted.
// Run by tests/keychain-sandboxed-login.py, which signs it with the App Sandbox
// entitlement and gives it a new prefix.
//
// Contract: Keychain Services (SecItemAdd, SecItemCopyMatching, SecItemDelete,
// SecKeychainCopyDefault).
#include <Security/Security.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;

static void expect(OSStatus status, const char* what)
{
	printf("%s %s: %d\n", status == errSecSuccess ? "PASS" : "FAIL", what, (int) status);
	if (status != errSecSuccess)
		failures++;
}

int main(void)
{
	CFMutableDictionaryRef item = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFDictionarySetValue(item, kSecClass, kSecClassGenericPassword);
	CFDictionarySetValue(item, kSecAttrService, CFSTR("org.darlinghq.test.sandboxedlogin"));
	CFDictionarySetValue(item, kSecAttrAccount, CFSTR("alice"));

	CFMutableDictionaryRef add = CFDictionaryCreateMutableCopy(NULL, 0, item);
	CFDataRef value = CFDataCreate(NULL, (const UInt8*) "v", 1);
	CFDictionarySetValue(add, kSecValueData, value);
	expect(SecItemAdd(add, NULL), "add");

	CFTypeRef result = NULL;
	CFMutableDictionaryRef copy = CFDictionaryCreateMutableCopy(NULL, 0, item);
	CFDictionarySetValue(copy, kSecReturnData, kCFBooleanTrue);
	expect(SecItemCopyMatching(copy, &result), "copy");

	SecKeychainRef keychain = NULL;
	expect(SecKeychainCopyDefault(&keychain), "default keychain");
	expect(SecItemDelete(item), "delete");

	printf(failures ? "FAILED\n" : "ALL PASSED\n");
	return failures != 0;
}
