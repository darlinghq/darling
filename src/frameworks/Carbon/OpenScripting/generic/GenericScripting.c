/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License

/*
 The generic scripting component (type kOSAComponentType, subtype
 kOSAGenericScriptingComponentSubtype), shipped like any scripting component as a
 bundle under /System/Library/Components. It is a client of the OSA calls: it
 opens the component that owns a script (the one named by the storage type of
 stored data, else the default one, AppleScript until changed) and passes each
 request on to it. The script IDs it hands out are its own; OSAGenericToRealID and
 OSARealToGenericID translate between them and the IDs of the owning instance.

 Sources: Apple's Open Scripting Architecture Reference and Inside Macintosh:
 Interapplication Communication, chapter 10 (the generic scripting component).
 Black-box observation on macOS 26.7.3 for what they leave open; see
 tests/src/openscripting_generic_component.c.
*/

#include <CoreServices/CoreServices.h>
#include <OpenScripting/OpenScripting.h>
#include <OSAPrivateSelectors.h>
#include <stdlib.h>
#include <string.h>

// IDs of the generic component have the top two bits set, which keeps them apart from
// the IDs a scripting component hands out
#define GENERIC_ID_BASE 0xC0000000u

typedef struct {
	OSAID generic;
	ComponentInstance component;
	OSAID real;
} IDEntry;

typedef struct {
	ScriptingComponentSelector subtype;
	ComponentInstance component;
} Opened;

typedef struct {
	ScriptingComponentSelector defaultSubtype;
	Opened* opened;
	int openedCount;
	IDEntry* ids;
	int idCount;
	UInt32 nextID;
	// the component that reported the last script error
	ComponentInstance errorComponent;
	// hooks, also given to components opened later
	OSAActiveUPP activeProc;
	SRefCon activeRefCon;
	Boolean haveActiveProc;
	OSASendUPP sendProc;
	SRefCon sendRefCon;
	Boolean haveSendProc;
	OSACreateAppleEventUPP createProc;
	SRefCon createRefCon;
	Boolean haveCreateProc;
} Generic;

// ---- components ----

static OSAError openScripting(Generic* g, ScriptingComponentSelector subtype, ComponentInstance* out)
{
	for (int i = 0; i < g->openedCount; i++) {
		if (g->opened[i].subtype == subtype) {
			*out = g->opened[i].component;
			return noErr;
		}
	}
	ComponentInstance ci = OpenDefaultComponent(kOSAComponentType, subtype);
	if (ci == NULL)
		return errOSACantOpenComponent;
	Opened* more = (Opened*) realloc(g->opened, (g->openedCount + 1) * sizeof(Opened));
	if (more == NULL) {
		CloseComponent(ci);
		return memFullErr;
	}
	g->opened = more;
	g->opened[g->openedCount].subtype = subtype;
	g->opened[g->openedCount].component = ci;
	g->openedCount++;
	if (g->haveActiveProc)
		OSASetActiveProc(ci, g->activeProc, g->activeRefCon);
	if (g->haveSendProc)
		OSASetSendProc(ci, g->sendProc, g->sendRefCon);
	if (g->haveCreateProc)
		OSASetCreateProc(ci, g->createProc, g->createRefCon);
	*out = ci;
	return noErr;
}

static OSAError defaultComponent(Generic* g, ComponentInstance* out)
{
	return openScripting(g, g->defaultSubtype, out);
}

// The subtype of the component that owns script data: the storage type that ends
// generic storage data, else the data's descriptor type
static OSAError storedSubtype(const AEDesc* data, ScriptingComponentSelector* subtype)
{
	if (data == NULL)
		return paramErr;
	if (data->descriptorType != typeOSAGenericStorage) {
		*subtype = data->descriptorType;
		return noErr;
	}
	return OSAGetStorageType(data->dataHandle, subtype);
}

// The component that loads data: that of its storage type, the default one for data
// that is not in a stored form (source text)
static OSAError componentForData(Generic* g, const AEDesc* data, ComponentInstance* out)
{
	ScriptingComponentSelector subtype = 0;
	OSAError err = storedSubtype(data, &subtype);
	if (err != noErr)
		return err;
	if (data->descriptorType != typeOSAGenericStorage)
		return defaultComponent(g, out);
	return openScripting(g, subtype, out);
}

