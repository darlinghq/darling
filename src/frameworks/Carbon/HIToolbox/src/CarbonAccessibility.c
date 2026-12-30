/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include <AE/AEDataModel.h>
#include <CarbonCore/MacErrors.h>
#include <CoreFoundation/CFPriv.h>
#include <HIServices/AXServer.h>
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/HIView.h>
#include "HIToolboxInternal.h"
#include "HIObjectInternal.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

struct AccessibleObject {
	struct AccessibleObject* next;
	HIObjectRef object;
	UInt64 identifier;
	AXServerToken token;
	CFMutableDictionaryRef supplemental;
};

static struct AccessibleObject* accessibleObjects;
static AXServerToken nextToken = kAXServerAlternateTokenBit;
static pthread_mutex_t accessLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t accessOnce = PTHREAD_ONCE_INIT;
static AXError accessStatus;

void _HIAccessibilityForgetObject(HIObjectRef object)
{
	pthread_mutex_lock(&accessLock);
	struct AccessibleObject** link = &accessibleObjects;
	while (*link)
	{
		struct AccessibleObject* entry = *link;
		if (entry->object == object)
		{
			*link = entry->next;
			pthread_mutex_unlock(&accessLock);
			if (entry->supplemental)
				CFRelease(entry->supplemental);
			free(entry);
			pthread_mutex_lock(&accessLock);
			link = &accessibleObjects;
		}
		else
			link = &entry->next;
	}
	pthread_mutex_unlock(&accessLock);
}

static HIObjectRef copyObjectForToken(AXServerToken token, UInt64* identifier)
{
	HIObjectRef object = NULL;
	pthread_mutex_lock(&accessLock);
	for (struct AccessibleObject* entry = accessibleObjects; entry; entry = entry->next)
	{
		if (entry->token == token)
		{
			object = (HIObjectRef) _CFTryRetain(entry->object);
			if (identifier)
				*identifier = entry->identifier;
			break;
		}
	}
	pthread_mutex_unlock(&accessLock);
	return object;
}

static struct AccessibleObject* findTokenLocked(AXServerToken token)
{
	struct AccessibleObject* entry = accessibleObjects;
	while (entry && entry->token != token)
		entry = entry->next;
	return entry;
}

static CFDictionaryRef copySupplemental(AXServerToken token)
{
	pthread_mutex_lock(&accessLock);
	struct AccessibleObject* entry = findTokenLocked(token);
	CFDictionaryRef result = entry && entry->supplemental ? CFDictionaryCreateCopy(NULL, entry->supplemental) : NULL;
	pthread_mutex_unlock(&accessLock);
	return result;
}

static AXError accessibilityError(OSStatus status, UInt32 kind)
{
	if (status == noErr)
		return kAXErrorSuccess;
	if (status == paramErr)
		return kAXErrorIllegalArgument;
	if (status == eventNotHandledErr || status == eventParameterNotFoundErr)
	{
		switch (kind)
		{
			case kEventAccessiblePerformNamedAction:
			case kEventAccessibleGetNamedActionDescription:
				return kAXErrorActionUnsupported;
			case kEventAccessibleGetChildAtPoint:
				return kAXErrorNoValue;
			default:
				return kAXErrorAttributeUnsupported;
		}
	}
	return kAXErrorFailure;
}

