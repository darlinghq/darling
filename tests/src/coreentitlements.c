/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "../../src/libCoreEntitlements/core-entitlements.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
	if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); exit(1); } \
} while (0)

static CFDictionaryRef make_dictionary(CFStringRef identifier, CFBooleanRef debug) {
	const void* keys[] = { CFSTR("get-task-allow"), CFSTR("keychain-access-groups"), CFSTR("application-identifier") };
	const void* groups[] = { identifier };
	CFArrayRef array = CFArrayCreate(NULL, groups, 1, &kCFTypeArrayCallBacks);
	const void* values[] = { debug, array, identifier };
	CFDictionaryRef result = CFDictionaryCreate(NULL, keys, values, 3,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(array);
	return result;
}

static CFDataRef serialize(CFDictionaryRef entitlements) {
	CFDataRef der = NULL;
	CHECK(CESerializeCFDictionary(CECRuntime, entitlements, &der) == kCENoError && der);
	return der;
}

static CEQueryContext_t context_from(CFDataRef der) {
	CEQueryContext_t context = NULL;
	CHECK(CEManagedContextFromCFData(CECRuntime, der, &context) == kCENoError && context);
	return context;
}

static bool equals_hex(CFDataRef data, const char* hex) {
	static const char digits[] = "0123456789abcdef";
	size_t length = (size_t)CFDataGetLength(data);
	const UInt8* bytes = CFDataGetBytePtr(data);
	if (strlen(hex) != length * 2) {
		return false;
	}
	for (size_t i = 0; i < length; ++i) {
		if (hex[i * 2] != digits[bytes[i] >> 4] || hex[i * 2 + 1] != digits[bytes[i] & 15]) {
			return false;
		}
	}
	return true;
}

static void test_lifecycle_and_subset(void) {
	/* Synthetic reference vectors from the macOS 26.7.3 public caller probe. */
	static const char app_hex[] =
		"708187020101b0818130330c166170706c69636174696f6e2d6964656e746966696572"
		"0c1944454d4f3132333435362e6578616d706c652e73616d706c65"
		"30130c0e6765742d7461736b2d616c6c6f77010100"
		"30350c166b6579636861696e2d6163636573732d67726f757073301b"
		"0c1944454d4f3132333435362e6578616d706c652e73616d706c65";
	CFDictionaryRef app = make_dictionary(CFSTR("DEMO123456.example.sample"), kCFBooleanFalse);
	CFDictionaryRef profile = make_dictionary(CFSTR("DEMO123456.*"), kCFBooleanFalse);
	CFDictionaryRef debug = make_dictionary(CFSTR("DEMO123456.*"), kCFBooleanTrue);
	CFDictionaryRef empty = CFDictionaryCreate(NULL, NULL, NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

	CFDataRef app_data = serialize(app);
	CHECK(equals_hex(app_data, app_hex));
	CFDataRef empty_data = serialize(empty);
	CHECK(equals_hex(empty_data, "7005020101b000"));
	CFMutableDataRef mutable_data = CFDataCreateMutableCopy(NULL, 0, app_data);
	CEQueryContext_t a = context_from(mutable_data);
	CFDataSetLength(mutable_data, 0);
	CEQueryContext_t invalid = a;
	CHECK(CEManagedContextFromCFData(CECRuntime, mutable_data, &invalid) != kCENoError && !invalid);
	CFRelease(mutable_data);

	CFDataRef profile_data = serialize(profile);
	CEQueryContext_t p = context_from(profile_data);
	CFRelease(profile_data);
	CFDataRef debug_data = serialize(debug);
	CEQueryContext_t d = context_from(debug_data);
	CFRelease(debug_data);
	CEQueryContext_t e = context_from(empty_data);
	CFRelease(empty_data);
	CFRelease(app_data);

	CHECK(CEContextIsSubset(a, a) == kCENoError);
	CHECK(CEContextIsSubset(a, p) == kCENoError);
	CHECK(CEContextIsSubset(p, a) != kCENoError);
	CHECK(CEContextIsSubset(a, d) != kCENoError);
	CHECK(CEContextIsSubset(e, p) == kCENoError);
	CHECK(CEContextIsSubset(a, e) != kCENoError);
	CHECK(CEContextIsSubset(NULL, p) != kCENoError);
	CHECK(CEReleaseManagedContext(&a) == kCENoError && !a);
	CHECK(CEReleaseManagedContext(&p) == kCENoError && !p);
	CHECK(CEReleaseManagedContext(&d) == kCENoError && !d);
	CHECK(CEReleaseManagedContext(&e) == kCENoError && !e);

	CFRelease(empty);
	CFRelease(debug);
	CFRelease(profile);
	CFRelease(app);
}

static void test_unsupported_values(void) {
	CFMutableDictionaryRef dictionary = CFDictionaryCreateMutable(NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDataRef output = serialize(dictionary);
	CFDataRef bytes = output;
	CFDictionarySetValue(dictionary, CFSTR("data"), bytes);
	CHECK(CESerializeCFDictionary(CECRuntime, dictionary, &output) != kCENoError && !output);
	CFDictionaryRemoveAllValues(dictionary);
	CFRelease(bytes);

	double fractional = 1.5;
	CFNumberRef real = CFNumberCreate(NULL, kCFNumberDoubleType, &fractional);
	CFDictionarySetValue(dictionary, CFSTR("real"), real);
	output = serialize(dictionary);
	CHECK(equals_hex(output, "7010020101b00b30090c047265616c020101"));
	CFRelease(output);
	output = NULL;
	CFDictionaryRemoveAllValues(dictionary);
	CFRelease(real);

	static const UInt8 wide_xml[] =
		"<plist version=\"1.0\"><dict><key>wide</key><integer>18446744073709551615</integer></dict></plist>";
	CFDataRef plist_data = CFDataCreate(NULL, wide_xml, sizeof(wide_xml) - 1);
	CFPropertyListRef plist = CFPropertyListCreateWithData(NULL, plist_data, kCFPropertyListImmutable, NULL, NULL);
	if (plist) {
		CHECK(CESerializeCFDictionary(CECRuntime, (CFDictionaryRef)plist, &output) != kCENoError && !output);
		CFRelease(plist);
	}
	CFRelease(plist_data);

	CFMutableArrayRef cycle = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	CFArrayAppendValue(cycle, cycle);
	CFDictionarySetValue(dictionary, CFSTR("cycle"), cycle);
	CHECK(CESerializeCFDictionary(CECRuntime, dictionary, &output) != kCENoError && !output);
	CFArrayRemoveAllValues(cycle);
	CFRelease(cycle);
	CFRelease(dictionary);

	CHECK(CESerializeCFDictionary(NULL, NULL, &output) != kCENoError && !output);
	CHECK(CEReleaseManagedContext(NULL) != kCENoError);
}

int main(void) {
	CHECK(CECRuntime && kCENoError);
	test_lifecycle_and_subset();
	test_unsupported_values();
	puts("PASS: CoreEntitlements serialization, context lifecycle and profile comparison");
	return 0;
}
