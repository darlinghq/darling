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
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

/*
 The OSA calls that a scripting component implements. Each one is a Component
 Manager request to the component instance it is given: the call's arguments go
 into a ComponentParameters block with the request code of the call, and
 CallComponentDispatch hands the block to the component. The request codes are
 those of OSA.h, AppleScript.h and OSAGeneric.h, from Apple's Open Scripting
 Architecture Reference and Inside Macintosh: Interapplication Communication,
 chapter 10; the property and handler calls use the codes of
 OSAPrivateSelectors.h.
*/

#include <OpenScripting/OpenScripting.h>
#include <OSAPrivateSelectors.h>
#include <alloca.h>
#include <CarbonCore/MixedModeCallable.h>

// The block is laid out as Inside Macintosh: More Macintosh Toolbox, chapter 6, describes it: paramSize counts the bytes of the
// arguments, without the instance; on 64-bit machines the instance comes first and the arguments follow in order, on 32-bit ones the
// arguments come last first and the instance follows them.
static OSAError request(ComponentInstance ci, SInt16 what, const long* args, int count)
{
	ComponentParameters* params = (ComponentParameters*) alloca(sizeof(ComponentParameters) + (count + 1) * sizeof(long));

	params->flags = 0;
	params->what = what;
	params->paramSize = count * sizeof(long);
#if __LP64__
	params->params[0] = (long) ci;
	for (int i = 0; i < count; i++)
		params->params[1 + i] = args[i];
#else
	for (int i = 0; i < count; i++)
		params->params[count - 1 - i] = args[i];
	params->params[count] = (long) ci;
#endif
	return (OSAError) CallComponentDispatch(params);
}

#define ARGS(...) ((const long[]) { __VA_ARGS__ })
#define REQUEST(ci, what, ...) request(ci, what, ARGS(__VA_ARGS__), sizeof(ARGS(__VA_ARGS__)) / sizeof(long))
#define L(x) ((long) (x))

// ---- the basic calls ----

OSAError OSALoad(ComponentInstance scriptingComponent, const AEDesc* scriptData, SInt32 modeFlags, OSAID* resultingScriptID)
{
	return REQUEST(scriptingComponent, kOSASelectLoad, L(scriptData), L(modeFlags), L(resultingScriptID));
}

OSAError OSAStore(ComponentInstance scriptingComponent, OSAID scriptID, DescType desiredType, SInt32 modeFlags, AEDesc* resultingScriptData)
{
	return REQUEST(scriptingComponent, kOSASelectStore, L(scriptID), L(desiredType), L(modeFlags), L(resultingScriptData));
}

OSAError OSAExecute(ComponentInstance scriptingComponent, OSAID compiledScriptID, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID)
{
	return REQUEST(scriptingComponent, kOSASelectExecute, L(compiledScriptID), L(contextID), L(modeFlags), L(resultingScriptValueID));
}

OSAError OSADisplay(ComponentInstance scriptingComponent, OSAID scriptValueID, DescType desiredType, SInt32 modeFlags, AEDesc* resultingText)
{
	return REQUEST(scriptingComponent, kOSASelectDisplay, L(scriptValueID), L(desiredType), L(modeFlags), L(resultingText));
}

OSAError OSAScriptError(ComponentInstance scriptingComponent, OSType selector, DescType desiredType, AEDesc* resultingErrorDescription)
{
	return REQUEST(scriptingComponent, kOSASelectScriptError, L(selector), L(desiredType), L(resultingErrorDescription));
}

OSAError OSADispose(ComponentInstance scriptingComponent, OSAID scriptID)
{
	return REQUEST(scriptingComponent, kOSASelectDispose, L(scriptID));
}

OSAError OSASetScriptInfo(ComponentInstance scriptingComponent, OSAID scriptID, OSType selector, long value)
{
	return REQUEST(scriptingComponent, kOSASelectSetScriptInfo, L(scriptID), L(selector), value);
}

OSAError OSAGetScriptInfo(ComponentInstance scriptingComponent, OSAID scriptID, OSType selector, long* result)
{
	return REQUEST(scriptingComponent, kOSASelectGetScriptInfo, L(scriptID), L(selector), L(result));
}

