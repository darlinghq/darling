// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/TextServices.h>
#include <pthread.h>
#include <stdlib.h>

#if !__LP64__

static ComponentResult dispatch(ComponentInstance instance, SInt16 selector, unsigned count, long first, long second)
{
	union {
		ComponentParameters parameters;
		struct {
			UInt8 flags, paramSize;
			SInt16 what;
			long arguments[3];
		} call;
	} message = { 0 };

	if (!instance)
		return badComponentInstance;
	message.call.what = selector;
	message.call.paramSize = count * sizeof(long);
	message.call.arguments[count] = (long) instance;
	if (count >= 1)
		message.call.arguments[count - 1] = first;
	if (count == 2)
		message.call.arguments[0] = second;
	return CallComponentDispatch(&message.parameters);
}

ComponentResult GetScriptLanguageSupport(ComponentInstance ts, ScriptLanguageSupportHandle* scriptHdl)
{
	if (!scriptHdl)
		return paramErr;
	*scriptHdl = NULL;
	return dispatch(ts, kCMGetScriptLangSupport, 1, (long) scriptHdl, 0);
}

ComponentResult InitiateTextService(ComponentInstance ts)
{
	return dispatch(ts, kCMInitiateTextService, 0, 0, 0);
}

ComponentResult TerminateTextService(ComponentInstance ts)
{
	return dispatch(ts, kCMTerminateTextService, 0, 0, 0);
}

ComponentResult ActivateTextService(ComponentInstance ts)
{
	return dispatch(ts, kCMActivateTextService, 0, 0, 0);
}

ComponentResult DeactivateTextService(ComponentInstance ts)
{
	return dispatch(ts, kCMDeactivateTextService, 0, 0, 0);
}

ComponentResult GetTextServiceMenu(ComponentInstance ts, MenuRef* serviceMenu)
{
	if (!serviceMenu)
		return paramErr;
	*serviceMenu = NULL;
	return dispatch(ts, kCMGetTextServiceMenu, 1, (long) serviceMenu, 0);
}

ComponentResult TextServiceEventRef(ComponentInstance ts, EventRef event)
{
	if (!event)
		return paramErr;
	return dispatch(ts, kCMTextServiceEventRef, 1, (long) event, 0);
}

ComponentResult FixTextService(ComponentInstance ts)
{
	return dispatch(ts, kCMFixTextService, 0, 0, 0);
}

ComponentResult HidePaletteWindows(ComponentInstance ts)
{
	return dispatch(ts, kCMHidePaletteWindows, 0, 0, 0);
}

ComponentResult GetTextServiceProperty(ComponentInstance ts, TextServicePropertyTag inPropertyTag,
	TextServicePropertyValue* outPropertyValue)
{
	if (!outPropertyValue)
		return paramErr;
	return dispatch(ts, kCMGetTextServiceProperty, 2, inPropertyTag, (long) outPropertyValue);
}

ComponentResult SetTextServiceProperty(ComponentInstance ts, TextServicePropertyTag inPropertyTag,
	TextServicePropertyValue inPropertyValue)
{
	return dispatch(ts, kCMSetTextServiceProperty, 2, inPropertyTag, inPropertyValue);
}

ComponentResult CopyTextServiceInputModeList(ComponentInstance ts, CFDictionaryRef* outInputModes)
{
	if (!outInputModes)
		return paramErr;
	*outInputModes = NULL;
	return dispatch(ts, kCMCopyTextServiceInputModeList, 1, (long) outInputModes, 0);
}

ComponentResult InputModePaletteItemHit(ComponentInstance inInstance, UInt32 inItemID, UInt32 inItemState)
{
	return dispatch(inInstance, kCMInputModePaletteItemHit, 2, inItemID, inItemState);
}

ComponentResult GetInputModePaletteMenu(ComponentInstance inInstance, UInt32 inItemID, CFArrayRef* outMenuItemsArray)
{
	if (!outMenuItemsArray)
		return paramErr;
	*outMenuItemsArray = NULL;
	return dispatch(inInstance, kCMGetInputModePaletteMenu, 2, inItemID, (long) outMenuItemsArray);
}