// ---- IDs ----

static IDEntry* find(Generic* g, OSAID generic)
{
	for (int i = 0; i < g->idCount; i++) {
		if (g->ids[i].generic == generic)
			return &g->ids[i];
	}
	return NULL;
}

// The generic ID of a component's ID, which is made when there is none yet
static OSAError wrap(Generic* g, ComponentInstance ci, OSAID real, OSAID* generic)
{
	if (real == kOSANullScript) {
		*generic = kOSANullScript;
		return noErr;
	}
	for (int i = 0; i < g->idCount; i++) {
		if (g->ids[i].component == ci && g->ids[i].real == real) {
			*generic = g->ids[i].generic;
			return noErr;
		}
	}
	IDEntry* more = (IDEntry*) realloc(g->ids, (g->idCount + 1) * sizeof(IDEntry));
	if (more == NULL)
		return memFullErr;
	g->ids = more;
	IDEntry* e = &g->ids[g->idCount++];
	e->generic = GENERIC_ID_BASE | ++g->nextID;
	e->component = ci;
	e->real = real;
	*generic = e->generic;
	return noErr;
}

static OSAError noteError(Generic* g, ComponentInstance ci, OSAError err)
{
	if (err == errOSAScriptError)
		g->errorComponent = ci;
	return err;
}

// The component and its ID for a generic ID. ci and real are copies, since wrap() may move the entries.
static OSAError resolve(Generic* g, OSAID generic, ComponentInstance* ci, OSAID* real)
{
	IDEntry* e = find(g, generic);
	if (e == NULL)
		return errOSAInvalidID;
	*ci = e->component;
	*real = e->real;
	return noErr;
}

// The context of a request to the component ci: the null script, or a context of that component
static OSAError resolveContext(Generic* g, OSAID generic, ComponentInstance ci, OSAID* real)
{
	*real = kOSANullScript;
	if (generic == kOSANullScript)
		return noErr;
	ComponentInstance owner;
	OSAError err = resolve(g, generic, &owner, real);
	if (err == noErr && owner != ci)
		err = errOSAComponentMismatch;
	return err;
}

// The component that runs a request in a context: the context's owner, else the default one
static OSAError componentForContext(Generic* g, OSAID context, ComponentInstance* ci, OSAID* real)
{
	*real = kOSANullScript;
	if (context == kOSANullScript)
		return defaultComponent(g, ci);
	return resolve(g, context, ci, real);
}

// A new script or value ID out of a component's request
static OSAError deliver(Generic* g, ComponentInstance ci, OSAError err, OSAID real, OSAID* result)
{
	if (err != noErr)
		return noteError(g, ci, err);
	if (result == NULL)
		return noErr;
	return wrap(g, ci, real, result);
}

// ---- the requests of the generic component (OSAGeneric.h) ----

static ComponentResult doGetDefaultScriptingComponent(Generic* g, ScriptingComponentSelector* subtype)
{
	if (subtype == NULL)
		return paramErr;
	*subtype = g->defaultSubtype;
	return noErr;
}

static ComponentResult doSetDefaultScriptingComponent(Generic* g, ScriptingComponentSelector subtype)
{
	ComponentDescription wanted = { kOSAComponentType, subtype, 0, 0, 0 };
	if (subtype == kOSAGenericScriptingComponentSubtype || subtype == 0 || FindNextComponent(NULL, &wanted) == NULL)
		return errOSACantOpenComponent;
	g->defaultSubtype = subtype;
	return noErr;
}

static ComponentResult doGetScriptingComponent(Generic* g, ScriptingComponentSelector subtype, ComponentInstance* instance)
{
	if (instance == NULL)
		return paramErr;
	return openScripting(g, subtype, instance);
}

static ComponentResult doGetScriptingComponentFromStored(Generic* g, const AEDesc* data, ScriptingComponentSelector* subtype)
{
	if (subtype == NULL)
		return paramErr;
	return storedSubtype(data, subtype);
}