OSAError OSASetActiveProc(ComponentInstance scriptingComponent, OSAActiveUPP activeProc, SRefCon refCon)
{
	return REQUEST(scriptingComponent, kOSASelectSetActiveProc, L(activeProc), L(refCon));
}

OSAError OSAGetActiveProc(ComponentInstance scriptingComponent, OSAActiveUPP* activeProc, SRefCon* refCon)
{
	return REQUEST(scriptingComponent, kOSASelectGetActiveProc, L(activeProc), L(refCon));
}

// ---- compiling ----

OSAError OSAScriptingComponentName(ComponentInstance scriptingComponent, AEDesc* resultingScriptingComponentName)
{
	return REQUEST(scriptingComponent, kOSASelectScriptingComponentName, L(resultingScriptingComponentName));
}

OSAError OSACompile(ComponentInstance scriptingComponent, const AEDesc* sourceData, SInt32 modeFlags, OSAID* previousAndResultingScriptID)
{
	return REQUEST(scriptingComponent, kOSASelectCompile, L(sourceData), L(modeFlags), L(previousAndResultingScriptID));
}

OSAError OSACopyID(ComponentInstance scriptingComponent, OSAID fromID, OSAID* toID)
{
	return REQUEST(scriptingComponent, kOSASelectCopyID, L(fromID), L(toID));
}

OSAError OSAGetSource(ComponentInstance scriptingComponent, OSAID scriptID, DescType desiredType, AEDesc* resultingSourceData)
{
	return REQUEST(scriptingComponent, kOSASelectGetSource, L(scriptID), L(desiredType), L(resultingSourceData));
}

// ---- coercion ----

OSAError OSACoerceFromDesc(ComponentInstance scriptingComponent, const AEDesc* scriptData, SInt32 modeFlags, OSAID* resultingScriptID)
{
	return REQUEST(scriptingComponent, kOSASelectCoerceFromDesc, L(scriptData), L(modeFlags), L(resultingScriptID));
}

OSAError OSACoerceToDesc(ComponentInstance scriptingComponent, OSAID scriptID, DescType desiredType, SInt32 modeFlags, AEDesc* result)
{
	return REQUEST(scriptingComponent, kOSASelectCoerceToDesc, L(scriptID), L(desiredType), L(modeFlags), L(result));
}

// ---- sending Apple events ----

OSAError OSASetSendProc(ComponentInstance scriptingComponent, OSASendUPP sendProc, SRefCon refCon)
{
	return REQUEST(scriptingComponent, kOSASelectSetSendProc, L(sendProc), L(refCon));
}

OSAError OSAGetSendProc(ComponentInstance scriptingComponent, OSASendUPP* sendProc, SRefCon* refCon)
{
	return REQUEST(scriptingComponent, kOSASelectGetSendProc, L(sendProc), L(refCon));
}

OSAError OSASetCreateProc(ComponentInstance scriptingComponent, OSACreateAppleEventUPP createProc, SRefCon refCon)
{
	return REQUEST(scriptingComponent, kOSASelectSetCreateProc, L(createProc), L(refCon));
}

OSAError OSAGetCreateProc(ComponentInstance scriptingComponent, OSACreateAppleEventUPP* createProc, SRefCon* refCon)
{
	return REQUEST(scriptingComponent, kOSASelectGetCreateProc, L(createProc), L(refCon));
}

OSAError OSASetDefaultTarget(ComponentInstance scriptingComponent, const AEAddressDesc* target)
{
	return REQUEST(scriptingComponent, kOSASelectSetDefaultTarget, L(target));
}

// ---- recording ----

OSAError OSAStartRecording(ComponentInstance scriptingComponent, OSAID* compiledScriptToModifyID)
{
	return REQUEST(scriptingComponent, kOSASelectStartRecording, L(compiledScriptToModifyID));
}

OSAError OSAStopRecording(ComponentInstance scriptingComponent, OSAID compiledScriptID)
{
	return REQUEST(scriptingComponent, kOSASelectStopRecording, L(compiledScriptID));
}

// ---- convenience ----

