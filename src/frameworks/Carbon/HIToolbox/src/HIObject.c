/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include <HIToolbox/HIView.h>
#include <HIToolbox/CarbonEvents.h>
#include <CarbonCore/MacErrors.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "HIToolboxPrivate.h"
#include "HIObjectInternal.h"

struct OpaqueHIObjectClassRef {
	HIObjectClassRef next;
	HIObjectClassRef superclass;
	CFStringRef identifier;
	EventHandlerUPP handler;
	EventTypeSpec* events;
	UInt32 eventCount;
	void* constructData;
	UInt32 instanceCount;
	UInt32 subclassCount;
};

struct HIObjectInstance {
	HIObjectClassRef cls;
	void* data;
};

struct HIObjectState {
	struct HIObjectState* next;
	HIObjectRef object;
	EventTargetRef target;
	HIObjectClassRef cls;
	struct HIObjectInstance* instances;
	size_t depth;
	bool isView;
	bool externalTarget;
	// GUESS: newly created objects participate in accessibility and archiving.
	struct HIObjectAttributes attributes;
};

static pthread_mutex_t registryLock = PTHREAD_MUTEX_INITIALIZER;
static HIObjectClassRef classes;
static struct HIObjectState* objects;
static struct OpaqueHIObjectClassRef viewClass;

static struct HIObjectState* findObject(HIObjectRef object)
{
	pthread_mutex_lock(&registryLock);
	struct HIObjectState* state = objects;
	while (state && state->object != object)
		state = state->next;
	pthread_mutex_unlock(&registryLock);
	return state;
}

static HIObjectClassRef findClass(CFStringRef classID)
{
	if (!classID)
		return NULL;
	for (HIObjectClassRef cls = classes; cls; cls = cls->next)
	{
		if (CFEqual(cls->identifier, classID))
			return cls;
	}
	return NULL;
}

static OSStatus callInstance(EventHandlerCallRef call, EventRef event, void* data)
{
	struct HIObjectInstance* instance = data;

	return InvokeEventHandlerUPP(call, event, instance->data, instance->cls->handler);
}

static OSStatus sendObjectEvent(EventTargetRef target, UInt32 kind, OptionBits options)
{
	EventRef event;
	OSStatus status = CreateEvent(NULL, kEventClassHIObject, kind, GetCurrentEventTime(), 0, &event);

	if (status == noErr)
	{
		status = SendEventToEventTargetWithOptions(event, target, options | kEventTargetDontPropagate);
		ReleaseEvent(event);
	}
	return status;
}

void _HIObjectSendDestruct(HIObjectRef object)
{
	struct HIObjectState* state = findObject(object);

	if (state)
		sendObjectEvent(state->target, kEventHIObjectDestruct, kEventTargetSendToAllHandlers);
}

static void finalizeObject(CFTypeRef object)
{
	struct HIObjectState* state = findObject((HIObjectRef) object);

	if (!state)
		return;
	_HIAccessibilityForgetObject((HIObjectRef) object);
	// A view sends kEventHIObjectDestruct itself, after its dispose notification
	if (state->isView)
		_HIFinalizeObjectView((ControlRef) object);
	else
	{
		sendObjectEvent(state->target, kEventHIObjectDestruct, kEventTargetSendToAllHandlers);
		if (!state->externalTarget)
			_HIDestroyEventTarget(state->target);
	}

	pthread_mutex_lock(&registryLock);
	struct HIObjectState** link = &objects;
	while (*link != state)
		link = &(*link)->next;
	*link = state->next;
	state->cls->instanceCount--;
	pthread_mutex_unlock(&registryLock);

	if (state->attributes.customData)
		CFRelease(state->attributes.customData);
	free(state->instances);
	free(state);
}

static const CFRuntimeClass objectRuntimeClass = {
	.className = "HIObject",
	.finalize = finalizeObject,
};
static CFTypeID objectTypeID;
static pthread_once_t objectOnce = PTHREAD_ONCE_INIT;

static void registerRuntimeClass(void)
{
	objectTypeID = _CFRuntimeRegisterClass(&objectRuntimeClass);
	viewClass.identifier = kHIViewClassID;
	classes = &viewClass;
}

CFTypeID _HIObjectTypeID(void)
{
	pthread_once(&objectOnce, registerRuntimeClass);
	return objectTypeID;
}