static AXError sendAccessibilityEvent(AXServerToken token, UInt32 kind, CFStringRef name,
	CFTypeRef argument, const HIPoint* point, EventParamName resultName, EventParamType resultType,
	void* result, ByteCount size)
{
	HIObjectRef object = copyObjectForToken(token, NULL);
	if (!object)
		return kAXErrorInvalidUIElement;
	if (HIObjectIsAccessibilityIgnored(object))
	{
		CFRelease(object);
		return kAXErrorInvalidUIElement;
	}
	AXUIElementRef element = AXServerCreateElementWithOwner(token, object);
	EventRef event = NULL;
	OSStatus status = element ? CreateEvent(NULL, kEventClassAccessibility, kind, GetCurrentEventTime(), 0, &event) : memFullErr;
	if (status == noErr)
		status = _HISetEventCFParameter(event, kEventParamAccessibleObject, typeCFTypeRef, element);
	if (status == noErr && name)
	{
		EventParamName field = kind >= kEventAccessibleGetAllActionNames ? kEventParamAccessibleActionName :
			kEventParamAccessibleAttributeName;
		status = _HISetEventCFParameter(event, field, typeCFStringRef, name);
	}
	if (status == noErr && argument)
	{
		EventParamName field = kind == kEventAccessibleSetNamedAttribute ? kEventParamAccessibleAttributeValue :
			kEventParamAccessibleAttributeParameter;
		status = _HISetEventCFParameter(event, field, typeCFTypeRef, argument);
	}
	if (status == noErr && point)
		status = SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(*point), point);
	// A mutable array or string that the handler fills in is passed to it
	const bool filled = resultType == typeCFMutableArrayRef || resultType == typeCFMutableStringRef;
	if (status == noErr && filled)
		status = _HISetEventCFParameter(event, resultName, resultType, *(CFTypeRef*) result);
	if (status == noErr)
		status = SendEventToEventTargetWithOptions(event, HIObjectGetEventTarget(object), kEventTargetDontPropagate);
	if (status == noErr && result && !filled)
	{
		if (resultType == typeBoolean)
			status = GetEventParameter(event, resultName, resultType, NULL, size, NULL, result);
		else
		{
			CFTypeRef value = NULL;
			status = _HIGetEventCFParameter(event, resultName, &value);
			if (status == noErr)
			{
				if (value)
					CFRetain(value);
				*(CFTypeRef*) result = value;
			}
		}
	}
	if (event)
		ReleaseEvent(event);
	if (element)
		CFRelease(element);
	CFRelease(object);
	return accessibilityError(status, kind);
}

static AXError copyNames(AXServerToken token, CFArrayRef* result, UInt32 kind, EventParamName resultName)
{
	CFArrayRef values = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!values)
		return kAXErrorFailure;
	AXError error = sendAccessibilityEvent(token, kind, NULL, NULL, NULL,
		resultName, typeCFMutableArrayRef, &values, sizeof(values));
	if (error == kAXErrorAttributeUnsupported)
		error = kAXErrorSuccess;
	if (error == kAXErrorSuccess)
		*result = values;
	else if (values)
		CFRelease(values);
	return error;
}

static void appendSupplementalName(const void* key, const void* value, void* context)
{
	CFMutableArrayRef names = context;
	if (!CFArrayContainsValue(names, CFRangeMake(0, CFArrayGetCount(names)), key))
		CFArrayAppendValue(names, key);
}

static AXError copyAttributeNames(AXServerToken token, CFArrayRef* result)
{
	CFArrayRef names = NULL;
	AXError error = copyNames(token, &names, kEventAccessibleGetAllAttributeNames, kEventParamAccessibleAttributeNames);
	if (error != kAXErrorSuccess)
		return error;
	CFDictionaryRef supplemental = copySupplemental(token);
	if (supplemental)
	{
		CFMutableArrayRef combined = CFArrayCreateMutableCopy(NULL, 0, names);
		if (combined)
		{
			CFDictionaryApplyFunction(supplemental, appendSupplementalName, combined);
			CFRelease(names);
			names = combined;
		}
		CFRelease(supplemental);
	}
	*result = names;
	return kAXErrorSuccess;
}

static AXError copyParameterizedNames(AXServerToken token, CFArrayRef* result)
{
	return copyNames(token, result, kEventAccessibleGetAllParameterizedAttributeNames, kEventParamAccessibleAttributeNames);
}

static AXError copyActionNames(AXServerToken token, CFArrayRef* result)
{
	return copyNames(token, result, kEventAccessibleGetAllActionNames, kEventParamAccessibleActionNames);
}

