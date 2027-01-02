#include <HIToolbox/TextInputSources.h>
#include <CoreFoundation/CoreFoundation.h>
#include <pthread.h>
#include <stdlib.h>

static pthread_mutex_t g_keyboardLock = PTHREAD_MUTEX_INITIALIZER;
static TISInputSourceRef g_lastKeyboardLayout = NULL;

TISInputSourceRef TISCopyCurrentKeyboardInputSource(void)
{
	return TISCopyCurrentKeyboardLayoutInputSource();
}

// The keyboard layout belongs to the window-system backend in CoreGraphics (which sits below
// HIToolbox): a dictionary with the "data" ('uchr'), "name" and "fullName" of the current layout,
// or NULL when the backend has none.
extern CFDictionaryRef _CGSCopyCurrentKeyboardLayoutInfo(void);
static CFDictionaryRef copyBackendKeyboardLayout(void)
{
	return _CGSCopyCurrentKeyboardLayoutInfo();
}

// The value of the key in the dictionary if it is of the type, or NULL
static CFTypeRef valueOfType(CFDictionaryRef dict, CFStringRef key, CFTypeID type)
{
	CFTypeRef value = CFDictionaryGetValue(dict, key);
	return (value && CFGetTypeID(value) == type) ? value : NULL;
}

TISInputSourceRef TISCopyCurrentKeyboardLayoutInputSource(void)
{
	CFDictionaryRef info = copyBackendKeyboardLayout();
	if (!info)
		return NULL;

	CFDataRef data = (CFDataRef) CFDictionaryGetValue(info, CFSTR("data"));
	if (!data)
	{
		CFRelease(info);
		return NULL;
	}

	pthread_mutex_lock(&g_keyboardLock);
	if (g_lastKeyboardLayout != NULL)
	{
		CFDataRef lastData = (CFDataRef) CFDictionaryGetValue((CFDictionaryRef) g_lastKeyboardLayout, kTISPropertyUnicodeKeyLayoutData);
		if (lastData && CFEqual(lastData, data))
		{
			TISInputSourceRef rv = (TISInputSourceRef) CFRetain((CFDictionaryRef) g_lastKeyboardLayout);
			pthread_mutex_unlock(&g_keyboardLock);
			CFRelease(info);
			return rv;
		}
	}
	pthread_mutex_unlock(&g_keyboardLock);

	CFStringRef name = (CFStringRef) valueOfType(info, CFSTR("name"), CFStringGetTypeID());
	CFStringRef fullName = (CFStringRef) valueOfType(info, CFSTR("fullName"), CFStringGetTypeID());
	CFStringRef sourceID = name ? CFStringCreateWithFormat(NULL, NULL, CFSTR("com.apple.keylayout.%@"), name)
		: CFRetain(CFSTR("com.apple.keylayout.US"));
	const void* english = CFSTR("en");
	CFArrayRef languages = CFArrayCreate(NULL, &english, 1, &kCFTypeArrayCallBacks);

	const void* keys[] = {
		kTISPropertyInputSourceID,
		kTISPropertyLocalizedName,
		kTISPropertyInputSourceLanguages,
		kTISPropertyUnicodeKeyLayoutData,
		kTISPropertyInputSourceCategory,
		kTISPropertyInputSourceType,
		kTISPropertyInputSourceIsASCIICapable,
		kTISPropertyInputSourceIsSelectable,
		kTISPropertyInputSourceIsSelectCapable,
		kTISPropertyInputSourceIsEnabled,
		kTISPropertyInputSourceIsSelected,
		kTISPropertyInputSourceIsEnableCapable,
	};
	const void* values[] = {
		sourceID,
		fullName ? fullName : (name ? name : CFSTR("U.S.")),
		languages,
		data,
		kTISCategoryKeyboardInputSource,
		kTISTypeKeyboardLayout,
		kCFBooleanTrue,
		kCFBooleanTrue,
		kCFBooleanTrue,
		kCFBooleanTrue,
		kCFBooleanTrue,
		kCFBooleanTrue,
	};
	CFDictionaryRef dict = CFDictionaryCreate(NULL, keys, values, sizeof(keys) / sizeof(keys[0]),
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

	CFRelease(sourceID);
	CFRelease(languages);
	CFRelease(info);
	if (!dict)
		return NULL;

	pthread_mutex_lock(&g_keyboardLock);

	if (g_lastKeyboardLayout)
		CFRelease(g_lastKeyboardLayout);

	g_lastKeyboardLayout = (TISInputSourceRef) CFRetain(dict);

	pthread_mutex_unlock(&g_keyboardLock);

	return (TISInputSourceRef) dict;
}

void* TISGetInputSourceProperty(TISInputSourceRef inputSourceRef, CFStringRef key)
{
	if (!inputSourceRef || !key)
		return NULL;
	return (void*) CFDictionaryGetValue((CFDictionaryRef)inputSourceRef, key);
}

CFTypeID TISInputSourceGetTypeID(void)
{
	return CFDictionaryGetTypeID();
}

struct FilterMatch
{
	CFDictionaryRef source;
	bool matches;
};

// Only sources that have every requested property, with an equal value, match. A source without the property does
// not.
static void matchFilterEntry(const void* key, const void* filterValue, void* context)
{
	struct FilterMatch* match = context;
	const void* sourceValue = CFDictionaryGetValue(match->source, key);

	if (!sourceValue || !CFEqual(filterValue, sourceValue))
		match->matches = false;
}

CFArrayRef TISCreateInputSourceList(CFDictionaryRef properties, Boolean includeAllInstalled)
{
	TISInputSourceRef current = TISCopyCurrentKeyboardLayoutInputSource();
	if (!current)
		return CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);

	if (properties)
	{
		struct FilterMatch match = { (CFDictionaryRef) current, true };

		CFDictionaryApplyFunction(properties, matchFilterEntry, &match);
		if (!match.matches)
		{
			CFRelease(current);
			return CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
		}
	}

	const void* item = current;
	CFArrayRef list = CFArrayCreate(NULL, &item, 1, &kCFTypeArrayCallBacks);
	CFRelease(current);
	return list;
}