OSAError OSALoadExecute(ComponentInstance scriptingComponent, const AEDesc* scriptData, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID)
{
	return REQUEST(scriptingComponent, kOSASelectLoadExecute, L(scriptData), L(contextID), L(modeFlags), L(resultingScriptValueID));
}

OSAError OSACompileExecute(ComponentInstance scriptingComponent, const AEDesc* sourceData, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID)
{
	return REQUEST(scriptingComponent, kOSASelectCompileExecute, L(sourceData), L(contextID), L(modeFlags), L(resultingScriptValueID));
}

OSAError OSADoScript(ComponentInstance scriptingComponent, const AEDesc* sourceData, OSAID contextID, DescType desiredType, SInt32 modeFlags, AEDesc* resultingText)
{
	return REQUEST(scriptingComponent, kOSASelectDoScript, L(sourceData), L(contextID), L(desiredType), L(modeFlags), L(resultingText));
}

// ---- dialects ----

OSAError OSASetCurrentDialect(ComponentInstance scriptingComponent, short dialectCode)
{
	return REQUEST(scriptingComponent, kOSASelectSetCurrentDialect, L(dialectCode));
}

OSAError OSAGetCurrentDialect(ComponentInstance scriptingComponent, short* resultingDialectCode)
{
	return REQUEST(scriptingComponent, kOSASelectGetCurrentDialect, L(resultingDialectCode));
}

OSAError OSAAvailableDialects(ComponentInstance scriptingComponent, AEDesc* resultingDialectInfoList)
{
	return REQUEST(scriptingComponent, kOSASelectAvailableDialects, L(resultingDialectInfoList));
}

OSAError OSAGetDialectInfo(ComponentInstance scriptingComponent, short dialectCode, OSType selector, AEDesc* resultingDialectInfo)
{
	return REQUEST(scriptingComponent, kOSASelectGetDialectInfo, L(dialectCode), L(selector), L(resultingDialectInfo));
}

OSAError OSAAvailableDialectCodeList(ComponentInstance scriptingComponent, AEDesc* resultingDialectCodeList)
{
	return REQUEST(scriptingComponent, kOSASelectAvailableDialectCodeList, L(resultingDialectCodeList));
}

// ---- event handling ----

OSAError OSASetResumeDispatchProc(ComponentInstance scriptingComponent, AEEventHandlerUPP resumeDispatchProc, SRefCon refCon)
{
	return REQUEST(scriptingComponent, kOSASelectSetResumeDispatchProc, L(resumeDispatchProc), L(refCon));
}

OSAError OSAGetResumeDispatchProc(ComponentInstance scriptingComponent, AEEventHandlerUPP* resumeDispatchProc, SRefCon* refCon)
{
	return REQUEST(scriptingComponent, kOSASelectGetResumeDispatchProc, L(resumeDispatchProc), L(refCon));
}

OSAError OSAExecuteEvent(ComponentInstance scriptingComponent, const AppleEvent* theAppleEvent, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID)
{
	return REQUEST(scriptingComponent, kOSASelectExecuteEvent, L(theAppleEvent), L(contextID), L(modeFlags), L(resultingScriptValueID));
}

OSAError OSADoEvent(ComponentInstance scriptingComponent, const AppleEvent* theAppleEvent, OSAID contextID, SInt32 modeFlags, AppleEvent* reply)
{
	return REQUEST(scriptingComponent, kOSASelectDoEvent, L(theAppleEvent), L(contextID), L(modeFlags), L(reply));
}

OSAError OSAMakeContext(ComponentInstance scriptingComponent, const AEDesc* contextName, OSAID parentContext, OSAID* resultingContextID)
{
	return REQUEST(scriptingComponent, kOSASelectMakeContext, L(contextName), L(parentContext), L(resultingContextID));
}

// ---- AppleScript ----

OSAError ASInit(ComponentInstance scriptingComponent, SInt32 modeFlags, UInt32 minStackSize, UInt32 preferredStackSize, UInt32 maxStackSize,
	UInt32 minHeapSize, UInt32 preferredHeapSize, UInt32 maxHeapSize)
{
	return REQUEST(scriptingComponent, kASSelectInit, L(modeFlags), L(minStackSize), L(preferredStackSize), L(maxStackSize),
		L(minHeapSize), L(preferredHeapSize), L(maxHeapSize));
}