static ComponentResult doGenericToRealID(Generic* g, OSAID* id, ComponentInstance* component)
{
	if (id == NULL || component == NULL)
		return paramErr;
	OSAID real;
	OSAError err = resolve(g, *id, component, &real);
	if (err == noErr)
		*id = real;
	return err;
}

static ComponentResult doRealToGenericID(Generic* g, OSAID* id, ComponentInstance component)
{
	if (id == NULL)
		return paramErr;
	for (int i = 0; i < g->openedCount; i++) {
		if (g->opened[i].component == component)
			return wrap(g, component, *id, id);
	}
	return invalidComponentID;
}

// ---- the OSA requests ----

static ComponentResult doLoad(Generic* g, const AEDesc* data, SInt32 mode, OSAID* result)
{
	ComponentInstance ci;
	OSAID real = kOSANullScript;
	OSAError err = componentForData(g, data, &ci);
	if (err != noErr)
		return err;
	err = OSALoad(ci, data, mode, &real);
	return deliver(g, ci, err, real, result);
}

static ComponentResult doStore(Generic* g, OSAID id, DescType type, SInt32 mode, AEDesc* result)
{
	ComponentInstance ci;
	OSAID real;
	OSAError err = resolve(g, id, &ci, &real);
	return err != noErr ? err : noteError(g, ci, OSAStore(ci, real, type, mode, result));
}

static ComponentResult doExecute(Generic* g, OSAID id, OSAID context, SInt32 mode, OSAID* result)
{
	ComponentInstance ci;
	OSAID real, realContext, value = kOSANullScript;
	OSAError err = resolve(g, id, &ci, &real);
	if (err == noErr)
		err = resolveContext(g, context, ci, &realContext);
	if (err != noErr)
		return err;
	err = OSAExecute(ci, real, realContext, mode, &value);
	return deliver(g, ci, err, value, result);
}

static ComponentResult doDisplay(Generic* g, OSAID id, DescType type, SInt32 mode, AEDesc* result)
{
	ComponentInstance ci;
	OSAID real;
	OSAError err = resolve(g, id, &ci, &real);
	return err != noErr ? err : OSADisplay(ci, real, type, mode, result);
}

static ComponentResult doScriptError(Generic* g, OSType selector, DescType type, AEDesc* result)
{
	ComponentInstance ci = g->errorComponent;
	if (ci == NULL) {
		OSAError err = defaultComponent(g, &ci);
		if (err != noErr)
			return err;
	}
	return OSAScriptError(ci, selector, type, result);
}

static ComponentResult doDispose(Generic* g, OSAID id)
{
	IDEntry* e = find(g, id);
	if (e == NULL)
		return errOSAInvalidID;
	OSAError err = OSADispose(e->component, e->real);
	*e = g->ids[--g->idCount];
	return err;
}

static ComponentResult doSetScriptInfo(Generic* g, OSAID id, OSType selector, long value)
{
	ComponentInstance ci;
	OSAID real;
	OSAError err = resolve(g, id, &ci, &real);
	return err != noErr ? err : OSASetScriptInfo(ci, real, selector, value);
}

static ComponentResult doGetScriptInfo(Generic* g, OSAID id, OSType selector, long* result)
{
	ComponentInstance ci;
	OSAID real;
	OSAError err = resolve(g, id, &ci, &real);
	return err != noErr ? err : OSAGetScriptInfo(ci, real, selector, result);
}

static ComponentResult doSetActiveProc(Generic* g, OSAActiveUPP proc, SRefCon refCon)
{
	g->activeProc = proc;
	g->activeRefCon = refCon;
	g->haveActiveProc = true;
	ComponentInstance ci;
	OSAError err = defaultComponent(g, &ci);
	for (int i = 0; err == noErr && i < g->openedCount; i++)
		err = OSASetActiveProc(g->opened[i].component, proc, refCon);
	return err;
}

static ComponentResult doGetActiveProc(Generic* g, OSAActiveUPP* proc, SRefCon* refCon)
{
	ComponentInstance ci;
	OSAError err = defaultComponent(g, &ci);
	return err != noErr ? err : OSAGetActiveProc(ci, proc, refCon);
}