CFArrayRef TISCreateASCIICapableInputSourceList(void)
{
	// The enabled keyboard input sources that can type ASCII.
	const void* keys[] = { kTISPropertyInputSourceCategory, kTISPropertyInputSourceIsASCIICapable };
	const void* values[] = { kTISCategoryKeyboardInputSource, kCFBooleanTrue };
	CFDictionaryRef filter = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

	CFArrayRef list = TISCreateInputSourceList(filter, false);
	CFRelease(filter);
	return list;
}

TISInputSourceRef TISCopyCurrentASCIICapableKeyboardInputSource(void)
{
	return TISCopyCurrentKeyboardLayoutInputSource();
}

TISInputSourceRef TISCopyCurrentASCIICapableKeyboardLayoutInputSource(void)
{
	return TISCopyCurrentKeyboardLayoutInputSource();
}

// Darling has no input methods, so no input method can override the keyboard layout: NULL, which
// is also the documented result when there is no override.
TISInputSourceRef TISCopyInputMethodKeyboardLayoutOverride(void)
{
	return NULL;
}

TISInputSourceRef TISCopyInputSourceForLanguage(CFStringRef language)
{
	return TISCopyCurrentKeyboardLayoutInputSource();
}

OSStatus TISSelectInputSource(TISInputSourceRef inputSource)
{
	return noErr;
}

OSStatus TISEnableInputSource(TISInputSourceRef inputSource)
{
	return noErr;
}

OSStatus TISDisableInputSource(TISInputSourceRef inputSource)
{
	return noErr;
}

OSStatus TISRegisterInputSource(CFURLRef location)
{
	return noErr;
}

OSStatus TISDeregisterInputSource(TISInputSourceRef inputSource)
{
	return noErr;
}

// CarbonCore's keyboard-layout provider (for the KCHR cache of GetScriptManagerVariable): the
// 'uchr' data of the current keyboard layout, retained, or NULL.
extern void CarbonCoreSetKeyboardLayoutProvider(CFDataRef (*provider)(void));

static CFDataRef copyCurrentLayoutData(void)
{
	TISInputSourceRef source = TISCopyCurrentKeyboardLayoutInputSource();
	if (!source)
		return NULL;
	CFDataRef data = (CFDataRef) TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData);
	if (data)
		CFRetain(data);
	CFRelease(source);
	return data;
}

__attribute__((constructor))
static void registerKeyboardLayoutProvider(void)
{
	CarbonCoreSetKeyboardLayoutProvider(copyCurrentLayoutData);
}

// Stub: private function that programs import by name. Its parameters are not established; it returns NULL.
// Test: tests/carbon-private-text-input-symbols.c
void* _CreateInputModeArrayForInputMethodInUIOrder(void)
{
	return NULL;
}