OSAError ASGetSourceStyleNames(ComponentInstance scriptingComponent, SInt32 modeFlags, AEDescList* resultingSourceStyleNamesList)
{
	return REQUEST(scriptingComponent, kASSelectGetSourceStyleNames, L(modeFlags), L(resultingSourceStyleNamesList));
}

// The headers declare these two for 32-bit programs; elsewhere the component does not know the requests.
struct STElement;

OSAError ASGetSourceStyles(ComponentInstance scriptingComponent, struct STElement*** resultingSourceStyles)
{
	return REQUEST(scriptingComponent, kASSelectGetSourceStyles, L(resultingSourceStyles));
}

OSAError ASSetSourceStyles(ComponentInstance scriptingComponent, struct STElement** sourceStyles)
{
	return REQUEST(scriptingComponent, kASSelectSetSourceStyles, L(sourceStyles));
}

// ---- properties and handlers (ASDebugging.h) ----

OSAError OSAGetProperty(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, const AEDesc* variableName, OSAID* resultingScriptValueID)
{
	return REQUEST(scriptingComponent, kDarlingOSASelectGetProperty, L(modeFlags), L(contextID), L(variableName), L(resultingScriptValueID));
}

OSAError OSASetProperty(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, const AEDesc* variableName, OSAID scriptValueID)
{
	return REQUEST(scriptingComponent, kDarlingOSASelectSetProperty, L(modeFlags), L(contextID), L(variableName), L(scriptValueID));
}

OSAError OSAGetPropertyNames(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, AEDescList* resultingPropertyNames)
{
	return REQUEST(scriptingComponent, kDarlingOSASelectGetPropertyNames, L(modeFlags), L(contextID), L(resultingPropertyNames));
}

OSAError OSAGetHandler(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, const AEDesc* handlerName, OSAID* resultingCompiledScriptID)
{
	return REQUEST(scriptingComponent, kDarlingOSASelectGetHandler, L(modeFlags), L(contextID), L(handlerName), L(resultingCompiledScriptID));
}

OSAError OSASetHandler(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, const AEDesc* handlerName, OSAID compiledScriptID)
{
	return REQUEST(scriptingComponent, kDarlingOSASelectSetHandler, L(modeFlags), L(contextID), L(handlerName), L(compiledScriptID));
}

OSAError OSAGetHandlerNames(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, AEDescList* resultingHandlerNames)
{
	return REQUEST(scriptingComponent, kDarlingOSASelectGetHandlerNames, L(modeFlags), L(contextID), L(resultingHandlerNames));
}

OSAError OSAGetSysTerminology(ComponentInstance scriptingComponent, SInt32 modeFlags, short terminologyID, AEDesc* terminologyList)
{
	return REQUEST(scriptingComponent, kDarlingOSASelectGetSysTerminology, L(modeFlags), L(terminologyID), L(terminologyList));
}

#if !__LP64__

OSAError OSAGetAppTerminology(ComponentInstance scriptingComponent, long modeFlags, FSSpec* fileSpec,
	short terminologyID, Boolean* didLaunch, AEDesc* terminologyList)
{
	if (!fileSpec || !terminologyList)
		return paramErr;
	if (didLaunch)
		*didLaunch = false;
	AEInitializeDesc(terminologyList);
	return REQUEST(scriptingComponent, kDarlingOSASelectGetAppTerminology, modeFlags, L(fileSpec), L(terminologyID),
		L(didLaunch), L(terminologyList));
}

OSAError ASGetAppTerminology(ComponentInstance scriptingComponent, FSSpec* fileSpec, short terminologyID,
	Boolean* didLaunch, AEDesc* terminologyList)
{
	return OSAGetAppTerminology(scriptingComponent, kOSAModeNull, fileSpec, terminologyID, didLaunch, terminologyList);
}

OSAError ASSetProperty(ComponentInstance scriptingComponent, OSAID contextID, const AEDesc* variableName,
	OSAID scriptValueID)
{
	return OSASetProperty(scriptingComponent, kOSAModeNull, contextID, variableName, scriptValueID);
}