static AXError copyAttribute(AXServerToken token, CFStringRef name, CFTypeRef* result)
{
	*result = NULL;
	CFDictionaryRef supplemental = copySupplemental(token);
	if (supplemental)
	{
		CFTypeRef value = CFDictionaryGetValue(supplemental, name);
		if (value)
			*result = CFRetain(value);
		CFRelease(supplemental);
		if (*result)
			return kAXErrorSuccess;
	}
	return sendAccessibilityEvent(token, kEventAccessibleGetNamedAttribute, name, NULL, NULL,
		kEventParamAccessibleAttributeValue, typeCFTypeRef, result, sizeof(*result));
}

static AXError copyParameterized(AXServerToken token, CFStringRef name, CFTypeRef argument, CFTypeRef* result)
{
	*result = NULL;
	AXError error = sendAccessibilityEvent(token, kEventAccessibleGetNamedAttribute, name, argument, NULL,
		kEventParamAccessibleAttributeValue, typeCFTypeRef, result, sizeof(*result));
	return error == kAXErrorAttributeUnsupported ? kAXErrorParameterizedAttributeUnsupported : error;
}

static AXError countValues(AXServerToken token, CFStringRef name, CFIndex* count)
{
	CFTypeRef values;
	AXError error = copyAttribute(token, name, &values);
	if (error == kAXErrorSuccess)
	{
		if (!values)
			return kAXErrorNoValue;
		if (CFGetTypeID(values) != CFArrayGetTypeID())
			error = kAXErrorIllegalArgument;
		else
			*count = CFArrayGetCount(values);
		CFRelease(values);
	}
	return error;
}

static AXError copyValues(AXServerToken token, CFStringRef name, CFIndex index, CFIndex max, CFArrayRef* result)
{
	CFTypeRef values;
	AXError error = copyAttribute(token, name, &values);
	if (error != kAXErrorSuccess || !values)
		return error != kAXErrorSuccess ? error : kAXErrorNoValue;
	if (CFGetTypeID(values) != CFArrayGetTypeID() || index < 0 || max < 0 || index > CFArrayGetCount(values))
		error = kAXErrorIllegalArgument;
	else
	{
		CFMutableArrayRef slice = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
		if (!slice)
			error = kAXErrorFailure;
		else
		{
			CFIndex count = CFArrayGetCount(values) - index;
			if (count > max)
				count = max;
			CFArrayAppendArray(slice, values, CFRangeMake(index, count));
			*result = slice;
		}
	}
	CFRelease(values);
	return error;
}

static AXError attributeSettable(AXServerToken token, CFStringRef name, Boolean* result)
{
	return sendAccessibilityEvent(token, kEventAccessibleIsNamedAttributeSettable, name, NULL, NULL,
		kEventParamAccessibleAttributeSettable, typeBoolean, result, sizeof(*result));
}

static AXError setAttribute(AXServerToken token, CFStringRef name, CFTypeRef value)
{
	return sendAccessibilityEvent(token, kEventAccessibleSetNamedAttribute, name, value, NULL, 0, 0, NULL, 0);
}

static AXError performAction(AXServerToken token, CFStringRef action)
{
	return sendAccessibilityEvent(token, kEventAccessiblePerformNamedAction, action, NULL, NULL, 0, 0, NULL, 0);
}

static AXError describeAction(AXServerToken token, CFStringRef action, CFStringRef* result)
{
	*result = NULL;
	CFMutableStringRef description = CFStringCreateMutable(NULL, 0);
	if (!description)
		return kAXErrorFailure;
	AXError error = sendAccessibilityEvent(token, kEventAccessibleGetNamedActionDescription, action, NULL, NULL,
		kEventParamAccessibleActionDescription, typeCFMutableStringRef, &description, sizeof(description));
	if (error == kAXErrorSuccess && CFStringGetLength(description) > 0)
		*result = description;
	else
	{
		CFRelease(description);
		if (error == kAXErrorSuccess)
			error = kAXErrorActionUnsupported;
	}
	if (error == kAXErrorActionUnsupported)
	{
		*result = HICopyAccessibilityActionDescription(action);
		if (*result)
			error = kAXErrorSuccess;
	}
	return error;
}