OSStatus HIObjectRegisterSubclass(CFStringRef inClassID, CFStringRef inBaseClassID, OptionBits inOptions,
	EventHandlerUPP inConstructProc, UInt32 inNumEvents, const EventTypeSpec* inEventList,
	void* inConstructData, HIObjectClassRef* outClassRef)
{
	if (outClassRef)
		*outClassRef = NULL;
	if (!inClassID || CFGetTypeID(inClassID) != CFStringGetTypeID() || !CFStringGetLength(inClassID) ||
		(inBaseClassID && CFGetTypeID(inBaseClassID) != CFStringGetTypeID()) || inOptions ||
		!inConstructProc || (inNumEvents && !inEventList) || inNumEvents > SIZE_MAX / sizeof(EventTypeSpec))
		return paramErr;
	_HIObjectTypeID();

	HIObjectClassRef cls = calloc(1, sizeof(*cls));
	if (!cls)
		return memFullErr;
	cls->identifier = CFStringCreateCopy(NULL, inClassID);
	cls->events = inNumEvents ? malloc(inNumEvents * sizeof(*cls->events)) : NULL;
	OSStatus status = noErr;

	if (!cls->identifier || (inNumEvents && !cls->events))
		status = memFullErr;
	else
	{
		if (inNumEvents)
			memcpy(cls->events, inEventList, inNumEvents * sizeof(*cls->events));
		cls->eventCount = inNumEvents;
		cls->handler = inConstructProc;
		cls->constructData = inConstructData;

		pthread_mutex_lock(&registryLock);
		cls->superclass = findClass(inBaseClassID);
		if (findClass(inClassID))
			status = hiObjectClassExistsErr;
		else if (inBaseClassID && !cls->superclass)
			status = paramErr;
		else
		{
			if (cls->superclass)
				cls->superclass->subclassCount++;
			cls->next = classes;
			classes = cls;
		}
		pthread_mutex_unlock(&registryLock);
	}

	if (status == noErr)
	{
		if (outClassRef)
			*outClassRef = cls;
	}
	else
	{
		if (cls->identifier)
			CFRelease(cls->identifier);
		free(cls->events);
		free(cls);
	}
	return status;
}

OSStatus HIObjectUnregisterClass(HIObjectClassRef inClassRef)
{
	_HIObjectTypeID();
	if (!inClassRef || inClassRef == &viewClass)
		return paramErr;

	OSStatus status = paramErr;
	pthread_mutex_lock(&registryLock);
	for (HIObjectClassRef* link = &classes; *link; link = &(*link)->next)
	{
		if (*link != inClassRef)
			continue;
		if (inClassRef->instanceCount)
			status = hiObjectClassHasInstancesErr;
		else if (inClassRef->subclassCount)
			status = hiObjectClassHasSubclassesErr;
		else
		{
			*link = inClassRef->next;
			if (inClassRef->superclass)
				inClassRef->superclass->subclassCount--;
			status = noErr;
		}
		break;
	}
	pthread_mutex_unlock(&registryLock);
	if (status == noErr)
	{
		CFRelease(inClassRef->identifier);
		free(inClassRef->events);
		free(inClassRef);
	}
	return status;
}

static OSStatus constructInstance(struct HIObjectState* state, struct HIObjectInstance* instance)
{
	const EventTypeSpec type = { kEventClassHIObject, kEventHIObjectConstruct };
	EventRef event;
	OSStatus status = CreateEvent(NULL, type.eventClass, type.eventKind, GetCurrentEventTime(), 0, &event);

	if (status != noErr)
		return status;
	EventHandlerRef handler = NULL;
	status = SetEventParameter(event, kEventParamHIObjectInstance, typeHIObjectRef, sizeof(state->object), &state->object);
	if (status == noErr)
		status = InstallEventHandler(state->target, instance->cls->handler, 1, &type, instance->cls->constructData, &handler);
	if (status == noErr)
		status = SendEventToEventTargetWithOptions(event, state->target, kEventTargetDontPropagate);
	if (handler)
		RemoveEventHandler(handler);
	if (status == noErr)
	{
		ByteCount actualSize;
		status = GetEventParameter(event, kEventParamHIObjectInstance, typeVoidPtr, NULL,
			sizeof(instance->data), &actualSize, &instance->data);
		if (status == noErr && actualSize != sizeof(instance->data))
			status = paramErr;
	}
	ReleaseEvent(event);
	return status;
}