OSAError ASGetProperty(ComponentInstance scriptingComponent, OSAID contextID, const AEDesc* variableName,
	OSAID* resultingScriptValueID)
{
	return OSAGetProperty(scriptingComponent, kOSAModeNull, contextID, variableName, resultingScriptValueID);
}

OSAError ASSetHandler(ComponentInstance scriptingComponent, OSAID contextID, const AEDesc* handlerName,
	OSAID compiledScriptID)
{
	return OSASetHandler(scriptingComponent, kOSAModeNull, contextID, handlerName, compiledScriptID);
}

OSAError ASGetHandler(ComponentInstance scriptingComponent, OSAID contextID, const AEDesc* handlerName,
	OSAID* resultingCompiledScriptID)
{
	return OSAGetHandler(scriptingComponent, kOSAModeNull, contextID, handlerName, resultingCompiledScriptID);
}

OSACreateAppleEventUPP NewOSACreateAppleEventUPP(OSACreateAppleEventProcPtr userRoutine) { return userRoutine; }
OSASendUPP NewOSASendUPP(OSASendProcPtr userRoutine) { return userRoutine; }
OSAActiveUPP NewOSAActiveUPP(OSAActiveProcPtr userRoutine) { return userRoutine; }

void DisposeOSACreateAppleEventUPP(OSACreateAppleEventUPP userUPP) {}
void DisposeOSASendUPP(OSASendUPP userUPP) {}
void DisposeOSAActiveUPP(OSAActiveUPP userUPP) {}

OSErr InvokeOSACreateAppleEventUPP(AEEventClass theAEEventClass, AEEventID theAEEventID,
	const AEAddressDesc* target, short returnID, long transactionID, AppleEvent* result, long refCon,
	OSACreateAppleEventUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(theAEEventClass, theAEEventID, target, returnID, transactionID, result, refCon);
}

OSErr InvokeOSASendUPP(const AppleEvent* theAppleEvent, AppleEvent* reply, AESendMode sendMode,
	AESendPriority sendPriority, long timeOutInTicks, AEIdleUPP idleProc, AEFilterUPP filterProc, long refCon,
	OSASendUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(theAppleEvent, reply, sendMode, sendPriority, timeOutInTicks,
		idleProc, filterProc, refCon);
}

OSErr InvokeOSAActiveUPP(long refCon, OSAActiveUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(refCon);
}

#endif

// ---- the generic scripting component (OSAGeneric.h) ----

OSAError OSAGetDefaultScriptingComponent(ComponentInstance genericScriptingComponent, ScriptingComponentSelector* scriptingSubType)
{
	return REQUEST(genericScriptingComponent, kGSSSelectGetDefaultScriptingComponent, L(scriptingSubType));
}

OSAError OSASetDefaultScriptingComponent(ComponentInstance genericScriptingComponent, ScriptingComponentSelector scriptingSubType)
{
	return REQUEST(genericScriptingComponent, kGSSSelectSetDefaultScriptingComponent, L(scriptingSubType));
}

OSAError OSAGetScriptingComponent(ComponentInstance genericScriptingComponent, ScriptingComponentSelector scriptingSubType, ComponentInstance* scriptingInstance)
{
	return REQUEST(genericScriptingComponent, kGSSSelectGetScriptingComponent, L(scriptingSubType), L(scriptingInstance));
}

OSAError OSAGetScriptingComponentFromStored(ComponentInstance genericScriptingComponent, const AEDesc* scriptData, ScriptingComponentSelector* scriptingSubType)
{
	return REQUEST(genericScriptingComponent, kGSSSelectGetScriptingComponentFromStored, L(scriptData), L(scriptingSubType));
}

OSAError OSAGenericToRealID(ComponentInstance genericScriptingComponent, OSAID* theScriptID, ComponentInstance* theExactComponent)
{
	return REQUEST(genericScriptingComponent, kGSSSelectGenericToRealID, L(theScriptID), L(theExactComponent));
}

OSAError OSARealToGenericID(ComponentInstance genericScriptingComponent, OSAID* theScriptID, ComponentInstance theExactComponent)
{
	return REQUEST(genericScriptingComponent, kGSSSelectRealToGenericID, L(theScriptID), L(theExactComponent));
}