static AXError childAtPoint(AXServerToken token, float x, float y, AXUIElementRef* result)
{
	HIPoint point = CGPointMake(x, y);
	*result = NULL;
	AXError error = sendAccessibilityEvent(token, kEventAccessibleGetChildAtPoint, NULL, NULL, &point,
		kEventParamAccessibleChild, typeCFTypeRef, result, sizeof(*result));
	if (error == kAXErrorSuccess && *result && CFGetTypeID(*result) != AXUIElementGetTypeID())
	{
		CFRelease(*result);
		*result = NULL;
		return kAXErrorInvalidUIElement;
	}
	return error;
}

static void startAccessibility(void)
{
	static const AXServerCallbacks callbacks = {
		copyAttributeNames, copyAttribute, countValues, copyValues, attributeSettable, setAttribute,
		copyParameterizedNames, copyParameterized, copyActionNames, describeAction, performAction, childAtPoint,
	};
	accessStatus = AXServerStartAlternate(&callbacks, kAXServerAlternateTokenBit);
}

AXUIElementRef AXUIElementCreateWithHIObjectAndIdentifier(HIObjectRef inHIObject, UInt64 inIdentifier)
{
	if (!_HIObjectIsManaged(inHIObject))
		return NULL;
	pthread_once(&accessOnce, startAccessibility);
	if (accessStatus != kAXErrorSuccess)
		return NULL;
	pthread_mutex_lock(&accessLock);
	struct AccessibleObject* entry = accessibleObjects;
	while (entry && (entry->object != inHIObject || entry->identifier != inIdentifier))
		entry = entry->next;
	if (!entry && nextToken < UINT64_MAX)
	{
		entry = malloc(sizeof(*entry));
		if (entry)
		{
			*entry = (struct AccessibleObject) { accessibleObjects, inHIObject, inIdentifier, ++nextToken, NULL };
			accessibleObjects = entry;
		}
	}
	AXServerToken token = entry ? entry->token : 0;
	pthread_mutex_unlock(&accessLock);
	return token ? AXServerCreateElementWithOwner(token, inHIObject) : NULL;
}

HIObjectRef AXUIElementGetHIObject(AXUIElementRef inUIElement)
{
	AXServerToken token;
	if (!AXServerGetToken(inUIElement, &token))
		return NULL;
	HIObjectRef object = copyObjectForToken(token, NULL);
	if (object)
		CFRelease(object);
	return object;
}

void AXUIElementGetIdentifier(AXUIElementRef inUIElement, UInt64* outIdentifier)
{
	if (!outIdentifier)
		return;
	*outIdentifier = 0;
	AXServerToken token;
	if (AXServerGetToken(inUIElement, &token))
	{
		HIObjectRef object = copyObjectForToken(token, outIdentifier);
		if (object)
			CFRelease(object);
	}
}

void AXNotificationHIObjectNotify(CFStringRef inNotification, HIObjectRef inHIObject, UInt64 inIdentifier)
{
	if (!inNotification || CFGetTypeID(inNotification) != CFStringGetTypeID() ||
		HIObjectIsAccessibilityIgnored(inHIObject))
		return;
	AXUIElementRef element = AXUIElementCreateWithHIObjectAndIdentifier(inHIObject, inIdentifier);
	if (element)
	{
		AXServerPostNotification(element, inNotification);
		CFRelease(element);
	}
}

