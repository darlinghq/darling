/*
 This file is part of Darling.

 Copyright (C) 2021 Lubos Dolezel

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


#include <OpenScripting/OpenScripting.h>
#include <stdlib.h>
#include <stdio.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

OSAError ASCopySourceAttributes(ComponentInstance scriptingComponent, CFArrayRef* resultingSourceAttributes)
{
    if (verbose) puts("STUB: ASCopySourceAttributes called");
    return badComponentInstance;
}

OSAError ASGetSourceStyleNames(ComponentInstance scriptingComponent, SInt32 modeFlags, AEDescList* resultingSourceStyleNamesList)
{
    if (verbose) puts("STUB: ASGetSourceStyleNames called");
    return badComponentInstance;
}

void* ASGetSourceStyles(void)
{
    if (verbose) puts("STUB: ASGetSourceStyles called");
    return NULL;
}

OSAError ASInit(ComponentInstance scriptingComponent, SInt32 modeFlags, UInt32 minStackSize, UInt32 preferredStackSize, UInt32 maxStackSize, UInt32 minHeapSize, UInt32 preferredHeapSize, UInt32 maxHeapSize)
{
    if (verbose) puts("STUB: ASInit called");
    return badComponentInstance;
}

OSAError ASSetSourceAttributes(ComponentInstance scriptingComponent, CFArrayRef sourceAttributes)
{
    if (verbose) puts("STUB: ASSetSourceAttributes called");
    return badComponentInstance;
}

void* ASSetSourceStyles(void)
{
    if (verbose) puts("STUB: ASSetSourceStyles called");
    return NULL;
}

OSErr OSAAddStorageType(AEDataStorage scriptData, DescType dscType)
{
    if (verbose) puts("STUB: OSAAddStorageType called");
    return errOSASystemError;
}

void* OSAAuthorizeEvent(void)
{
    if (verbose) puts("STUB: OSAAuthorizeEvent called");
    return NULL;
}

OSAError OSAAvailableDialectCodeList(ComponentInstance scriptingComponent, AEDesc* resultingDialectCodeList)
{
    if (verbose) puts("STUB: OSAAvailableDialectCodeList called");
    return badComponentInstance;
}

OSAError OSAAvailableDialects(ComponentInstance scriptingComponent, AEDesc* resultingDialectInfoList)
{
    if (verbose) puts("STUB: OSAAvailableDialects called");
    return badComponentInstance;
}

OSAError OSACoerceFromDesc(ComponentInstance scriptingComponent, const AEDesc* scriptData, SInt32 modeFlags, OSAID* resultingScriptID)
{
    if (verbose) puts("STUB: OSACoerceFromDesc called");
    return badComponentInstance;
}

OSAError OSACoerceToDesc(ComponentInstance scriptingComponent, OSAID scriptID, DescType desiredType, SInt32 modeFlags, AEDesc* result)
{
    if (verbose) puts("STUB: OSACoerceToDesc called");
    return badComponentInstance;
}

OSAError OSACompile(ComponentInstance scriptingComponent, const AEDesc* sourceData, SInt32 modeFlags, OSAID* previousAndResultingScriptID)
{
    if (verbose) puts("STUB: OSACompile called");
    return badComponentInstance;
}

OSAError OSACompileExecute(ComponentInstance scriptingComponent, const AEDesc* sourceData, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID)
{
    if (verbose) puts("STUB: OSACompileExecute called");
    return badComponentInstance;
}

OSAError OSACopyDisplayString(ComponentInstance scriptingComponent, OSAID scriptID, SInt32 modeFlags, CFAttributedStringRef* result)
{
    if (verbose) puts("STUB: OSACopyDisplayString called");
    return badComponentInstance;
}

OSAError OSACopyID(ComponentInstance scriptingComponent, OSAID fromID, OSAID* toID)
{
    if (verbose) puts("STUB: OSACopyID called");
    return badComponentInstance;
}

void* OSACopyScript(void)
{
    if (verbose) puts("STUB: OSACopyScript called");
    return NULL;
}

OSAError OSACopyScriptingDefinition(const FSRef* ref, SInt32 modeFlags, CFDataRef* sdef)
{
    if (verbose) puts("STUB: OSACopyScriptingDefinition called");
    return errOSASystemError;
}

void* OSACopyScriptingDefinitionFromFile(void)
{
    if (verbose) puts("STUB: OSACopyScriptingDefinitionFromFile called");
    return NULL;
}

void* OSACopyScriptingDefinitionFromURL(void)
{
    if (verbose) puts("STUB: OSACopyScriptingDefinitionFromURL called");
    return NULL;
}

OSAError OSACopySourceString(ComponentInstance scriptingComponent, OSAID scriptID, SInt32 modeFlags, CFAttributedStringRef* result)
{
    if (verbose) puts("STUB: OSACopySourceString called");
    return badComponentInstance;
}

void* OSACopyURLForLibraryInDomainURL(void)
{
    if (verbose) puts("STUB: OSACopyURLForLibraryInDomainURL called");
    return NULL;
}

void* OSACopyURLForLibraryInFolderURL(void)
{
    if (verbose) puts("STUB: OSACopyURLForLibraryInFolderURL called");
    return NULL;
}

void* OSACopyURLForLibraryInScriptURL(void)
{
    if (verbose) puts("STUB: OSACopyURLForLibraryInScriptURL called");
    return NULL;
}

void* OSACopyURLForLibraryName(void)
{
    if (verbose) puts("STUB: OSACopyURLForLibraryName called");
    return NULL;
}

void* OSACreateFile(void)
{
    if (verbose) puts("STUB: OSACreateFile called");
    return NULL;
}

OSAError OSADebuggerCreateSession(ComponentInstance scriptingComponent, OSAID inScript, OSAID inContext, OSADebugSessionRef* outSession)
{
    if (verbose) puts("STUB: OSADebuggerCreateSession called");
    return badComponentInstance;
}

OSAError OSADebuggerDisposeCallFrame(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCallFrame)
{
    if (verbose) puts("STUB: OSADebuggerDisposeCallFrame called");
    return badComponentInstance;
}

OSAError OSADebuggerDisposeSession(ComponentInstance scriptingComponent, OSADebugSessionRef inSession)
{
    if (verbose) puts("STUB: OSADebuggerDisposeSession called");
    return badComponentInstance;
}

OSAError OSADebuggerGetBreakpoint(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, UInt32 inSrcOffset, OSAID* outBreakpoint)
{
    if (verbose) puts("STUB: OSADebuggerGetBreakpoint called");
    return badComponentInstance;
}

OSAError OSADebuggerGetCallFrameState(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCallFrame, AERecord* outState)
{
    if (verbose) puts("STUB: OSADebuggerGetCallFrameState called");
    return badComponentInstance;
}

OSAError OSADebuggerGetCurrentCallFrame(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, OSADebugCallFrameRef* outCallFrame)
{
    if (verbose) puts("STUB: OSADebuggerGetCurrentCallFrame called");
    return badComponentInstance;
}

OSAError OSADebuggerGetDefaultBreakpoint(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, OSAID* outBreakpoint)
{
    if (verbose) puts("STUB: OSADebuggerGetDefaultBreakpoint called");
    return badComponentInstance;
}

OSAError OSADebuggerGetPreviousCallFrame(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCurrentFrame, OSADebugCallFrameRef* outPrevFrame)
{
    if (verbose) puts("STUB: OSADebuggerGetPreviousCallFrame called");
    return badComponentInstance;
}

OSAError OSADebuggerGetSessionState(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, AERecord* outState)
{
    if (verbose) puts("STUB: OSADebuggerGetSessionState called");
    return badComponentInstance;
}

OSAError OSADebuggerGetStatementRanges(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, AEDescList* outStatementRangeArray)
{
    if (verbose) puts("STUB: OSADebuggerGetStatementRanges called");
    return badComponentInstance;
}

OSAError OSADebuggerGetVariable(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCallFrame, const AEDesc* inVariableName, OSAID* outVariable)
{
    if (verbose) puts("STUB: OSADebuggerGetVariable called");
    return badComponentInstance;
}

OSAError OSADebuggerSessionStep(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, OSADebugStepKind inKind)
{
    if (verbose) puts("STUB: OSADebuggerSessionStep called");
    return badComponentInstance;
}

OSAError OSADebuggerSetBreakpoint(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, UInt32 inSrcOffset, OSAID inBreakpoint)
{
    if (verbose) puts("STUB: OSADebuggerSetBreakpoint called");
    return badComponentInstance;
}

OSAError OSADebuggerSetVariable(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCallFrame, const AEDesc* inVariableName, OSAID inVariable)
{
    if (verbose) puts("STUB: OSADebuggerSetVariable called");
    return badComponentInstance;
}

OSAError OSADisplay(ComponentInstance scriptingComponent, OSAID scriptValueID, DescType desiredType, SInt32 modeFlags, AEDesc* resultingText)
{
    if (verbose) puts("STUB: OSADisplay called");
    return badComponentInstance;
}

OSAError OSADispose(ComponentInstance scriptingComponent, OSAID scriptID)
{
    if (verbose) puts("STUB: OSADispose called");
    return badComponentInstance;
}

OSAError OSADoEvent(ComponentInstance scriptingComponent, const AppleEvent* theAppleEvent, OSAID contextID, SInt32 modeFlags, AppleEvent* reply)
{
    if (verbose) puts("STUB: OSADoEvent called");
    return badComponentInstance;
}

OSAError OSADoScript(ComponentInstance scriptingComponent, const AEDesc* sourceData, OSAID contextID, DescType desiredType, SInt32 modeFlags, AEDesc* resultingText)
{
    if (verbose) puts("STUB: OSADoScript called");
    return badComponentInstance;
}

OSAError OSADoScriptFile(ComponentInstance scriptingComponent, const FSRef* scriptFile, OSAID contextID, DescType desiredType, SInt32 modeFlags, AEDesc* resultingText)
{
    if (verbose) puts("STUB: OSADoScriptFile called");
    return badComponentInstance;
}

OSAError OSAExecute(ComponentInstance scriptingComponent, OSAID compiledScriptID, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID)
{
    if (verbose) puts("STUB: OSAExecute called");
    return badComponentInstance;
}

OSAError OSAExecuteEvent(ComponentInstance scriptingComponent, const AppleEvent* theAppleEvent, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID)
{
    if (verbose) puts("STUB: OSAExecuteEvent called");
    return badComponentInstance;
}

void* OSAFindEventHandler(void)
{
    if (verbose) puts("STUB: OSAFindEventHandler called");
    return NULL;
}

OSAError OSAGenericToRealID(ComponentInstance genericScriptingComponent, OSAID* theScriptID, ComponentInstance* theExactComponent)
{
    if (verbose) puts("STUB: OSAGenericToRealID called");
    return badComponentInstance;
}

OSAError OSAGetActiveProc(ComponentInstance scriptingComponent, OSAActiveUPP* activeProc, SRefCon* refCon)
{
    if (verbose) puts("STUB: OSAGetActiveProc called");
    return badComponentInstance;
}

OSAError OSAGetCreateProc(ComponentInstance scriptingComponent, OSACreateAppleEventUPP* createProc, SRefCon* refCon)
{
    if (verbose) puts("STUB: OSAGetCreateProc called");
    return badComponentInstance;
}

void* OSAGetCreateProgressProc(void)
{
    if (verbose) puts("STUB: OSAGetCreateProgressProc called");
    return NULL;
}

OSAError OSAGetCurrentDialect(ComponentInstance scriptingComponent, short* resultingDialectCode)
{
    if (verbose) puts("STUB: OSAGetCurrentDialect called");
    return badComponentInstance;
}

OSAError OSAGetDefaultScriptingComponent(ComponentInstance genericScriptingComponent, ScriptingComponentSelector* scriptingSubType)
{
    if (verbose) puts("STUB: OSAGetDefaultScriptingComponent called");
    return badComponentInstance;
}

OSAError OSAGetDialectInfo(ComponentInstance scriptingComponent, short dialectCode, OSType selector, AEDesc* resultingDialectInfo)
{
    if (verbose) puts("STUB: OSAGetDialectInfo called");
    return badComponentInstance;
}

void* OSAGetEventHandler(void)
{
    if (verbose) puts("STUB: OSAGetEventHandler called");
    return NULL;
}

OSAError OSAGetHandler(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, const AEDesc* handlerName, OSAID* resultingCompiledScriptID)
{
    if (verbose) puts("STUB: OSAGetHandler called");
    return badComponentInstance;
}

OSAError OSAGetHandlerNames(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, AEDescList* resultingHandlerNames)
{
    if (verbose) puts("STUB: OSAGetHandlerNames called");
    return badComponentInstance;
}

OSAError OSAGetProperty(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, const AEDesc* variableName, OSAID* resultingScriptValueID)
{
    if (verbose) puts("STUB: OSAGetProperty called");
    return badComponentInstance;
}

OSAError OSAGetPropertyNames(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, AEDescList* resultingPropertyNames)
{
    if (verbose) puts("STUB: OSAGetPropertyNames called");
    return badComponentInstance;
}

void* OSAGetReleaseProgressProc(void)
{
    if (verbose) puts("STUB: OSAGetReleaseProgressProc called");
    return NULL;
}

OSAError OSAGetResumeDispatchProc(ComponentInstance scriptingComponent, AEEventHandlerUPP* resumeDispatchProc, SRefCon* refCon)
{
    if (verbose) puts("STUB: OSAGetResumeDispatchProc called");
    return badComponentInstance;
}

#ifndef __ppc__ // Mac OS X 10.6 and later API (OSA.h)
void* OSAGetScriptDataFromURL(void)
{
    if (verbose) puts("STUB: OSAGetScriptDataFromURL called");
    return NULL;
}
#endif

OSAError OSAGetScriptInfo(ComponentInstance scriptingComponent, OSAID scriptID, OSType selector, long* result)
{
    if (verbose) puts("STUB: OSAGetScriptInfo called");
    return badComponentInstance;
}

OSAError OSAGetScriptingComponent(ComponentInstance genericScriptingComponent, ScriptingComponentSelector scriptingSubType, ComponentInstance* scriptingInstance)
{
    if (verbose) puts("STUB: OSAGetScriptingComponent called");
    return badComponentInstance;
}

OSAError OSAGetScriptingComponentFromStored(ComponentInstance genericScriptingComponent, const AEDesc* scriptData, ScriptingComponentSelector* scriptingSubType)
{
    if (verbose) puts("STUB: OSAGetScriptingComponentFromStored called");
    return badComponentInstance;
}

OSAError OSAGetSendProc(ComponentInstance scriptingComponent, OSASendUPP* sendProc, SRefCon* refCon)
{
    if (verbose) puts("STUB: OSAGetSendProc called");
    return badComponentInstance;
}

OSAError OSAGetSource(ComponentInstance scriptingComponent, OSAID scriptID, DescType desiredType, AEDesc* resultingSourceData)
{
    if (verbose) puts("STUB: OSAGetSource called");
    return badComponentInstance;
}

OSErr OSAGetStorageType(AEDataStorage scriptData, DescType* dscType)
{
    if (verbose) puts("STUB: OSAGetStorageType called");
    return errOSASystemError;
}

OSAError OSAGetSysTerminology(ComponentInstance scriptingComponent, SInt32 modeFlags, short terminologyID, AEDesc* terminologyList)
{
    if (verbose) puts("STUB: OSAGetSysTerminology called");
    return badComponentInstance;
}

void* OSAInstallEventHandler(void)
{
    if (verbose) puts("STUB: OSAInstallEventHandler called");
    return NULL;
}

void* OSAInstallGestaltValues(void)
{
    if (verbose) puts("STUB: OSAInstallGestaltValues called");
    return NULL;
}

void* OSAInstallScriptingDescCoercions(void)
{
    if (verbose) puts("STUB: OSAInstallScriptingDescCoercions called");
    return NULL;
}

void* OSAInstallScriptingEventHandlers(void)
{
    if (verbose) puts("STUB: OSAInstallScriptingEventHandlers called");
    return NULL;
}

void* OSAInstallStdDescCoercions(void)
{
    if (verbose) puts("STUB: OSAInstallStdDescCoercions called");
    return NULL;
}

void* OSAInstallStdEventHandlers(void)
{
    if (verbose) puts("STUB: OSAInstallStdEventHandlers called");
    return NULL;
}

void* OSAInstallStdPtrCoercions(void)
{
    if (verbose) puts("STUB: OSAInstallStdPtrCoercions called");
    return NULL;
}

void* OSAInstallUnitPtrCoercions(void)
{
    if (verbose) puts("STUB: OSAInstallUnitPtrCoercions called");
    return NULL;
}

void* OSAIsEventAuthorizationRequested(void)
{
    if (verbose) puts("STUB: OSAIsEventAuthorizationRequested called");
    return NULL;
}

void* OSAIsEventAuthorized(void)
{
    if (verbose) puts("STUB: OSAIsEventAuthorized called");
    return NULL;
}

void* OSAIsScriptableBundle(void)
{
    if (verbose) puts("STUB: OSAIsScriptableBundle called");
    return NULL;
}

void* OSAIsScriptableRef(void)
{
    if (verbose) puts("STUB: OSAIsScriptableRef called");
    return NULL;
}

void* OSAIsScriptableURL(void)
{
    if (verbose) puts("STUB: OSAIsScriptableURL called");
    return NULL;
}

OSAError OSALoad(ComponentInstance scriptingComponent, const AEDesc* scriptData, SInt32 modeFlags, OSAID* resultingScriptID)
{
    if (verbose) puts("STUB: OSALoad called");
    return badComponentInstance;
}

OSAError OSALoadExecute(ComponentInstance scriptingComponent, const AEDesc* scriptData, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID)
{
    if (verbose) puts("STUB: OSALoadExecute called");
    return badComponentInstance;
}

OSAError OSALoadExecuteFile(ComponentInstance scriptingComponent, const FSRef* scriptFile, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID)
{
    if (verbose) puts("STUB: OSALoadExecuteFile called");
    return badComponentInstance;
}

OSAError OSALoadFile(ComponentInstance scriptingComponent, const FSRef* scriptFile, Boolean* storable, SInt32 modeFlags, OSAID* resultingScriptID)
{
    if (verbose) puts("STUB: OSALoadFile called");
    return badComponentInstance;
}

#ifndef __ppc__ // Mac OS X 10.6 and later API (OSA.h)
void* OSALoadScriptData(void)
{
    if (verbose) puts("STUB: OSALoadScriptData called");
    return NULL;
}
#endif

void* OSALoadScriptDataFromFile(void)
{
    if (verbose) puts("STUB: OSALoadScriptDataFromFile called");
    return NULL;
}

OSAError OSAMakeContext(ComponentInstance scriptingComponent, const AEDesc* contextName, OSAID parentContext, OSAID* resultingContextID)
{
    if (verbose) puts("STUB: OSAMakeContext called");
    return badComponentInstance;
}

OSAError OSARealToGenericID(ComponentInstance genericScriptingComponent, OSAID* theScriptID, ComponentInstance theExactComponent)
{
    if (verbose) puts("STUB: OSARealToGenericID called");
    return badComponentInstance;
}

void* OSARecordEvent(void)
{
    if (verbose) puts("STUB: OSARecordEvent called");
    return NULL;
}

void* OSARemoveEventHandler(void)
{
    if (verbose) puts("STUB: OSARemoveEventHandler called");
    return NULL;
}

OSErr OSARemoveStorageType(AEDataStorage scriptData)
{
    if (verbose) puts("STUB: OSARemoveStorageType called");
    return errOSASystemError;
}

void* OSARequestEventAuthorization(void)
{
    if (verbose) puts("STUB: OSARequestEventAuthorization called");
    return NULL;
}

OSAError OSAScriptError(ComponentInstance scriptingComponent, OSType selector, DescType desiredType, AEDesc* resultingErrorDescription)
{
    if (verbose) puts("STUB: OSAScriptError called");
    return badComponentInstance;
}

OSAError OSAScriptingComponentName(ComponentInstance scriptingComponent, AEDesc* resultingScriptingComponentName)
{
    if (verbose) puts("STUB: OSAScriptingComponentName called");
    return badComponentInstance;
}

OSAError OSASetActiveProc(ComponentInstance scriptingComponent, OSAActiveUPP activeProc, SRefCon refCon)
{
    if (verbose) puts("STUB: OSASetActiveProc called");
    return badComponentInstance;
}

OSAError OSASetCreateProc(ComponentInstance scriptingComponent, OSACreateAppleEventUPP createProc, SRefCon refCon)
{
    if (verbose) puts("STUB: OSASetCreateProc called");
    return badComponentInstance;
}

void* OSASetCreateProgressProc(void)
{
    if (verbose) puts("STUB: OSASetCreateProgressProc called");
    return NULL;
}

OSAError OSASetCurrentDialect(ComponentInstance scriptingComponent, short dialectCode)
{
    if (verbose) puts("STUB: OSASetCurrentDialect called");
    return badComponentInstance;
}

OSAError OSASetDefaultScriptingComponent(ComponentInstance genericScriptingComponent, ScriptingComponentSelector scriptingSubType)
{
    if (verbose) puts("STUB: OSASetDefaultScriptingComponent called");
    return badComponentInstance;
}

OSAError OSASetDefaultTarget(ComponentInstance scriptingComponent, const AEAddressDesc* target)
{
    if (verbose) puts("STUB: OSASetDefaultTarget called");
    return badComponentInstance;
}

OSAError OSASetHandler(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, const AEDesc* handlerName, OSAID compiledScriptID)
{
    if (verbose) puts("STUB: OSASetHandler called");
    return badComponentInstance;
}

OSAError OSASetProperty(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, const AEDesc* variableName, OSAID scriptValueID)
{
    if (verbose) puts("STUB: OSASetProperty called");
    return badComponentInstance;
}

void* OSASetReleaseProgressProc(void)
{
    if (verbose) puts("STUB: OSASetReleaseProgressProc called");
    return NULL;
}

OSAError OSASetResumeDispatchProc(ComponentInstance scriptingComponent, AEEventHandlerUPP resumeDispatchProc, SRefCon refCon)
{
    if (verbose) puts("STUB: OSASetResumeDispatchProc called");
    return badComponentInstance;
}

OSAError OSASetScriptInfo(ComponentInstance scriptingComponent, OSAID scriptID, OSType selector, long value)
{
    if (verbose) puts("STUB: OSASetScriptInfo called");
    return badComponentInstance;
}

OSAError OSASetSendProc(ComponentInstance scriptingComponent, OSASendUPP sendProc, SRefCon refCon)
{
    if (verbose) puts("STUB: OSASetSendProc called");
    return badComponentInstance;
}

OSAError OSAStartRecording(ComponentInstance scriptingComponent, OSAID* compiledScriptToModifyID)
{
    if (verbose) puts("STUB: OSAStartRecording called");
    return badComponentInstance;
}

OSAError OSAStopRecording(ComponentInstance scriptingComponent, OSAID compiledScriptID)
{
    if (verbose) puts("STUB: OSAStopRecording called");
    return badComponentInstance;
}

OSAError OSAStore(ComponentInstance scriptingComponent, OSAID scriptID, DescType desiredType, SInt32 modeFlags, AEDesc* resultingScriptData)
{
    if (verbose) puts("STUB: OSAStore called");
    return badComponentInstance;
}

OSAError OSAStoreFile(ComponentInstance scriptingComponent, OSAID scriptID, DescType desiredType, SInt32 modeFlags, const FSRef* scriptFile)
{
    if (verbose) puts("STUB: OSAStoreFile called");
    return badComponentInstance;
}

void* OSAStoreScriptDataToFile(void)
{
    if (verbose) puts("STUB: OSAStoreScriptDataToFile called");
    return NULL;
}

void* OSAStoreScriptDataToNewFile(void)
{
    if (verbose) puts("STUB: OSAStoreScriptDataToNewFile called");
    return NULL;
}

void* _HandleGDUT(void)
{
    if (verbose) puts("STUB: _HandleGDUT called");
    return NULL;
}

void* _OSACopyDisplayString(void)
{
    if (verbose) puts("STUB: _OSACopyDisplayString called");
    return NULL;
}

void* _OSACopyScriptingDefinitionFromFile(void)
{
    if (verbose) puts("STUB: _OSACopyScriptingDefinitionFromFile called");
    return NULL;
}

void* _OSACopySourceString(void)
{
    if (verbose) puts("STUB: _OSACopySourceString called");
    return NULL;
}

void* _OSACreateURL(void)
{
    if (verbose) puts("STUB: _OSACreateURL called");
    return NULL;
}

void* _OSADoScriptURL(void)
{
    if (verbose) puts("STUB: _OSADoScriptURL called");
    return NULL;
}

void* _OSALoadExecuteURL(void)
{
    if (verbose) puts("STUB: _OSALoadExecuteURL called");
    return NULL;
}

void* _OSALoadURL(void)
{
    if (verbose) puts("STUB: _OSALoadURL called");
    return NULL;
}

void* _OSAStoreScriptDataToURL(void)
{
    if (verbose) puts("STUB: _OSAStoreScriptDataToURL called");
    return NULL;
}

void* _OSAStoreURL(void)
{
    if (verbose) puts("STUB: _OSAStoreURL called");
    return NULL;
}

NSString* const OSAAppletShowStartupScreenKey = @"OSAAppletShowStartupScreen";
NSString* const OSAAppletStayOpenKey = @"OSAAppletStayOpen";
