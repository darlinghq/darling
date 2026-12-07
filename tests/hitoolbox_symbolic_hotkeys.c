// Copyright (C) 2026 Lubos Dolezel
//
// CopySymbolicHotKeys (Carbon, HIToolbox): the system-wide symbolic hot keys. Observed on macOS 26.7.3 and Mac OS X 10.14.4: it
// returns noErr and a new array that the caller releases; every element is a dictionary of three entries, kHISymbolicHotKeyCode and
// kHISymbolicHotKeyModifiers (CFNumbers) and kHISymbolicHotKeyEnabled (CFBoolean); the key constants are strings equal to their
// names. The array is never empty on macOS (155 entries on Mac OS X 10.14.4, 229 on macOS 26.7.3) and callers read entries at fixed
// indexes; a shortcut with no key has key code 0xffff and modifiers 0. On Darling no system-wide shortcut is reserved. QUIRK test
// (see the QUIRK comment at CopySymbolicHotKeys): Darling's array has at least as many entries as either macOS version, each a
// disabled shortcut with no key. The NULL argument check is Darling's paramErr (the call crashes on Mac OS X 10.14.4), so this
// test is not meant for a Mac.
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
	CHECK(CFArrayGetCount(keys) >= 229);   // QUIRK: never empty; macOS: 155 (10.14.4), 229 (26.7.3)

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

		// Darling: a disabled shortcut with no key (key code 0xffff and modifiers 0, as macOS reports a shortcut with no key).
		SInt32 code = 0, modifiers = -1;
		CHECK(CFNumberGetValue(CFDictionaryGetValue(entry, kHISymbolicHotKeyCode), kCFNumberSInt32Type, &code) && code == 0xffff);
		CHECK(CFNumberGetValue(CFDictionaryGetValue(entry, kHISymbolicHotKeyModifiers), kCFNumberSInt32Type, &modifiers)
			&& modifiers == 0);
		CHECK(CFDictionaryGetValue(entry, kHISymbolicHotKeyEnabled) == kCFBooleanFalse);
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
