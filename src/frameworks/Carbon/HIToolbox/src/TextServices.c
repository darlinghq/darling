/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <CoreServices/CoreServices.h>
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/TextServices.h>
#include <QD/QD.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

// Text Services Manager documents. There are no input methods to talk to,
// but a document is still a real object: it can be activated, and it keeps
// the properties that the application stores on it.

struct TSMProperty
{
	struct TSMProperty* next;
	TSMDocumentPropertyTag tag;
	UInt32 size;
	unsigned char data[];
};

struct OpaqueTSMDocumentID
{
	struct OpaqueTSMDocumentID* next;
	struct TSMProperty* properties;
	Boolean useInputWindow;
#if !__LP64__
	WindowRef inlineWindow;
	RgnHandle inlineRegion;
#endif
};

static pthread_mutex_t g_tsmLock = PTHREAD_MUTEX_INITIALIZER;
static TSMDocumentID g_documents;
static TSMDocumentID g_activeDocument;
static Boolean g_tsmAware;

// Must be called with g_tsmLock held.
static Boolean isValidDocument(TSMDocumentID docID)
{
	if (docID == NULL)
		return false;

	for (TSMDocumentID doc = g_documents; doc != NULL; doc = doc->next)
	{
		if (doc == docID)
			return true;
	}
	return false;
}

// Must be called with g_tsmLock held.
static struct TSMProperty** findProperty(TSMDocumentID docID, TSMDocumentPropertyTag tag)
{
	struct TSMProperty** link = &docID->properties;

	while (*link != NULL && (*link)->tag != tag)
		link = &(*link)->next;
	return link;
}

OSErr NewTSMDocument(short numOfInterface, InterfaceTypeList supportedInterfaces, TSMDocumentID* idocID, long refcon)
{
	TSMDocumentID doc;

	if (idocID == NULL)
		return paramErr;
	*idocID = NULL;

	doc = calloc(1, sizeof(*doc));
	if (doc == NULL)
		return memFullErr;

	pthread_mutex_lock(&g_tsmLock);
	doc->next = g_documents;
	g_documents = doc;
	pthread_mutex_unlock(&g_tsmLock);

	*idocID = doc;
	return noErr;
}

OSErr DeleteTSMDocument(TSMDocumentID idocID)
{
	TSMDocumentID* link;

	pthread_mutex_lock(&g_tsmLock);

	link = &g_documents;
	while (*link != NULL && *link != idocID)
		link = &(*link)->next;

	if (idocID == NULL || *link == NULL)
	{
		pthread_mutex_unlock(&g_tsmLock);
		return tsmInvalidDocIDErr;
	}

	*link = idocID->next;
	if (g_activeDocument == idocID)
		g_activeDocument = NULL;

	pthread_mutex_unlock(&g_tsmLock);

	while (idocID->properties != NULL)
	{
		struct TSMProperty* prop = idocID->properties;
		idocID->properties = prop->next;
		free(prop);
	}
#if !__LP64__
	if (idocID->inlineRegion)
		DisposeRgn(idocID->inlineRegion);
#endif
	free(idocID);

	return noErr;
}

OSErr ActivateTSMDocument(TSMDocumentID idocID)
{
	OSErr err = noErr;

	pthread_mutex_lock(&g_tsmLock);
	if (isValidDocument(idocID))
		g_activeDocument = idocID;
	else
		err = tsmInvalidDocIDErr;
	pthread_mutex_unlock(&g_tsmLock);

	return err;
}

OSErr DeactivateTSMDocument(TSMDocumentID idocID)
{
	OSErr err = noErr;

	pthread_mutex_lock(&g_tsmLock);
	if (!isValidDocument(idocID))
		err = tsmInvalidDocIDErr;
	else if (g_activeDocument != idocID)
		err = tsmDocNotActiveErr;
	else
		g_activeDocument = NULL;
	pthread_mutex_unlock(&g_tsmLock);

	return err;
}

