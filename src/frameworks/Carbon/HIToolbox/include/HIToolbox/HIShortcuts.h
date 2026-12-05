#ifndef HITOOLBOX_HISHORTCUTS_H
#define HITOOLBOX_HISHORTCUTS_H

#include <CoreFoundation/CoreFoundation.h>
#include "CoreServices/MacTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exported by HIToolbox on macOS but not declared in the public SDK headers. Keys of the dictionaries in the array that
   CopySymbolicHotKeys returns: the virtual key code and the modifier mask (CFNumbers) and whether the shortcut is enabled
   (CFBoolean). */
extern const CFStringRef kHISymbolicHotKeyCode;
extern const CFStringRef kHISymbolicHotKeyModifiers;
extern const CFStringRef kHISymbolicHotKeyEnabled;

/* Returns in *outHotKeyArray a new CFArray (the caller releases it) of the system-wide symbolic hot keys, the shortcuts that the
   system itself handles, such as Spotlight search or screenshots. */
extern OSStatus CopySymbolicHotKeys(CFArrayRef *outHotKeyArray);

/* Parameters to PushSymbolicHotKeyMode (CarbonEvents.h in the macOS SDK, Mac OS X 10.4 and later). */
enum {
	kHIHotKeyModeAllEnabled = 0,
	kHIHotKeyModeAllDisabled = (1 << 0),
	kHIHotKeyModeAllDisabledExceptUniversalAccess = (1 << 1)
};

/* The stack of symbolic hotkey mode requests: push a mode (returns the token to pop it with), pop a request, and the mode at
   the top of the stack (0, all enabled, when it is empty). */
extern void *PushSymbolicHotKeyMode(OptionBits inOptions);
extern void PopSymbolicHotKeyMode(void *inToken);
extern OptionBits GetSymbolicHotKeyMode(void);

#ifdef __cplusplus
}
#endif

#endif
