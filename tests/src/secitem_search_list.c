// Copyright (C) 2026 Lubos Dolezel
//
// SecItemCopyMatching without a search list searches the user's keychain search list, and so do the legacy
// SecKeychainFind* functions: a keychain of that list holds the item whether or not the login keychain exists
// and is in the list. The program puts a generic password into a keychain of its own, makes the list
// [a keychain file that does not exist, that keychain] (a missing keychain of the list is skipped), and checks that
// the item is found without naming a keychain, with the keychain in kSecMatchSearchList, and through
// SecKeychainFindGenericPassword, and that an item that is not there is errSecItemNotFound. The user's
// search list is put back at the end.
//
// Contract: Keychain Services (SecItemCopyMatching, kSecMatchSearchList, SecKeychainSetSearchList,
// SecKeychainFindGenericPassword). Prints a line for each check and PASS or FAIL at the end.
#include <Security/Security.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#define PASSWORD "search-list-test"

static int g_failures;

static void expect(int ok, const char* format, ...)
{
	va_list args;
	va_start(args, format);
	printf("%s: ", ok ? "ok" : "FAIL");
	vprintf(format, args);
	printf("\n");
	va_end(args);
	if (!ok)
		g_failures++;
}

static OSStatus find(CFStringRef service, CFTypeRef searchList)
{
	CFMutableDictionaryRef query = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
	CFDictionarySetValue(query, kSecAttrService, service);
	CFDictionarySetValue(query, kSecReturnAttributes, kCFBooleanTrue);
	if (searchList)
		CFDictionarySetValue(query, kSecMatchSearchList, searchList);
	CFTypeRef result = NULL;
	OSStatus status = SecItemCopyMatching(query, &result);
	if (result)
		CFRelease(result);
	CFRelease(query);
	return status;
}

int main(void)
{
	char dir[512], file[600], missing[600];
	snprintf(dir, sizeof dir, "%s/Library/Keychains", getenv("HOME"));
	mkdir(dir, 0700);
	snprintf(file, sizeof file, "%s/search-list-%d.keychain-db", dir, (int)getpid());
	snprintf(missing, sizeof missing, "%s/search-list-missing-%d.keychain-db", dir, (int)getpid());

	CFArrayRef oldList = NULL;
	SecKeychainCopySearchList(&oldList);

	SecKeychainRef kc = NULL, missingKc = NULL;
	OSStatus st = SecKeychainCreate(file, (UInt32)strlen(PASSWORD), PASSWORD, false, NULL, &kc);
	expect(st == errSecSuccess, "SecKeychainCreate: %d", (int)st);
	if (st)
		return 1;
	st = SecKeychainOpen(missing, &missingKc);
	expect(st == errSecSuccess && access(missing, F_OK) != 0, "a keychain object for a file that is not there: %d", (int)st);

	const char* service = "darling-search-list-service";
	st = SecKeychainAddGenericPassword(kc, (UInt32)strlen(service), service, 4, "acct", 6, "secret", NULL);
	expect(st == errSecSuccess, "SecKeychainAddGenericPassword: %d", (int)st);

	CFArrayRef list = CFArrayCreate(NULL, (const void*[]){missingKc, kc}, 2, &kCFTypeArrayCallBacks);
	st = SecKeychainSetSearchList(list);
	expect(st == errSecSuccess, "SecKeychainSetSearchList: %d", (int)st);

	CFStringRef serviceString = CFStringCreateWithCString(NULL, service, kCFStringEncodingUTF8);
	st = find(serviceString, NULL);
	expect(st == errSecSuccess, "SecItemCopyMatching finds the item through the search list: %d", (int)st);
	st = find(serviceString, list);
	expect(st == errSecSuccess, "SecItemCopyMatching finds the item with the keychains in kSecMatchSearchList: %d", (int)st);

	UInt32 length = 0;
	void* data = NULL;
	st = SecKeychainFindGenericPassword(NULL, (UInt32)strlen(service), service, 4, "acct", &length, &data, NULL);
	expect(st == errSecSuccess && length == 6 && data && memcmp(data, "secret", 6) == 0,
		"SecKeychainFindGenericPassword finds the item through the search list: %d", (int)st);

	st = find(CFSTR("darling-search-list-missing"), NULL);
	expect(st == errSecItemNotFound, "an item that is not there is errSecItemNotFound: %d", (int)st);

	if (oldList)
		SecKeychainSetSearchList(oldList);
	SecKeychainDelete(kc);
	printf("%s\n", g_failures ? "FAIL" : "PASS");
	return g_failures ? 1 : 0;
}