TSMDocumentID TSMGetActiveDocument(void)
{
	TSMDocumentID doc;

	pthread_mutex_lock(&g_tsmLock);
	doc = g_activeDocument;
	pthread_mutex_unlock(&g_tsmLock);

	return doc;
}

OSErr UseInputWindow(TSMDocumentID idocID, Boolean useWindow)
{
	OSErr err = noErr;

	pthread_mutex_lock(&g_tsmLock);
	if (idocID == NULL)
	{
		// NULL applies the setting to every document of the application.
		for (TSMDocumentID doc = g_documents; doc != NULL; doc = doc->next)
			doc->useInputWindow = useWindow;
	}
	else if (isValidDocument(idocID))
		idocID->useInputWindow = useWindow;
	else
		err = tsmInvalidDocIDErr;
	pthread_mutex_unlock(&g_tsmLock);

	return err;
}

OSStatus TSMSetDocumentProperty(TSMDocumentID docID, TSMDocumentPropertyTag propertyTag, UInt32 propertySize, const void *propertyData)
{
	struct TSMProperty* prop;
	struct TSMProperty** link;

	if (propertySize > 0 && propertyData == NULL)
		return paramErr;

	prop = malloc(sizeof(*prop) + propertySize);
	if (prop == NULL)
		return memFullErr;

	prop->tag = propertyTag;
	prop->size = propertySize;
	if (propertySize > 0)
		memcpy(prop->data, propertyData, propertySize);

	pthread_mutex_lock(&g_tsmLock);

	if (!isValidDocument(docID))
	{
		pthread_mutex_unlock(&g_tsmLock);
		free(prop);
		return tsmInvalidDocIDErr;
	}

	// Replace an existing value in place.
	link = findProperty(docID, propertyTag);
	if (*link != NULL)
	{
		prop->next = (*link)->next;
		free(*link);
	}
	else
		prop->next = NULL;
	*link = prop;

	pthread_mutex_unlock(&g_tsmLock);
	return noErr;
}

OSStatus TSMGetDocumentProperty(TSMDocumentID docID, TSMDocumentPropertyTag propertyTag, UInt32 bufferSize, UInt32 *actualSize, void *propertyBuffer)
{
	struct TSMProperty* prop;
	OSStatus err = noErr;

	pthread_mutex_lock(&g_tsmLock);

	if (!isValidDocument(docID))
	{
		pthread_mutex_unlock(&g_tsmLock);
		return tsmInvalidDocIDErr;
	}

	prop = *findProperty(docID, propertyTag);
	if (prop == NULL)
		err = tsmDocPropertyNotFoundErr;
	else
	{
		if (actualSize != NULL)
			*actualSize = prop->size;

		// A NULL buffer only asks for the size.
		if (propertyBuffer != NULL)
		{
			if (bufferSize < prop->size)
				err = tsmDocPropertyBufferTooSmallErr;
			else if (prop->size > 0)
				memcpy(propertyBuffer, prop->data, prop->size);
		}
	}

	pthread_mutex_unlock(&g_tsmLock);
	return err;
}

OSStatus TSMRemoveDocumentProperty(TSMDocumentID docID, TSMDocumentPropertyTag propertyTag)
{
	struct TSMProperty** link;
	struct TSMProperty* prop = NULL;
	OSStatus err = noErr;

	pthread_mutex_lock(&g_tsmLock);

	if (!isValidDocument(docID))
		err = tsmInvalidDocIDErr;
	else
	{
		link = findProperty(docID, propertyTag);
		prop = *link;
		if (prop == NULL)
			err = tsmDocPropertyNotFoundErr;
		else
			*link = prop->next;
	}

	pthread_mutex_unlock(&g_tsmLock);

	free(prop);
	return err;
}

// There are no input methods, so raw key codes never produce dead-key text.
static UInt32 g_deadKeyState;

UInt32 TSMGetDeadKeyState(void)
{
	return g_deadKeyState;
}