static ComponentResult doSetSendProc(Generic* g, OSASendUPP proc, SRefCon refCon)
{
	g->sendProc = proc;
	g->sendRefCon = refCon;
	g->haveSendProc = true;
	ComponentInstance ci;
	OSAError err = defaultComponent(g, &ci);
	for (int i = 0; err == noErr && i < g->openedCount; i++)
		err = OSASetSendProc(g->opened[i].component, proc, refCon);
	return err;
}

static ComponentResult doGetSendProc(Generic* g, OSASendUPP* proc, SRefCon* refCon)
{
	ComponentInstance ci;
	OSAError err = defaultComponent(g, &ci);
	return err != noErr ? err : OSAGetSendProc(ci, proc, refCon);
}

static ComponentResult doSetCreateProc(Generic* g, OSACreateAppleEventUPP proc, SRefCon refCon)
{
	g->createProc = proc;
	g->createRefCon = refCon;
	g->haveCreateProc = true;
	ComponentInstance ci;
	OSAError err = defaultComponent(g, &ci);
	for (int i = 0; err == noErr && i < g->openedCount; i++)
		err = OSASetCreateProc(g->opened[i].component, proc, refCon);
	return err;
}

static ComponentResult doGetCreateProc(Generic* g, OSACreateAppleEventUPP* proc, SRefCon* refCon)
{
	ComponentInstance ci;
	OSAError err = defaultComponent(g, &ci);
	return err != noErr ? err : OSAGetCreateProc(ci, proc, refCon);
}

static ComponentResult doSetDefaultTarget(Generic* g, const AEAddressDesc* target)
{
	ComponentInstance ci;
	OSAError err = defaultComponent(g, &ci);
	return err != noErr ? err : OSASetDefaultTarget(ci, target);
}

// QUIRK: the generic component answers with its own name, the text "Applet" (typeChar),
// whatever the default scripting component is. Not documented. Evidence: black-box
// observation through OSAScriptingComponentName on macOS 26.7.3 (tier 2).
// Test: tests/src/openscripting_generic_component.c
static ComponentResult doScriptingComponentName(Generic* g, AEDesc* result)
{
	static const char name[] = "Applet";
	return AECreateDesc(typeChar, name, sizeof(name) - 1, result);
}

static ComponentResult doCompile(Generic* g, const AEDesc* source, SInt32 mode, OSAID* id)
{
	ComponentInstance ci;
	OSAID real = kOSANullScript;
	OSAError err;
	if (id != NULL && *id != kOSANullScript) {
		// recompiling into a script keeps its ID
		err = resolve(g, *id, &ci, &real);
		return err != noErr ? err : noteError(g, ci, OSACompile(ci, source, mode, &real));
	}
	err = defaultComponent(g, &ci);
	if (err != noErr)
		return err;
	err = OSACompile(ci, source, mode, &real);
	return deliver(g, ci, err, real, id);
}

static ComponentResult doCopyID(Generic* g, OSAID from, OSAID* to)
{
	if (to == NULL)
		return paramErr;
	ComponentInstance ci;
	OSAID real, copy = kOSANullScript;
	OSAError err = resolve(g, from, &ci, &real);
	if (err == noErr && *to != kOSANullScript)
		err = resolveContext(g, *to, ci, &copy);
	if (err != noErr)
		return err;
	err = OSACopyID(ci, real, &copy);
	return deliver(g, ci, err, copy, to);
}

static ComponentResult doGetSource(Generic* g, OSAID id, DescType type, AEDesc* result)
{
	ComponentInstance ci;
	OSAID real;
	OSAError err = resolve(g, id, &ci, &real);
	return err != noErr ? err : OSAGetSource(ci, real, type, result);
}

static ComponentResult doCoerceFromDesc(Generic* g, const AEDesc* data, SInt32 mode, OSAID* result)
{
	ComponentInstance ci;
	OSAID real = kOSANullScript;
	OSAError err = defaultComponent(g, &ci);
	if (err != noErr)
		return err;
	err = OSACoerceFromDesc(ci, data, mode, &real);
	return deliver(g, ci, err, real, result);
}