OSStatus HIObjectCreate(CFStringRef inClassID, EventRef inConstructData, HIObjectRef* outObject)
{
	if (!outObject)
		return paramErr;
	*outObject = NULL;
	if (!inClassID || CFGetTypeID(inClassID) != CFStringGetTypeID())
		return paramErr;
	CFTypeID typeID = _HIObjectTypeID();

	pthread_mutex_lock(&registryLock);
	HIObjectClassRef cls = findClass(inClassID);
	if (cls)
		cls->instanceCount++;
	pthread_mutex_unlock(&registryLock);
	if (!cls)
		return paramErr;

	bool isView = false;
	size_t depth = 0;
	for (HIObjectClassRef base = cls; base; base = base->superclass)
	{
		if (base == &viewClass)
			isView = true;
		else
			depth++;
	}

	struct HIObjectState* state = calloc(1, sizeof(*state));
	if (state && depth)
		state->instances = calloc(depth, sizeof(*state->instances));
	if (!state || (depth && !state->instances))
		goto allocationFailed;

	state->object = isView ? (HIObjectRef) _HICreateObjectView() :
		(HIObjectRef) _CFRuntimeCreateInstance(NULL, typeID, 0, NULL);
	if (!state->object)
		goto allocationFailed;
	state->target = isView ? HIViewGetEventTarget((ControlRef) state->object) : _HICreateEventTarget(NULL);
	if (!state->target)
	{
		CFRelease(state->object);
		goto allocationFailed;
	}

	state->cls = cls;
	state->isView = isView;
	state->depth = depth;
	pthread_mutex_lock(&registryLock);
	state->next = objects;
	objects = state;
	pthread_mutex_unlock(&registryLock);

	for (HIObjectClassRef base = cls; depth && base != &viewClass; base = base->superclass)
		state->instances[--depth].cls = base;

	OSStatus status = noErr;
	for (size_t i = 0; i < state->depth && status == noErr; i++)
	{
		struct HIObjectInstance* instance = &state->instances[i];
		status = constructInstance(state, instance);
		if (status == noErr && instance->cls->eventCount)
			status = InstallEventHandler(state->target, callInstance, instance->cls->eventCount,
				instance->cls->events, instance, NULL);
	}

	if (status != noErr)
	{
		CFRelease(state->object);
		return status;
	}

	if (inConstructData)
	{
		if (GetEventClass(inConstructData) != kEventClassHIObject || GetEventKind(inConstructData) != kEventHIObjectInitialize)
			status = paramErr;
		else
			status = SendEventToEventTargetWithOptions(inConstructData, state->target, kEventTargetDontPropagate);
	}
	else
		status = sendObjectEvent(state->target, kEventHIObjectInitialize, 0);

	if (status == noErr || status == eventNotHandledErr)
	{
		*outObject = state->object;
		return noErr;
	}
	CFRelease(state->object);
	return status;

allocationFailed:
	if (state)
		free(state->instances);
	free(state);
	pthread_mutex_lock(&registryLock);
	cls->instanceCount--;
	pthread_mutex_unlock(&registryLock);
	return memFullErr;
}

bool _HIObjectIsManaged(HIObjectRef object)
{
	return findObject(object) != NULL;
}

void _HIObjectAdoptEventTarget(HIObjectRef object, EventTargetRef target)
{
	struct HIObjectState* state = findObject(object);
	if (state && !state->isView && !state->externalTarget)
	{
		_HIDestroyEventTarget(state->target);
		state->target = target;
		state->externalTarget = true;
	}
}

EventTargetRef HIObjectGetEventTarget(HIObjectRef inObject)
{
	struct HIObjectState* state = findObject(inObject);

	return state ? state->target : _HIExistingObjectTarget(inObject);
}

void HIObjectPrintDebugInfo(HIObjectRef inObject)
{
	EventTargetRef target = HIObjectGetEventTarget(inObject);

	if (target)
		sendObjectEvent(target, kEventHIObjectPrintDebugInfo, kEventTargetSendToAllHandlers);
}

CFStringRef HIObjectCopyClassID(HIObjectRef inObject)
{
	struct HIObjectState* state = findObject(inObject);

	if (state)
		return CFRetain(state->cls->identifier);
	// The Control Manager's standard classes share the HIView base class.
	return _HIExistingObjectTarget(inObject) ? CFRetain(kHIViewClassID) : NULL;
}

