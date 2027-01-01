#include <HIToolbox/Keyboards.h>
#include <HIToolbox/TextInputSources.h>
#include <CarbonCore/MacErrors.h>
#include <pthread.h>
#include <stdlib.h>

PhysicalKeyboardLayoutType KBGetLayoutType(SInt16 iKeyboardType)
{
	// We behave like ANSI
	return kKeyboardANSI;
}

#if !__LP64__
struct OpaqueKeyboardLayoutRef
{
	OpaqueKeyboardLayoutRef* next;
	TISInputSourceRef source;
};

static pthread_mutex_t g_layoutLock = PTHREAD_MUTEX_INITIALIZER;
static OpaqueKeyboardLayoutRef* g_layouts;

static TISInputSourceRef sourceOf(KeyboardLayoutRef ref)
{
	TISInputSourceRef source = NULL;

	pthread_mutex_lock(&g_layoutLock);
	for (const OpaqueKeyboardLayoutRef* layout = g_layouts; layout; layout = layout->next)
	{
		if (layout == ref)
		{
			source = layout->source;
			break;
		}
	}
	pthread_mutex_unlock(&g_layoutLock);
	return source;
}

OSStatus KLGetCurrentKeyboardLayout(KeyboardLayoutRef* oKeyboardLayout)
{
	if (!oKeyboardLayout)
		return kKLInvalidParameterErr;
	*oKeyboardLayout = NULL;

	TISInputSourceRef source = TISCopyCurrentKeyboardLayoutInputSource();

	if (!source)
		return kKLKeyboardLayoutNotFoundErr;
	pthread_mutex_lock(&g_layoutLock);
	for (const OpaqueKeyboardLayoutRef* layout = g_layouts; layout; layout = layout->next)
	{
		if (CFEqual(layout->source, source))
		{
			*oKeyboardLayout = layout;
			pthread_mutex_unlock(&g_layoutLock);
			CFRelease(source);
			return noErr;
		}
	}

	// Layout references and the properties they lend out remain valid across a layout change.
	OpaqueKeyboardLayoutRef* layout = static_cast<OpaqueKeyboardLayoutRef*>(malloc(sizeof(*layout)));

	if (layout)
	{
		layout->source = source;
		layout->next = g_layouts;
		g_layouts = layout;
		*oKeyboardLayout = layout;
	}
	pthread_mutex_unlock(&g_layoutLock);
	if (!layout)
	{
		CFRelease(source);
		return memFullErr;
	}
	return noErr;
}

OSStatus KLGetKeyboardLayoutCount(CFIndex* oCount)
{
	if (!oCount)
		return kKLInvalidParameterErr;
	TISInputSourceRef source = TISCopyCurrentKeyboardLayoutInputSource();

	// The display backend supplies only the active layout.
	*oCount = source ? 1 : 0;
	if (source)
		CFRelease(source);
	return noErr;
}

OSStatus KLGetKeyboardLayoutAtIndex(CFIndex iIndex, KeyboardLayoutRef* oKeyboardLayout)
{
	if (!oKeyboardLayout || iIndex < 0)
		return kKLInvalidParameterErr;
	*oKeyboardLayout = NULL;
	return iIndex == 0 ? KLGetCurrentKeyboardLayout(oKeyboardLayout) : kKLKeyboardLayoutNotFoundErr;
}

OSStatus KLGetKeyboardLayoutProperty(KeyboardLayoutRef iKeyboardLayout, KeyboardLayoutPropertyTag iPropertyTag, const void** oValue)
{
	if (!oValue)
		return kKLInvalidParameterErr;
	*oValue = NULL;
	TISInputSourceRef source = sourceOf(iKeyboardLayout);

	if (!source)
		return kKLInvalidKeyboardLayoutRefErr;
	switch (iPropertyTag)
	{
		case kKLName:
		case kKLLocalizedName:
			*oValue = TISGetInputSourceProperty(source, kTISPropertyLocalizedName);
			break;
		case kKLuchrData:
		{
			CFDataRef data = static_cast<CFDataRef>(TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData));

			if (data)
				*oValue = CFDataGetBytePtr(data);
			break;
		}
		case kKLKind:
			// A number is returned in the pointer itself; the callers pass the address of an SInt32
			*oValue = reinterpret_cast<const void*>(static_cast<uintptr_t>(kKLuchrKind));
			break;
		case kKLIdentifier:
		case kKLKCHRData:
		case kKLIcon:
		case kKLGroupIdentifier:
		case kKLLanguageCode:
			// A backend Unicode layout has no classic resource ID or KCHR data.
			break;
		default:
			return kKLUnknownPropertyErr;
	}
	if (!*oValue)
		return kKLPropertyNotFoundErr;
	return noErr;
}

OSStatus KLGetKeyboardLayoutWithIdentifier(KeyboardLayoutIdentifier iIdentifier, KeyboardLayoutRef* oKeyboardLayout)
{
	if (!oKeyboardLayout)
		return kKLInvalidParameterErr;
	// The display backend does not assign classic layout identifiers.
	*oKeyboardLayout = NULL;
	return kKLKeyboardLayoutNotFoundErr;
}

OSStatus KLGetKeyboardLayoutWithName(CFStringRef iName, KeyboardLayoutRef* oKeyboardLayout)
{
	if (!iName || !oKeyboardLayout || CFGetTypeID(iName) != CFStringGetTypeID())
		return kKLInvalidParameterErr;
	*oKeyboardLayout = NULL;

	KeyboardLayoutRef layout;
	OSStatus status = KLGetCurrentKeyboardLayout(&layout);

	if (status != noErr)
		return status;
	const void* name;

	status = KLGetKeyboardLayoutProperty(layout, kKLName, &name);
	if (status != noErr || !CFEqual(name, iName))
		return kKLKeyboardLayoutNotFoundErr;
	*oKeyboardLayout = layout;
	return noErr;
}

OSStatus KLSetCurrentKeyboardLayout(KeyboardLayoutRef iKeyboardLayout)
{
	TISInputSourceRef source = sourceOf(iKeyboardLayout);

	if (!source)
		return kKLInvalidKeyboardLayoutRefErr;
	TISInputSourceRef current = TISCopyCurrentKeyboardLayoutInputSource();
	Boolean alreadySelected = current && CFEqual(current, source);

	if (current)
		CFRelease(current);
	// The display backend has no layout selection API.
	if (!alreadySelected)
		return unimpErr;
	return noErr;
}
#endif
