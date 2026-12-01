#include <HIToolbox/HIShortcuts.h>
#include <CarbonCore/MacErrors.h>

/* GUESS (not confirmed on a Mac): the values of the keys are the names of the constants, as with the other HIToolbox keys. */
const CFStringRef kHISymbolicHotKeyCode = CFSTR("kHISymbolicHotKeyCode");
const CFStringRef kHISymbolicHotKeyModifiers = CFSTR("kHISymbolicHotKeyModifiers");
const CFStringRef kHISymbolicHotKeyEnabled = CFSTR("kHISymbolicHotKeyEnabled");

/* Darling has no system-wide shortcuts of its own: no symbolic hot key is reserved, so the list is empty (GUESS that an empty list is
   what a caller that checks a shortcut for conflicts should see). */
OSStatus CopySymbolicHotKeys(CFArrayRef *outHotKeyArray)
{
	if (outHotKeyArray == NULL)
		return paramErr;

	*outHotKeyArray = CFArrayCreate(kCFAllocatorDefault, NULL, 0, &kCFTypeArrayCallBacks);
	return *outHotKeyArray != NULL ? noErr : memFullErr;
}