Boolean HIObjectIsOfClass(HIObjectRef inObject, CFStringRef inObjectClassID)
{
	struct HIObjectState* state = findObject(inObject);

	if (!state)
		return inObjectClassID && _HIExistingObjectTarget(inObject) && CFEqual(inObjectClassID, kHIViewClassID);
	for (HIObjectClassRef cls = state ? state->cls : NULL; inObjectClassID && cls; cls = cls->superclass)
	{
		if (CFEqual(cls->identifier, inObjectClassID))
			return true;
	}
	return false;
}

void* HIObjectDynamicCast(HIObjectRef inObject, CFStringRef inClassID)
{
	struct HIObjectState* state = findObject(inObject);

	if (!inClassID)
		return NULL;
	if (!state)
		return _HIExistingObjectTarget(inObject) && CFEqual(inClassID, kHIViewClassID) ? inObject : NULL;
	for (size_t i = 0; i < state->depth; i++)
	{
		if (CFEqual(state->instances[i].cls->identifier, inClassID))
			return state->instances[i].data;
	}
	return state->isView && CFEqual(inClassID, kHIViewClassID) ? inObject : NULL;
}

CFStringRef _HIObjectCopyRegisteredClassID(HIObjectClassRef reference)
{
	CFStringRef identifier = NULL;
	pthread_mutex_lock(&registryLock);
	for (HIObjectClassRef cls = classes; cls; cls = cls->next)
	{
		if (cls == reference)
		{
			identifier = CFRetain(cls->identifier);
			break;
		}
	}
	pthread_mutex_unlock(&registryLock);
	return identifier;
}

OSStatus HIObjectCreateFromBundle(CFBundleRef inBundle, HIObjectRef* outObject)
{
	if (!outObject)
		return paramErr;
	*outObject = NULL;
	if (!inBundle || CFGetTypeID(inBundle) != CFBundleGetTypeID())
		return paramErr;
	CFStringRef identifier = CFBundleGetIdentifier(inBundle);
	if (!identifier)
		return paramErr;
	// GUESS: a bundle registers its principal HIObject under the bundle identifier.
	if (!CFBundleLoadExecutable(inBundle))
		return unimpErr;
	return HIObjectCreate(identifier, NULL, outObject);
}

static struct HIObjectAttributes* objectAttributes(HIObjectRef object)
{
	struct HIObjectState* state = findObject(object);
	return state ? &state->attributes : _HIControlObjectAttributes(object);
}

Boolean HIObjectIsAccessibilityIgnored(HIObjectRef inObject)
{
	struct HIObjectAttributes* attributes = objectAttributes(inObject);

	return attributes && attributes->accessibilityIgnored;
}

OSStatus HIObjectSetAccessibilityIgnored(HIObjectRef inObject, Boolean inIgnored)
{
	struct HIObjectAttributes* attributes = objectAttributes(inObject);

	if (!attributes)
		return paramErr;
	attributes->accessibilityIgnored = inIgnored != 0;
	return noErr;
}

Boolean HIObjectIsArchivingIgnored(HIObjectRef inObject)
{
	struct HIObjectAttributes* attributes = objectAttributes(inObject);

	return attributes && attributes->archivingIgnored;
}

OSStatus HIObjectSetArchivingIgnored(HIObjectRef inObject, Boolean inIgnored)
{
	struct HIObjectAttributes* attributes = objectAttributes(inObject);

	if (!attributes)
		return paramErr;
	attributes->archivingIgnored = inIgnored != 0;
	return noErr;
}

OSStatus HIObjectCopyCustomArchiveData(HIObjectRef inObject, CFDictionaryRef* outCustomData)
{
	struct HIObjectAttributes* attributes = objectAttributes(inObject);

	if (!attributes || !outCustomData)
		return paramErr;
	*outCustomData = attributes->customData ? CFRetain(attributes->customData) : NULL;
	return noErr;
}

OSStatus HIObjectSetCustomArchiveData(HIObjectRef inObject, CFDictionaryRef inCustomData)
{
	struct HIObjectAttributes* attributes = objectAttributes(inObject);

	if (!attributes || (inCustomData && CFGetTypeID(inCustomData) != CFDictionaryGetTypeID()))
		return paramErr;
	CFDictionaryRef copy = inCustomData ? CFDictionaryCreateCopy(NULL, inCustomData) : NULL;
	if (inCustomData && !copy)
		return memFullErr;
	if (attributes->customData)
		CFRelease(attributes->customData);
	attributes->customData = copy;
	return noErr;
}
#endif