void TSMSetDeadKeyState(UInt32 state)
{
	g_deadKeyState = state;
}

OSStatus TSMProcessRawKeyCode(EventRef event)
{
	return eventNotHandledErr;
}

#if !__LP64__
OSErr SendAEFromTSMComponent(const AppleEvent* theAppleEvent, AppleEvent* reply, AESendMode sendMode,
	AESendPriority sendPriority, long timeOutInTicks, AEIdleUPP idleProc, AEFilterUPP filterProc)
{
	return AESend(theAppleEvent, reply, sendMode, sendPriority, timeOutInTicks, idleProc, filterProc);
}

OSStatus TSMSetInlineInputRegion(TSMDocumentID inTSMDocument, WindowRef inWindow, RgnHandle inRegion)
{
	if (!inWindow || !IsValidWindowPtr(inWindow))
		return paramErr;

	pthread_mutex_lock(&g_tsmLock);
	if (!isValidDocument(inTSMDocument))
	{
		pthread_mutex_unlock(&g_tsmLock);
		return tsmInvalidDocIDErr;
	}
	RgnHandle copy = inRegion ? NewRgn() : NULL;
	if (inRegion && !copy)
	{
		pthread_mutex_unlock(&g_tsmLock);
		return memFullErr;
	}
	if (copy)
		CopyRgn(inRegion, copy);
	RgnHandle old = inTSMDocument->inlineRegion;
	inTSMDocument->inlineRegion = copy;
	inTSMDocument->inlineWindow = copy ? inWindow : NULL;
	pthread_mutex_unlock(&g_tsmLock);
	if (old)
		DisposeRgn(old);
	return noErr;
}

OSStatus SendTextInputEvent(EventRef inEvent)
{
	if (!inEvent)
		return paramErr;
	return SendEventToEventTarget(inEvent, GetUserFocusEventTarget());
}

// Darling has no input-method components or selectable component input modes.
Boolean TSMCopyInputMethodEnabledInputModes(Component inComponent, CFArrayRef* outInputModeArray)
{
	if (outInputModeArray)
		*outInputModeArray = NULL;
	return false;
}

OSStatus TSMSelectInputMode(Component inComponent, CFStringRef inInputMode)
{
	return inComponent && inInputMode ? tsmInputMethodNotFoundErr : paramErr;
}

OSStatus SelectTextService(Component aComp)
{
	return aComp ? tsmTextServiceNotFoundErr : paramErr;
}

OSStatus DeselectTextService(Component aComp)
{
	return aComp ? tsmTextServiceNotFoundErr : paramErr;
}

Boolean IsTextServiceSelected(Component aComp)
{
	return false;
}
#endif

// The encoding of the system script, whose number is the base of the Mac encoding of the same script.
// Evidence: the symbol is in HIToolbox on Mac OS X 10.14.4 (tier 2, dladdr of a probe program), which gives MacRoman for a
// program on a system whose script is Roman. Test: tests/src/carbon_random_hsl_encoding.c
TextEncoding GetApplicationTextEncoding(void)
{
	return CreateTextEncoding((TextEncodingBase) GetScriptManagerVariable(smSysScript), 0, 0);
}

// The application's side of the Text Services Manager on a system without text service components (Inside Macintosh: Text,
// "Text Services Manager Reference"): an application can register itself and pass its events on, and nothing takes them; a call
// that needs a component says it cannot open or does not have one.

static OSErr checkDocument(TSMDocumentID idocID, OSErr result)
{
	Boolean valid;

	pthread_mutex_lock(&g_tsmLock);
	valid = isValidDocument(idocID);
	pthread_mutex_unlock(&g_tsmLock);
	return valid ? result : tsmInvalidDocIDErr;
}

OSErr InitTSMAwareApplication(void)
{
	OSErr err = noErr;

	pthread_mutex_lock(&g_tsmLock);
	if (g_tsmAware)
		err = tsmAlreadyRegisteredErr;
	g_tsmAware = true;
	pthread_mutex_unlock(&g_tsmLock);
	return err;
}