OSStatus HIObjectSetAuxiliaryAccessibilityAttribute(HIObjectRef inHIObject, UInt64 inIdentifier,
	CFStringRef inAttributeName, CFTypeRef inAttributeData)
{
	if (!_HIObjectIsManaged(inHIObject) || !inAttributeName || CFGetTypeID(inAttributeName) != CFStringGetTypeID())
		return paramErr;
	AXUIElementRef element = AXUIElementCreateWithHIObjectAndIdentifier(inHIObject, inIdentifier);
	if (!element)
		return memFullErr;
	AXServerToken token;
	AXServerGetToken(element, &token);
	AXUIElementRef unowned = NULL;
	if (inAttributeData && CFGetTypeID(inAttributeData) == AXUIElementGetTypeID())
	{
		AXServerToken valueToken;
		if (AXServerGetToken(inAttributeData, &valueToken))
		{
			unowned = AXServerCreateElement(valueToken);
			if (!unowned)
			{
				CFRelease(element);
				return memFullErr;
			}
			inAttributeData = unowned;
		}
	}
	pthread_mutex_lock(&accessLock);
	struct AccessibleObject* entry = findTokenLocked(token);
	OSStatus status = noErr;
	if (!entry)
		status = paramErr;
	else if (inAttributeData)
	{
		if (!entry->supplemental)
			entry->supplemental = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		if (!entry->supplemental)
			status = memFullErr;
	}
	CFTypeRef old = entry && entry->supplemental ? CFDictionaryGetValue(entry->supplemental, inAttributeName) : NULL;
	if (old)
		CFRetain(old);
	if (status == noErr && entry->supplemental)
	{
		if (inAttributeData)
			CFDictionarySetValue(entry->supplemental, inAttributeName, inAttributeData);
		else
			CFDictionaryRemoveValue(entry->supplemental, inAttributeName);
	}
	pthread_mutex_unlock(&accessLock);
	if (old)
		CFRelease(old);
	if (unowned)
		CFRelease(unowned);
	CFRelease(element);
	return status;
}

OSStatus HIObjectOverrideAccessibilityContainment(HIObjectRef inHIObject, AXUIElementRef inDesiredParent,
	AXUIElementRef inDesiredWindow, AXUIElementRef inDesiredTopLevelUIElement)
{
	const CFStringRef names[] = { CFSTR("AXParent"), CFSTR("AXWindow"), CFSTR("AXTopLevelUIElement") };
	const AXUIElementRef elements[] = { inDesiredParent, inDesiredWindow, inDesiredTopLevelUIElement };
	for (unsigned i = 0; i < sizeof(elements) / sizeof(*elements); i++)
	{
		if (elements[i] && CFGetTypeID(elements[i]) != AXUIElementGetTypeID())
			return paramErr;
	}
	OSStatus status = noErr;
	for (unsigned i = 0; i < sizeof(elements) / sizeof(*elements) && status == noErr; i++)
		status = HIObjectSetAuxiliaryAccessibilityAttribute(inHIObject, 0, names[i], elements[i]);
	return status;
}

struct AXDescription {
	const char* name;
	const char* description;
};

static CFStringRef copyDescription(const struct AXDescription* descriptions, size_t count, CFStringRef key)
{
	char name[96];
	if (!key || CFGetTypeID(key) != CFStringGetTypeID() ||
		!CFStringGetCString(key, name, sizeof(name), kCFStringEncodingASCII))
		return NULL;
	for (size_t i = 0; i < count; i++)
	{
		if (strcmp(descriptions[i].name, name) == 0)
		{
			CFStringRef fallback = CFStringCreateWithCString(NULL, descriptions[i].description, kCFStringEncodingASCII);
			CFBundleRef bundle = CFBundleGetBundleWithIdentifier(CFSTR("com.apple.HIToolbox"));
			if (!bundle || !fallback)
				return fallback;
			CFStringRef localized = CFBundleCopyLocalizedString(bundle, key, fallback, CFSTR("Accessibility"));
			CFRelease(fallback);
			return localized;
		}
	}
	return NULL;
}