static ComponentResult doCoerceToDesc(Generic* g, OSAID id, DescType type, SInt32 mode, AEDesc* result)
{
	ComponentInstance ci;
	OSAID real;
	OSAError err = resolve(g, id, &ci, &real);
	return err != noErr ? err : OSACoerceToDesc(ci, real, type, mode, result);
}

static ComponentResult doLoadExecute(Generic* g, const AEDesc* data, OSAID context, SInt32 mode, OSAID* result)
{
	ComponentInstance ci;
	OSAID realContext, value = kOSANullScript;
	OSAError err = componentForData(g, data, &ci);
	if (err == noErr)
		err = resolveContext(g, context, ci, &realContext);
	if (err != noErr)
		return err;
	err = OSALoadExecute(ci, data, realContext, mode, &value);
	return deliver(g, ci, err, value, result);
}

static ComponentResult doCompileExecute(Generic* g, const AEDesc* source, OSAID context, SInt32 mode, OSAID* result)
{
	ComponentInstance ci;
	OSAID realContext, value = kOSANullScript;
	OSAError err = componentForContext(g, context, &ci, &realContext);
	if (err != noErr)
		return err;
	err = OSACompileExecute(ci, source, realContext, mode, &value);
	return deliver(g, ci, err, value, result);
}

static ComponentResult doDoScript(Generic* g, const AEDesc* source, OSAID context, DescType type, SInt32 mode, AEDesc* result)
{
	ComponentInstance ci;
	OSAID realContext;
	OSAError err = componentForContext(g, context, &ci, &realContext);
	return err != noErr ? err : noteError(g, ci, OSADoScript(ci, source, realContext, type, mode, result));
}

static ComponentResult doSetResumeDispatchProc(Generic* g, AEEventHandlerUPP proc, SRefCon refCon)
{
	ComponentInstance ci;
	OSAError err = defaultComponent(g, &ci);
	return err != noErr ? err : OSASetResumeDispatchProc(ci, proc, refCon);
}

static ComponentResult doGetResumeDispatchProc(Generic* g, AEEventHandlerUPP* proc, SRefCon* refCon)
{
	ComponentInstance ci;
	OSAError err = defaultComponent(g, &ci);
	return err != noErr ? err : OSAGetResumeDispatchProc(ci, proc, refCon);
}

static ComponentResult doExecuteEvent(Generic* g, const AppleEvent* event, OSAID context, SInt32 mode, OSAID* result)
{
	ComponentInstance ci;
	OSAID realContext, value = kOSANullScript;
	OSAError err = componentForContext(g, context, &ci, &realContext);
	if (err != noErr)
		return err;
	err = OSAExecuteEvent(ci, event, realContext, mode, &value);
	return deliver(g, ci, err, value, result);
}

static ComponentResult doDoEvent(Generic* g, const AppleEvent* event, OSAID context, SInt32 mode, AppleEvent* reply)
{
	ComponentInstance ci;
	OSAID realContext;
	OSAError err = componentForContext(g, context, &ci, &realContext);
	return err != noErr ? err : noteError(g, ci, OSADoEvent(ci, event, realContext, mode, reply));
}

static ComponentResult doMakeContext(Generic* g, const AEDesc* name, OSAID parent, OSAID* result)
{
	ComponentInstance ci;
	OSAID realParent, context = kOSANullScript;
	OSAError err = componentForContext(g, parent, &ci, &realParent);
	if (err != noErr)
		return err;
	err = OSAMakeContext(ci, name, realParent, &context);
	return deliver(g, ci, err, context, result);
}

// ---- AppleScript requests ----

static ComponentResult doASInit(Generic* g, SInt32 mode, UInt32 minStack, UInt32 prefStack, UInt32 maxStack, UInt32 minHeap,
	UInt32 prefHeap, UInt32 maxHeap)
{
	ComponentInstance ci;
	OSAError err = defaultComponent(g, &ci);
	return err != noErr ? err : ASInit(ci, mode, minStack, prefStack, maxStack, minHeap, prefHeap, maxHeap);
}