OSErr CloseTSMAwareApplication(void)
{
	OSErr err = noErr;

	pthread_mutex_lock(&g_tsmLock);
	if (!g_tsmAware)
		err = tsmNeverRegisteredErr;
	g_tsmAware = false;
	pthread_mutex_unlock(&g_tsmLock);
	return err;
}

Boolean TSMEvent(EventRecord* event)
{
	(void) event;
	return false;
}

Boolean TSMMenuSelect(long menuResult)
{
	(void) menuResult;
	return false;
}

Boolean SetTSMCursor(Point mousePos)
{
	(void) mousePos;
	return false;
}

OSErr FixTSMDocument(TSMDocumentID idocID)
{
	OSErr err;

	pthread_mutex_lock(&g_tsmLock);
	if (!isValidDocument(idocID))
		err = tsmInvalidDocIDErr;
	else if (g_activeDocument != idocID)
		err = tsmDocNotActiveErr;
	else
		err = tsmTSNotOpenErr;   // there is no input method to be open
	pthread_mutex_unlock(&g_tsmLock);
	return err;
}

// An empty list, in the caller's handle if it has one
OSErr GetServiceList(short numOfInterface, const OSType* supportedInterfaceTypes, TextServiceListHandle* serviceInfo, long* seedValue)
{
	(void) numOfInterface;
	(void) supportedInterfaceTypes;
	if (serviceInfo == NULL)
		return paramErr;
	if (*serviceInfo == NULL)
	{
		*serviceInfo = (TextServiceListHandle) NewHandleClear(sizeof(short));
		if (*serviceInfo == NULL)
			return memFullErr;
	}
	else
	{
		SetHandleSize((Handle) *serviceInfo, sizeof(short));
		if (MemError() != noErr)
			return MemError();
		(**serviceInfo)->fTextServiceCount = 0;
	}
	if (seedValue != NULL)
		*seedValue = 0;
	return noErr;
}

OSErr OpenTextService(TSMDocumentID idocID, Component aComponent, ComponentInstance* aComponentInstance)
{
	(void) aComponent;
	if (aComponentInstance != NULL)
		*aComponentInstance = NULL;
	return checkDocument(idocID, tsmCantOpenComponentErr);
}

OSErr CloseTextService(TSMDocumentID idocID, ComponentInstance aComponentInstance)
{
	(void) aComponentInstance;
	return checkDocument(idocID, tsmNoOpenTSErr);
}

OSErr SetDefaultInputMethod(Component ts, ScriptLanguageRecord* slRecordPtr)
{
#if !__LP64__
	return (OSErr) SetDefaultInputMethodOfClass(ts, slRecordPtr, kKeyboardInputMethodClass);
#else
	return slRecordPtr ? tsmScriptHasNoIMErr : paramErr;
#endif
}

OSErr GetDefaultInputMethod(Component* ts, ScriptLanguageRecord* slRecordPtr)
{
#if !__LP64__
	return (OSErr) GetDefaultInputMethodOfClass(ts, slRecordPtr, kKeyboardInputMethodClass);
#else
	if (!ts || !slRecordPtr)
		return paramErr;
	*ts = NULL;
	return tsmScriptHasNoIMErr;
#endif
}

// The keyboard script can only be Roman, which needs no input method
OSErr SetTextServiceLanguage(ScriptLanguageRecord* slRecordPtr)
{
	if (slRecordPtr == NULL)
		return paramErr;
	return slRecordPtr->fScript == smRoman ? noErr : tsmCantOpenComponentErr;
}

OSErr GetTextServiceLanguage(ScriptLanguageRecord* slRecordPtr)
{
	if (slRecordPtr == NULL)
		return paramErr;
	slRecordPtr->fScript = smRoman;
	slRecordPtr->fLanguage = 0;   // langEnglish
	return noErr;
}