typedef struct InputMethod {
	struct InputMethod* next;
	TextServiceClass type;
	ScriptLanguageRecord language;
	Component component;
} InputMethod;

static pthread_mutex_t inputMethodLock = PTHREAD_MUTEX_INITIALIZER;
static InputMethod* inputMethods;

static InputMethod* findDefault(TextServiceClass type, const ScriptLanguageRecord* language)
{
	for (InputMethod* entry = inputMethods; entry; entry = entry->next)
	{
		if (entry->type == type && entry->language.fScript == language->fScript &&
		    entry->language.fLanguage == language->fLanguage)
			return entry;
	}
	return NULL;
}

static Boolean isInputMethodClass(TextServiceClass type)
{
	return type == kKeyboardInputMethodClass || type == kInkInputMethodClass ||
		type == kCharacterPaletteInputMethodClass || type == kSpeechInputMethodClass ||
		type == kOCRInputMethodClass;
}

static Boolean supportsLanguage(const ComponentDescription* description, const ScriptLanguageRecord* language)
{
	return ((UInt16) language->fScript == kUnknownScript ||
		(unsigned) language->fScript == ((description->componentFlags & bScriptMask) >> 8)) &&
		((UInt16) language->fLanguage == kUnknownLanguage ||
		(unsigned) language->fLanguage == (description->componentFlags & bLanguageMask));
}

OSStatus GetDefaultInputMethodOfClass(Component* aComp, ScriptLanguageRecord* slRecPtr, TextServiceClass tsClass)
{
	if (!aComp || !slRecPtr || !isInputMethodClass(tsClass))
		return paramErr;
	pthread_mutex_lock(&inputMethodLock);
	InputMethod* saved = findDefault(tsClass, slRecPtr);
	Component component = saved ? saved->component : NULL;
	pthread_mutex_unlock(&inputMethodLock);

	ComponentDescription info;
	if (component && GetComponentInfo(component, &info, NULL, NULL, NULL) != noErr)
		component = NULL;
	if (!component)
	{
		ComponentDescription query = { kTextService, tsClass, 0, 0, 0 };
		while ((component = FindNextComponent(component, &query)) != NULL)
		{
			if (GetComponentInfo(component, &info, NULL, NULL, NULL) == noErr && supportsLanguage(&info, slRecPtr))
				break;
		}
	}
	*aComp = component;
	// Measured on Mac OS X 10.14.4 i386 for a class with no component
	return component ? noErr : tsmDefaultIsNotInputMethodErr;
}

OSStatus SetDefaultInputMethodOfClass(Component aComp, ScriptLanguageRecord* slRecPtr, TextServiceClass tsClass)
{
	if (!aComp || !slRecPtr || !isInputMethodClass(tsClass))
		return paramErr;
	ComponentDescription info;
	if (GetComponentInfo(aComp, &info, NULL, NULL, NULL) != noErr ||
	    info.componentType != kTextService || info.componentSubType != tsClass)
		return tsmDefaultIsNotInputMethodErr;
	if (!supportsLanguage(&info, slRecPtr))
		return tsmUnsupScriptLanguageErr;

	pthread_mutex_lock(&inputMethodLock);
	InputMethod* entry = findDefault(tsClass, slRecPtr);
	if (!entry)
	{
		entry = malloc(sizeof(*entry));
		if (entry)
		{
			entry->type = tsClass;
			entry->language = *slRecPtr;
			entry->next = inputMethods;
			inputMethods = entry;
		}
	}
	if (entry)
		entry->component = aComp;
	pthread_mutex_unlock(&inputMethodLock);
	return entry ? noErr : memFullErr;
}

void TSMInputModePaletteLoadButtons(CFArrayRef paletteButtonsArray)
{
	if (!paletteButtonsArray || CFGetTypeID(paletteButtonsArray) != CFArrayGetTypeID())
		return;
	// There is no system input-mode palette to populate.
}

void TSMInputModePaletteUpdateButtons(CFArrayRef paletteButtonsArray)
{
	if (!paletteButtonsArray || CFGetTypeID(paletteButtonsArray) != CFArrayGetTypeID())
		return;
	// There is no system input-mode palette to update.
}
#endif