static ComponentResult doGetProperty(Generic* g, SInt32 mode, OSAID id, const AEDesc* name, OSAID* result)
{
	ComponentInstance ci;
	OSAID real, value = kOSANullScript;
	OSAError err = resolve(g, id, &ci, &real);
	if (err != noErr)
		return err;
	err = OSAGetProperty(ci, mode, real, name, &value);
	return deliver(g, ci, err, value, result);
}

static ComponentResult doSetProperty(Generic* g, SInt32 mode, OSAID id, const AEDesc* name, OSAID value)
{
	ComponentInstance ci;
	OSAID real, realValue;
	OSAError err = resolve(g, id, &ci, &real);
	if (err == noErr)
		err = resolveContext(g, value, ci, &realValue);
	return err != noErr ? err : noteError(g, ci, OSASetProperty(ci, mode, real, name, realValue));
}

static ComponentResult doGetPropertyNames(Generic* g, SInt32 mode, OSAID id, AEDescList* result)
{
	ComponentInstance ci;
	OSAID real;
	OSAError err = resolve(g, id, &ci, &real);
	return err != noErr ? err : OSAGetPropertyNames(ci, mode, real, result);
}

static ComponentResult doGetHandler(Generic* g, SInt32 mode, OSAID id, const AEDesc* name, OSAID* result)
{
	ComponentInstance ci;
	OSAID real, value = kOSANullScript;
	OSAError err = resolve(g, id, &ci, &real);
	if (err != noErr)
		return err;
	err = OSAGetHandler(ci, mode, real, name, &value);
	return deliver(g, ci, err, value, result);
}

static ComponentResult doSetHandler(Generic* g, SInt32 mode, OSAID id, const AEDesc* name, OSAID handler)
{
	ComponentInstance ci;
	OSAID real, realHandler;
	OSAError err = resolve(g, id, &ci, &real);
	if (err == noErr)
		err = resolveContext(g, handler, ci, &realHandler);
	return err != noErr ? err : noteError(g, ci, OSASetHandler(ci, mode, real, name, realHandler));
}

static ComponentResult doGetHandlerNames(Generic* g, SInt32 mode, OSAID id, AEDescList* result)
{
	ComponentInstance ci;
	OSAID real;
	OSAError err = resolve(g, id, &ci, &real);
	return err != noErr ? err : OSAGetHandlerNames(ci, mode, real, result);
}

// ---- the Component Manager entry point ----

static const struct {
	SInt16 what;
	ProcPtr routine;
} kRequests[] = {
	{ kGSSSelectGetDefaultScriptingComponent, (ProcPtr) doGetDefaultScriptingComponent },
	{ kGSSSelectSetDefaultScriptingComponent, (ProcPtr) doSetDefaultScriptingComponent },
	{ kGSSSelectGetScriptingComponent, (ProcPtr) doGetScriptingComponent },
	{ kGSSSelectGetScriptingComponentFromStored, (ProcPtr) doGetScriptingComponentFromStored },
	{ kGSSSelectGenericToRealID, (ProcPtr) doGenericToRealID },
	{ kGSSSelectRealToGenericID, (ProcPtr) doRealToGenericID },
	{ kOSASelectLoad, (ProcPtr) doLoad },
	{ kOSASelectStore, (ProcPtr) doStore },
	{ kOSASelectExecute, (ProcPtr) doExecute },
	{ kOSASelectDisplay, (ProcPtr) doDisplay },
	{ kOSASelectScriptError, (ProcPtr) doScriptError },
	{ kOSASelectDispose, (ProcPtr) doDispose },
	{ kOSASelectSetScriptInfo, (ProcPtr) doSetScriptInfo },
	{ kOSASelectGetScriptInfo, (ProcPtr) doGetScriptInfo },
	{ kOSASelectSetActiveProc, (ProcPtr) doSetActiveProc },
	{ kOSASelectGetActiveProc, (ProcPtr) doGetActiveProc },
	{ kOSASelectScriptingComponentName, (ProcPtr) doScriptingComponentName },
	{ kOSASelectCompile, (ProcPtr) doCompile },
	{ kOSASelectCopyID, (ProcPtr) doCopyID },
	{ kOSASelectGetSource, (ProcPtr) doGetSource },
	{ kOSASelectCoerceFromDesc, (ProcPtr) doCoerceFromDesc },
	{ kOSASelectCoerceToDesc, (ProcPtr) doCoerceToDesc },
	{ kOSASelectSetSendProc, (ProcPtr) doSetSendProc },
	{ kOSASelectGetSendProc, (ProcPtr) doGetSendProc },
	{ kOSASelectSetCreateProc, (ProcPtr) doSetCreateProc },
	{ kOSASelectGetCreateProc, (ProcPtr) doGetCreateProc },
	{ kOSASelectSetDefaultTarget, (ProcPtr) doSetDefaultTarget },
	{ kOSASelectLoadExecute, (ProcPtr) doLoadExecute },
	{ kOSASelectCompileExecute, (ProcPtr) doCompileExecute },
	{ kOSASelectDoScript, (ProcPtr) doDoScript },
	{ kOSASelectSetResumeDispatchProc, (ProcPtr) doSetResumeDispatchProc },
	{ kOSASelectGetResumeDispatchProc, (ProcPtr) doGetResumeDispatchProc },
	{ kOSASelectExecuteEvent, (ProcPtr) doExecuteEvent },
	{ kOSASelectDoEvent, (ProcPtr) doDoEvent },
	{ kOSASelectMakeContext, (ProcPtr) doMakeContext },
	{ kASSelectInit, (ProcPtr) doASInit },
	{ kDarlingOSASelectGetProperty, (ProcPtr) doGetProperty },
	{ kDarlingOSASelectSetProperty, (ProcPtr) doSetProperty },
	{ kDarlingOSASelectGetPropertyNames, (ProcPtr) doGetPropertyNames },
	{ kDarlingOSASelectGetHandler, (ProcPtr) doGetHandler },
	{ kDarlingOSASelectSetHandler, (ProcPtr) doSetHandler },
	{ kDarlingOSASelectGetHandlerNames, (ProcPtr) doGetHandlerNames },
};