CFStringRef HICopyAccessibilityRoleDescription(CFStringRef inRole, CFStringRef inSubrole)
{
	static const struct AXDescription roles[] = {
		{ "AXApplication", "application" }, { "AXSystemWide", "system wide" }, { "AXWindow", "window" },
		{ "AXSheet", "sheet" }, { "AXDrawer", "drawer" }, { "AXGroup", "group" }, { "AXToolbar", "toolbar" },
		{ "AXButton", "button" }, { "AXRadioButton", "radio button" }, { "AXCheckBox", "checkbox" },
		{ "AXPopUpButton", "pop-up button" }, { "AXMenuButton", "menu button" },
		{ "AXIncrementor", "incrementor" }, { "AXSlider", "slider" }, { "AXValueIndicator", "value indicator" },
		{ "AXTextField", "text field" }, { "AXTextArea", "text entry area" }, { "AXStaticText", "text" },
		{ "AXMenuBar", "menu bar" }, { "AXMenu", "menu" }, { "AXMenuItem", "menu item" },
		{ "AXMenuBarItem", "menu bar item" }, { "AXRadioGroup", "radio group" }, { "AXTabGroup", "tab group" },
		{ "AXComboBox", "combo box" }, { "AXScrollArea", "scroll area" }, { "AXScrollBar", "scroll bar" },
		{ "AXBusyIndicator", "busy indicator" }, { "AXProgressIndicator", "progress indicator" },
		{ "AXImage", "image" }, { "AXList", "list" }, { "AXOutline", "outline" }, { "AXTable", "table" },
		{ "AXRow", "row" }, { "AXColumn", "column" }, { "AXCell", "cell" }, { "AXBrowser", "browser" },
		{ "AXColorWell", "color well" }, { "AXSplitter", "splitter" }, { "AXSplitGroup", "split group" },
		{ "AXLink", "link" }, { "AXHelpTag", "help tag" }, { "AXGrowArea", "resize area" },
		{ "AXDisclosureTriangle", "disclosure triangle" }, { "AXGrid", "grid" }, { "AXUnknown", "unknown" },
	};
	static const struct AXDescription subroles[] = {
		{ "AXCloseButton", "close button" }, { "AXMinimizeButton", "minimize button" },
		{ "AXZoomButton", "zoom button" }, { "AXToolbarButton", "toolbar button" },
		{ "AXSecureTextField", "secure text field" }, { "AXSearchField", "search text field" },
		{ "AXStandardWindow", "standard window" }, { "AXDialog", "dialog" },
		{ "AXSystemDialog", "system dialog" }, { "AXFloatingWindow", "floating window" },
		{ "AXTableRow", "table row" }, { "AXOutlineRow", "outline row" }, { "AXSortButton", "sort button" },
	};
	if (!inRole || CFGetTypeID(inRole) != CFStringGetTypeID())
		return NULL;
	CFStringRef result = copyDescription(subroles, sizeof(subroles) / sizeof(*subroles), inSubrole);
	if (!result)
		result = copyDescription(roles, sizeof(roles) / sizeof(*roles), inRole);
	// GUESS: preserve an unfamiliar role name as its description.
	return result ? result : CFStringCreateCopy(NULL, inRole);
}

CFStringRef HICopyAccessibilityActionDescription(CFStringRef inAction)
{
	static const struct AXDescription actions[] = {
		{ "AXPress", "press" }, { "AXIncrement", "increment" }, { "AXDecrement", "decrement" },
		{ "AXConfirm", "confirm" }, { "AXCancel", "cancel" }, { "AXShowMenu", "show menu" },
		{ "AXPick", "pick" }, { "AXRaise", "raise" }, { "AXDelete", "delete" },
		{ "AXScrollToVisible", "scroll to visible" },
	};
	return copyDescription(actions, sizeof(actions) / sizeof(*actions), inAction);
}
#endif
