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

void* ASGetSourceStyles(void)
{
    if (verbose) puts("STUB: ASGetSourceStyles called");
    return NULL;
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

void* OSAAuthorizeEvent(void)
{
    if (verbose) puts("STUB: OSAAuthorizeEvent called");
    return NULL;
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

void* OSAFindEventHandler(void)
{
    if (verbose) puts("STUB: OSAFindEventHandler called");
    return NULL;
}

void* OSAGetCreateProgressProc(void)
{
    if (verbose) puts("STUB: OSAGetCreateProgressProc called");
    return NULL;
}

void* OSAGetEventHandler(void)
{
    if (verbose) puts("STUB: OSAGetEventHandler called");
    return NULL;
}

void* OSAGetReleaseProgressProc(void)
{
    if (verbose) puts("STUB: OSAGetReleaseProgressProc called");
    return NULL;
}

#ifndef __ppc__ // Mac OS X 10.6 and later API (OSA.h)
void* OSAGetScriptDataFromURL(void)
{
    if (verbose) puts("STUB: OSAGetScriptDataFromURL called");
    return NULL;
}
#endif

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

void* OSARequestEventAuthorization(void)
{
    if (verbose) puts("STUB: OSARequestEventAuthorization called");
    return NULL;
}

void* OSASetCreateProgressProc(void)
{
    if (verbose) puts("STUB: OSASetCreateProgressProc called");
    return NULL;
}

void* OSASetReleaseProgressProc(void)
{
    if (verbose) puts("STUB: OSASetReleaseProgressProc called");
    return NULL;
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
