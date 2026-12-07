#include <HIToolbox/HIShortcuts.h>
#include <CarbonCore/MacErrors.h>
#include <pthread.h>
#include <stdlib.h>

/* Observed on macOS 26.7.3 and Mac OS X 10.14.4 (identical on both): the values of the three keys are the names of the constants. */
const CFStringRef kHISymbolicHotKeyCode = CFSTR("kHISymbolicHotKeyCode");
const CFStringRef kHISymbolicHotKeyModifiers = CFSTR("kHISymbolicHotKeyModifiers");
const CFStringRef kHISymbolicHotKeyEnabled = CFSTR("kHISymbolicHotKeyEnabled");

/* On macOS the array holds one dictionary for each system-wide shortcut of the keyboard preferences, each with the virtual key
   code and the Carbon modifier mask as CFNumbers (kCFNumberSInt32Type) and an enabled CFBoolean, and the call returns noErr.
   Darling reserves no system-wide shortcuts (none of those shortcuts is handled by it). A NULL output pointer returns paramErr
   (the call crashes on Mac OS X 10.14.4).

   QUIRK: the array is never empty. The documentation says no entry can be matched to a particular shortcut, but the array
   always has well over a hundred entries on macOS, and callers read entries at fixed indexes without checking the count.
   Black-box observation (tier 2): 155 entries on Mac OS X 10.14.4 (x86_64 and i386), 229 on macOS 26.7.3; a shortcut with no
   key has key code 0xffff and modifiers 0 on both. Darling returns SYMBOLIC_HOTKEY_COUNT entries, more than either version,
   so every index that is valid on macOS is valid here, and each entry is a disabled shortcut with no key, so a caller finds
   no shortcut to avoid or conflict with. Test: hitoolbox_symbolic_hotkeys. */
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

/* The symbolic hotkey mode stack, as the SDK's CarbonEvents.h documents it: PushSymbolicHotKeyMode pushes a request and returns a
   token, PopSymbolicHotKeyMode removes that request wherever it is in the stack, GetSymbolicHotKeyMode returns the request at the
   top (zero when the stack is empty). Observed the same on Mac OS X 10.14.4 (x86_64, i386) and macOS 26.7.3: the mode is returned
   as pushed (also bits outside the documented ones), popping a request below the top leaves the mode unchanged. The requests
   change no shortcut here, as Darling handles none of the system-wide ones (CopySymbolicHotKeys); macOS likewise keeps the stack
   without changing the shortcuts when access for assistive devices is off. The header calls the three not thread safe; they
   take a lock all the same. Test: hitoolbox_symbolic_hotkey_mode. */
struct symbolic_hotkey_request
{
	struct symbolic_hotkey_request *below;
	OptionBits mode;
};

static struct symbolic_hotkey_request *symbolic_hotkey_top;
static pthread_mutex_t symbolic_hotkey_lock = PTHREAD_MUTEX_INITIALIZER;

void *PushSymbolicHotKeyMode(OptionBits inOptions)
{
	struct symbolic_hotkey_request *request = malloc(sizeof(*request));

	if (request == NULL)
		return NULL;
	request->mode = inOptions;
	pthread_mutex_lock(&symbolic_hotkey_lock);
	request->below = symbolic_hotkey_top;
	symbolic_hotkey_top = request;
	pthread_mutex_unlock(&symbolic_hotkey_lock);
	return request;
}

void PopSymbolicHotKeyMode(void *inToken)
{
	pthread_mutex_lock(&symbolic_hotkey_lock);
	for (struct symbolic_hotkey_request **link = &symbolic_hotkey_top; *link != NULL; link = &(*link)->below) {
		if (*link == inToken) {
			*link = (*link)->below;
			free(inToken);
			break;
		}
	}
	pthread_mutex_unlock(&symbolic_hotkey_lock);
}

OptionBits GetSymbolicHotKeyMode(void)
{
	OptionBits mode;

	pthread_mutex_lock(&symbolic_hotkey_lock);
	mode = symbolic_hotkey_top != NULL ? symbolic_hotkey_top->mode : kHIHotKeyModeAllEnabled;
	pthread_mutex_unlock(&symbolic_hotkey_lock);
	return mode;
}
