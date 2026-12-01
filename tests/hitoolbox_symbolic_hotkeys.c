// Copyright (C) 2026 Lubos Dolezel
//
// CopySymbolicHotKeys (Carbon, HIToolbox): the system-wide symbolic hot keys. The documented part: it returns a new array that the
// caller releases and noErr; each element is a dictionary with kHISymbolicHotKeyCode, kHISymbolicHotKeyModifiers and
// kHISymbolicHotKeyEnabled. GUESS (see HIShortcuts.c): on Darling the array is empty. The test only requires the documented shape,
// so the same file also passes on a Mac, where the array holds the system's shortcuts.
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

	for (CFIndex i = 0; i < CFArrayGetCount(keys); i++) {
		CFDictionaryRef entry = CFArrayGetValueAtIndex(keys, i);
		CHECK(CFGetTypeID(entry) == CFDictionaryGetTypeID());
		CHECK(CFDictionaryContainsKey(entry, kHISymbolicHotKeyCode));
		CHECK(CFDictionaryContainsKey(entry, kHISymbolicHotKeyModifiers));
		CHECK(CFDictionaryContainsKey(entry, kHISymbolicHotKeyEnabled));
	}
	CFRelease(keys);

	CHECK(kHISymbolicHotKeyCode != NULL && kHISymbolicHotKeyModifiers != NULL && kHISymbolicHotKeyEnabled != NULL);
	CHECK(CopySymbolicHotKeys(NULL) != noErr);

	if (failures) return 1;
	printf("PASS\n");
	return 0;
}
