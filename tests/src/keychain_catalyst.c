// Copyright (C) 2026 Lubos Dolezel
//
/* A Mac Catalyst process uses the data protection keychain for every SecItem
 * call (Apple TN3137); a macOS process uses the file keychain unless it asks.
 * Build once for x86_64-apple-macos and once for x86_64-apple-ios14.0-macabi,
 * sign ad hoc and without entitlements: the data protection keychain then
 * refuses the calls with errSecMissingEntitlement, as on macOS 26.7.3. */
#include <Security/Security.h>
#include <TargetConditionals.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static int failures;

int main(void)
{
	const void *keys[] = { kSecClass, kSecAttrService, kSecAttrAccount, kSecValueData };
	CFDataRef data = CFDataCreate(NULL, (const UInt8 *)"x", 1);
	const void *values[] = { kSecClassGenericPassword, CFSTR("org.darlinghq.test.catalyst"), CFSTR("a"), data };
	CFDictionaryRef item = CFDictionaryCreate(NULL, keys, values, 4, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionaryRef query = CFDictionaryCreate(NULL, keys, values, 3, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	OSStatus added = SecItemAdd(item, NULL);
	OSStatus found = SecItemCopyMatching(query, NULL);
#if TARGET_OS_MACCATALYST || defined(TEST_AS_CATALYST)
	printf("catalyst add %d copy %d\n", (int)added, (int)found);
	CHECK(added == errSecMissingEntitlement);
	/* macOS finds nothing, Darling's secd refuses the query too. */
	CHECK(found == errSecItemNotFound || found == errSecMissingEntitlement);
#else
	printf("macos add %d copy %d\n", (int)added, (int)found);
	CHECK(added == errSecSuccess);
	CHECK(found == errSecSuccess);
	CHECK(SecItemDelete(query) == errSecSuccess);
#endif
	if (added == errSecSuccess)
		SecItemDelete(query);
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
