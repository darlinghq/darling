// Copyright (C) 2026 Lubos Dolezel
//
// CopySymbolicHotKeys (Carbon, HIToolbox): the system-wide symbolic hot keys. Observed on macOS 26.7.3 and Mac OS X 10.14.4: it
// returns noErr and a new array that the caller releases; every element is a dictionary of three entries, kHISymbolicHotKeyCode and
// kHISymbolicHotKeyModifiers (CFNumbers) and kHISymbolicHotKeyEnabled (CFBoolean); the key constants are strings equal to their
// names. On Darling no system-wide shortcut is reserved: the array holds 256 disabled shortcuts, enough for callers that index
// it at fixed positions (WoW's client reads element 135). The NULL argument check is Darling's paramErr (the call crashes on Mac OS X 10.14.4), so this test is not meant for a Mac.
// Build: clang -framework Carbon -framework CoreFoundation hitoolbox_symbolic_hotkeys.c
#include <Carbon/Carbon.h>
#include <HIToolbox/HIShortcuts.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void)
{
	CFArrayRef keys = NULL;
	OSStatus status = CopySymbolicHotKeys(&keys);
	CHECK(status == noErr);
	CHECK(keys != NULL);
	CHECK(CFGetTypeID(keys) == CFArrayGetTypeID());
	CHECK(CFArrayGetCount(keys) > 135);   // Darling: 256; macOS about 150 (10.14.4) to 230 (26.7.3)

	for (CFIndex i = 0; i < CFArrayGetCount(keys); i++) {
		CFDictionaryRef entry = CFArrayGetValueAtIndex(keys, i);
		CHECK(CFGetTypeID(entry) == CFDictionaryGetTypeID());
		CHECK(CFDictionaryContainsKey(entry, kHISymbolicHotKeyCode));
		CHECK(CFDictionaryContainsKey(entry, kHISymbolicHotKeyModifiers));
		CHECK(CFDictionaryContainsKey(entry, kHISymbolicHotKeyEnabled));
		CHECK(CFDictionaryGetCount(entry) == 3);
		CHECK(CFGetTypeID(CFDictionaryGetValue(entry, kHISymbolicHotKeyCode)) == CFNumberGetTypeID());
		CHECK(CFGetTypeID(CFDictionaryGetValue(entry, kHISymbolicHotKeyModifiers)) == CFNumberGetTypeID());
		CHECK(CFGetTypeID(CFDictionaryGetValue(entry, kHISymbolicHotKeyEnabled)) == CFBooleanGetTypeID());
	}

	CHECK(kHISymbolicHotKeyCode != NULL && kHISymbolicHotKeyModifiers != NULL && kHISymbolicHotKeyEnabled != NULL);
	CHECK(CFStringCompare(kHISymbolicHotKeyCode, CFSTR("kHISymbolicHotKeyCode"), 0) == kCFCompareEqualTo);
	CHECK(CFStringCompare(kHISymbolicHotKeyModifiers, CFSTR("kHISymbolicHotKeyModifiers"), 0) == kCFCompareEqualTo);
	CHECK(CFStringCompare(kHISymbolicHotKeyEnabled, CFSTR("kHISymbolicHotKeyEnabled"), 0) == kCFCompareEqualTo);

	CFArrayRef second = NULL;
	CHECK(CopySymbolicHotKeys(&second) == noErr && second != NULL);
	if (second != NULL)
		CFRelease(second);
	CFRelease(keys);
	CHECK(CopySymbolicHotKeys(NULL) != noErr);   // Darling: paramErr (the call crashes on Mac OS X 10.14.4)

	if (failures) return 1;
	printf("PASS\n");
	return 0;
}
