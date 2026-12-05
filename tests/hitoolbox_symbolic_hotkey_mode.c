// Copyright (C) 2026 Lubos Dolezel
//
// PushSymbolicHotKeyMode, PopSymbolicHotKeyMode and GetSymbolicHotKeyMode (Carbon, HIToolbox): the stack of symbolic hotkey mode
// requests documented in the SDK's CarbonEvents.h. A push returns a token; the most recently pushed request that is still on the
// stack is the current mode; a pop removes its request wherever it is in the stack; with no request the mode is zero (all enabled).
// The sequence below gives the same results on Mac OS X 10.14.4 (x86_64 and i386) and macOS 26.7.3, including a mode with bits
// outside the documented ones, which is returned as pushed. The test runs on a Mac as well.
// Build: clang -framework Carbon hitoolbox_symbolic_hotkey_mode.c
#include <Carbon/Carbon.h>
#if __has_include(<HIToolbox/HIShortcuts.h>)
#include <HIToolbox/HIShortcuts.h>
#endif
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void)
{
	CHECK(kHIHotKeyModeAllEnabled == 0 && kHIHotKeyModeAllDisabled == 1 && kHIHotKeyModeAllDisabledExceptUniversalAccess == 2);
	CHECK(GetSymbolicHotKeyMode() == kHIHotKeyModeAllEnabled);

	void *disabled = PushSymbolicHotKeyMode(kHIHotKeyModeAllDisabled);
	CHECK(disabled != NULL);
	CHECK(GetSymbolicHotKeyMode() == kHIHotKeyModeAllDisabled);

	void *universal = PushSymbolicHotKeyMode(kHIHotKeyModeAllDisabledExceptUniversalAccess);
	CHECK(universal != NULL && universal != disabled);
	CHECK(GetSymbolicHotKeyMode() == kHIHotKeyModeAllDisabledExceptUniversalAccess);

	void *other = PushSymbolicHotKeyMode(0x10);
	CHECK(other != NULL && other != disabled && other != universal);
	CHECK(GetSymbolicHotKeyMode() == 0x10);

	// Popping a request below the top leaves the current mode alone.
	PopSymbolicHotKeyMode(universal);
	CHECK(GetSymbolicHotKeyMode() == 0x10);

	// Popping the top falls back to the next request still on the stack, not to the one popped earlier.
	PopSymbolicHotKeyMode(other);
	CHECK(GetSymbolicHotKeyMode() == kHIHotKeyModeAllDisabled);

	PopSymbolicHotKeyMode(disabled);
	CHECK(GetSymbolicHotKeyMode() == kHIHotKeyModeAllEnabled);

	// Pushing "all enabled" is a request of its own: it gets a token and the mode stays zero.
	void *enabled = PushSymbolicHotKeyMode(kHIHotKeyModeAllEnabled);
	CHECK(enabled != NULL);
	CHECK(GetSymbolicHotKeyMode() == kHIHotKeyModeAllEnabled);
	PopSymbolicHotKeyMode(enabled);
	CHECK(GetSymbolicHotKeyMode() == kHIHotKeyModeAllEnabled);

	if (failures) return 1;
	printf("PASS\n");
	return 0;
}
