#include <HIToolbox/HIShortcuts.h>
#include <CarbonCore/MacErrors.h>

/* Observed on macOS 26.7.3 and Mac OS X 10.14.4 (identical on both): the values of the three keys are the names of the constants. */
const CFStringRef kHISymbolicHotKeyCode = CFSTR("kHISymbolicHotKeyCode");
const CFStringRef kHISymbolicHotKeyModifiers = CFSTR("kHISymbolicHotKeyModifiers");
const CFStringRef kHISymbolicHotKeyEnabled = CFSTR("kHISymbolicHotKeyEnabled");

/* On macOS the array holds one dictionary for each system-wide shortcut of the keyboard preferences (about 150 on Mac OS X 10.14.4,
   about 230 on 26.7.3), each with the virtual key code and the Carbon modifier mask as CFNumbers and an enabled CFBoolean, and
   the call returns noErr. Darling reserves no system-wide shortcuts (none of those shortcuts is handled by it). Callers index the
   array at fixed positions without checking its count (WoW's client reads elements 1, 2, 46, 47 and 135), which CoreFoundation
   on macOS would stop on if they were out of range, so the array is not empty: 256 elements (my choice, more than macOS has), each
   a disabled shortcut with no key (key code 0xffff and no modifiers, my choice), so a caller finds no shortcut to work around or
   conflict with, which is the truth here. A NULL output pointer returns paramErr (the call crashes on Mac OS X 10.14.4). Test:
   hitoolbox_symbolic_hotkeys. */
#define SYMBOLIC_HOTKEY_COUNT 256

OSStatus CopySymbolicHotKeys(CFArrayRef *outHotKeyArray)
{
	if (outHotKeyArray == NULL)
		return paramErr;

	*outHotKeyArray = NULL;
	const SInt32 no_key = 0xffff, no_modifiers = 0;
	CFNumberRef code = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &no_key);
	CFNumberRef modifiers = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &no_modifiers);
	CFDictionaryRef disabled = NULL;
	if (code != NULL && modifiers != NULL) {
		const void *keys[] = { kHISymbolicHotKeyCode, kHISymbolicHotKeyModifiers, kHISymbolicHotKeyEnabled };
		const void *values[] = { code, modifiers, kCFBooleanFalse };
		disabled = CFDictionaryCreate(kCFAllocatorDefault, keys, values, 3, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
	}
	if (disabled != NULL) {
		const void *elements[SYMBOLIC_HOTKEY_COUNT];
		for (int i = 0; i < SYMBOLIC_HOTKEY_COUNT; i++)
			elements[i] = disabled;
		*outHotKeyArray = CFArrayCreate(kCFAllocatorDefault, elements, SYMBOLIC_HOTKEY_COUNT, &kCFTypeArrayCallBacks);
	}
	if (code != NULL)
		CFRelease(code);
	if (modifiers != NULL)
		CFRelease(modifiers);
	if (disabled != NULL)
		CFRelease(disabled);
	return *outHotKeyArray != NULL ? noErr : memFullErr;
}
