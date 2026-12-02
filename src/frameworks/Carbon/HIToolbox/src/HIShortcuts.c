#include <HIToolbox/HIShortcuts.h>
#include <CarbonCore/MacErrors.h>

/* Observed on macOS 26.7.3 and Mac OS X 10.14.4 (identical on both): the values of the three keys are the names of the constants. */
const CFStringRef kHISymbolicHotKeyCode = CFSTR("kHISymbolicHotKeyCode");
const CFStringRef kHISymbolicHotKeyModifiers = CFSTR("kHISymbolicHotKeyModifiers");
const CFStringRef kHISymbolicHotKeyEnabled = CFSTR("kHISymbolicHotKeyEnabled");

/* On macOS the array holds one dictionary for each system-wide shortcut of the keyboard preferences (about 150 on Mac OS X 10.14.4,
   about 230 on 26.7.3), each with the virtual key code and the Carbon modifier mask as CFNumbers and an enabled CFBoolean, and
   the call returns noErr. Darling reserves no system-wide shortcuts (none of those shortcuts is handled by it), so the array is
   empty: a caller that looks for a conflict of a shortcut it is about to register finds none, which is the truth here. A NULL
   output pointer returns paramErr (the call crashes on Mac OS X 10.14.4). Test: hitoolbox_symbolic_hotkeys. */
OSStatus CopySymbolicHotKeys(CFArrayRef *outHotKeyArray)
{
	if (outHotKeyArray == NULL)
		return paramErr;

	*outHotKeyArray = CFArrayCreate(kCFAllocatorDefault, NULL, 0, &kCFTypeArrayCallBacks);
	return *outHotKeyArray != NULL ? noErr : memFullErr;
}
