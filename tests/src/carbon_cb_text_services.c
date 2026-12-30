// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

static OSStatus acceptInput(EventHandlerCallRef handler, EventRef event, void* context)
{
	*(Boolean*) context = true;
	return noErr;
}

static unsigned calls;
static TextServicePropertyValue propertyValue;

static ComponentResult textComponent(ComponentParameters* parameters, Handle storage)
{
	if (parameters->what < 0)
		return noErr;
	calls++;
	switch (parameters->what)
	{
		case kCMGetScriptLangSupport:
		{
			ScriptLanguageSupportHandle* output = (void*) parameters->params[0];
			*output = (ScriptLanguageSupportHandle) NewHandleClear(sizeof(ScriptLanguageSupport));
			if (!*output)
				return memFullErr;
			(*(*output))->fScriptLanguageCount = 1;
			return noErr;
		}
		case kCMGetTextServiceMenu:
			*(MenuRef*) parameters->params[0] = NULL;
			return tsmTSHasNoMenuErr;
		case kCMSetTextServiceProperty:
			propertyValue = parameters->params[0];
			return parameters->params[1] == 'tstp' ? noErr : paramErr;
		case kCMGetTextServiceProperty:
			*(TextServicePropertyValue*) parameters->params[0] = propertyValue;
			return parameters->params[1] == 'tstp' ? noErr : paramErr;
		case kCMCopyTextServiceInputModeList:
			*(CFDictionaryRef*) parameters->params[0] = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);
			return noErr;
		case kCMInputModePaletteItemHit:
			return parameters->params[0] == 1 && parameters->params[1] == 10 ? noErr : paramErr;
		case kCMGetInputModePaletteMenu:
			*(CFArrayRef*) parameters->params[0] = CFArrayCreate(NULL, NULL, 0, NULL);
			return parameters->params[1] == 10 ? noErr : paramErr;
		default:
			return noErr;
	}
}

static void test_service_dispatch(EventRef event)
{
	ComponentDescription description = { kTextService, kKeyboardInputMethodClass, 'tstp', 0, 0 };
	ComponentRoutineUPP entry = NewComponentRoutineUPP(textComponent);
	Component component = RegisterComponent(&description, entry, 0, NULL, NULL, NULL);
	CHECK(component);
	ComponentInstance instance = component ? OpenComponent(component) : NULL;
	CHECK(instance);
	if (instance)
	{
		ScriptLanguageSupportHandle languages = NULL;
		MenuRef menu = NULL;
		TextServicePropertyValue value = 0;
		CFDictionaryRef modes = NULL;
		CFArrayRef items = NULL;
		CHECK(GetScriptLanguageSupport(instance, &languages) == noErr && languages);
		if (languages)
		{
			CHECK((*languages)->fScriptLanguageCount == 1);
			DisposeHandle((Handle) languages);
		}
		CHECK(InitiateTextService(instance) == noErr);
		CHECK(ActivateTextService(instance) == noErr);
		CHECK(GetTextServiceMenu(instance, &menu) == tsmTSHasNoMenuErr);
		if (event)
			CHECK(TextServiceEventRef(instance, event) == noErr);
		CHECK(FixTextService(instance) == noErr);
		CHECK(HidePaletteWindows(instance) == noErr);
		CHECK(SetTextServiceProperty(instance, 'tstp', 17) == noErr);
		CHECK(GetTextServiceProperty(instance, 'tstp', &value) == noErr && value == 17);
		CHECK(CopyTextServiceInputModeList(instance, &modes) == noErr && modes);
		CHECK(InputModePaletteItemHit(instance, 10, 1) == noErr);
		CHECK(GetInputModePaletteMenu(instance, 10, &items) == noErr && items);
		if (items)
		{
			CHECK(CFArrayGetCount(items) == 0);
			CFRelease(items);
		}
		if (modes)
			CFRelease(modes);
		CHECK(DeactivateTextService(instance) == noErr);
		CHECK(TerminateTextService(instance) == noErr);
		CHECK(calls >= 12);
		CloseComponent(instance);
	}
	CHECK(GetDefaultInputMethodOfClass(NULL, NULL, kKeyboardInputMethodClass) != noErr);
	CHECK(SetDefaultInputMethodOfClass(NULL, NULL, kKeyboardInputMethodClass) != noErr);
	CHECK(TSMSetInlineInputRegion(NULL, NULL, NULL) != noErr);
	TSMInputModePaletteLoadButtons(NULL);
	TSMInputModePaletteUpdateButtons(NULL);
	if (component)
		UnregisterComponent(component);
	DisposeComponentRoutineUPP(entry);
}

int main(void)
{
	const EventTypeSpec type = { 'text', 2 };
	EventRef event = NULL;
	EventHandlerRef handler = NULL;
	Boolean received = false;

	CHECK(SendTextInputEvent(NULL) != noErr);
	CHECK(SendAEFromTSMComponent(NULL, NULL, kAENoReply, kAENormalPriority, 0, NULL, NULL) != noErr);
	CHECK(!TSMCopyInputMethodEnabledInputModes(NULL, NULL));
	CHECK(TSMSelectInputMode(NULL, NULL) != noErr);
	CHECK(SelectTextService(NULL) != noErr);
	CHECK(DeselectTextService(NULL) != noErr);
	CHECK(!IsTextServiceSelected(NULL));
	CHECK(InstallEventHandler(GetApplicationEventTarget(), acceptInput, 1, &type, &received, &handler) == noErr);
	CHECK(CreateEvent(NULL, type.eventClass, type.eventKind, GetCurrentEventTime(), 0, &event) == noErr);
	if (event)
	{
		CHECK(SendTextInputEvent(event) == noErr && received);
		test_service_dispatch(event);
		ReleaseEvent(event);
	}
	if (handler)
		RemoveEventHandler(handler);

	if (!failures)
		puts("PASS carbon_cb_text_services");
	return failures != 0;
}