static ProcPtr routineFor(SInt16 what)
{
	for (size_t i = 0; i < sizeof(kRequests) / sizeof(kRequests[0]); i++) {
		if (kRequests[i].what == what)
			return kRequests[i].routine;
	}
	return NULL;
}

static ComponentResult doCanDo(Generic* g, long selector)
{
#ifdef __ppc__
	/* CarbonCore stores the can-do selector in the high half of the PPC argument word. */
	SInt16 what = (SInt16)((unsigned long)selector >> 16);
#else
	SInt16 what = (SInt16)selector;
#endif
	switch (what) {
	case kComponentOpenSelect:
	case kComponentCloseSelect:
	case kComponentCanDoSelect:
	case kComponentVersionSelect:
		return 1;
	default:
		return routineFor(what) != NULL;
	}
}

__attribute__((visibility("default")))
ComponentResult GenericScriptingComponentDispatch(ComponentParameters* params, Handle storage)
{
	Generic* g = (Generic*) storage;

	switch (params->what) {
	case kComponentOpenSelect: {
#if __LP64__
		ComponentInstance self = (ComponentInstance) params->params[0];
#else
		ComponentInstance self;
		memcpy(&self, (const char*) params->params + params->paramSize, sizeof(self));
#endif
		g = (Generic*) calloc(1, sizeof(Generic));
		if (g == NULL)
			return memFullErr;
		g->defaultSubtype = kAppleScriptSubtype;
		SetComponentInstanceStorage(self, (Handle) g);
		return noErr;
	}
	case kComponentCloseSelect:
		if (g != NULL) {
			// closing a component disposes of its scripts
			for (int i = 0; i < g->openedCount; i++)
				CloseComponent(g->opened[i].component);
			free(g->opened);
			free(g->ids);
			free(g);
		}
		return noErr;
	case kComponentCanDoSelect:
		return CallComponentFunctionWithStorage(storage, params, (ProcPtr) doCanDo);
	case kComponentVersionSelect:
		return (ComponentResult) kGenericComponentVersion << 16;
	}

	ProcPtr routine = routineFor(params->what);
	if (routine == NULL)
		return badComponentSelector;
	if (g == NULL)
		return badComponentInstance;
	return CallComponentFunctionWithStorage(storage, params, routine);
}
