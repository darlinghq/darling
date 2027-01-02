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

OSAError ASSetSourceAttributes(ComponentInstance scriptingComponent, CFArrayRef sourceAttributes)
{
    if (verbose) puts("STUB: ASSetSourceAttributes called");
    return badComponentInstance;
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

/* Darling's scripting components have no OSA debugger. Preserve the Component
   Manager's error for an invalid instance. */
static OSAError debuggerUnavailable(ComponentInstance scriptingComponent)
{
    if (GetComponentVersion(scriptingComponent) == badComponentInstance)
        return badComponentInstance;
    return badComponentSelector;
}

OSAError OSADebuggerCreateSession(ComponentInstance scriptingComponent, OSAID inScript, OSAID inContext, OSADebugSessionRef* outSession)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerDisposeCallFrame(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCallFrame)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerDisposeSession(ComponentInstance scriptingComponent, OSADebugSessionRef inSession)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerGetBreakpoint(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, UInt32 inSrcOffset, OSAID* outBreakpoint)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerGetCallFrameState(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCallFrame, AERecord* outState)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerGetCurrentCallFrame(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, OSADebugCallFrameRef* outCallFrame)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerGetDefaultBreakpoint(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, OSAID* outBreakpoint)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerGetPreviousCallFrame(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCurrentFrame, OSADebugCallFrameRef* outPrevFrame)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerGetSessionState(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, AERecord* outState)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerGetStatementRanges(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, AEDescList* outStatementRangeArray)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerGetVariable(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCallFrame, const AEDesc* inVariableName, OSAID* outVariable)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerSessionStep(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, OSADebugStepKind inKind)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerSetBreakpoint(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, UInt32 inSrcOffset, OSAID inBreakpoint)
{
    return debuggerUnavailable(scriptingComponent);
}

OSAError OSADebuggerSetVariable(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCallFrame, const AEDesc* inVariableName, OSAID inVariable)
{
    return debuggerUnavailable(scriptingComponent);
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
