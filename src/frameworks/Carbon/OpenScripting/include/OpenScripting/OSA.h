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
 The Open Scripting Architecture: the interface every scripting component
 implements (as Component Manager components of type kOSAComponentType) and
 the functions OpenScripting provides to call it.
 Sources: Apple's Open Scripting Architecture Reference (2007,
 https://leopard-adc.pepas.com/documentation/Carbon/Reference/Open_Scripti_Architecture/)
 and Inside Macintosh: Interapplication Communication, chapter 10 (1993,
 https://developer.apple.com/library/archive/documentation/mac/IAC/IAC-422.html).
*/

#ifndef __OPENSCRIPTING_OSA_H__
#define __OPENSCRIPTING_OSA_H__

#include <CoreServices/CoreServices.h>
#include <CoreFoundation/CoreFoundation.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	kOSAComponentType                    = 'osa ',
	kOSAGenericScriptingComponentSubtype = 'scpt',
	kOSAFileType                         = 'osas',
	kOSASuite                            = 'ascr',
	kOSARecordedText                     = 'recd',
};

enum {
	// the storage type of a stored script that any scripting component can identify
	kOSAScriptResourceType = kOSAGenericScriptingComponentSubtype,
	typeOSAGenericStorage = kOSAScriptResourceType,
};

// A script ID names a compiled script, a script value or a context within one
// component instance.  The 2007 reference gives it as unsigned long, from the
// time before 64-bit Carbon; on 64-bit it is kept 32 bits wide like the other
// unsigned long typedefs that 64-bit Carbon narrowed (an inference).
#if __LP64__
typedef UInt32 OSAID;
#else
typedef unsigned long OSAID;
#endif
typedef ComponentResult OSAError;

enum {
	kOSANullScript = 0,
};

// mode flags
enum {
	kOSAModeNull                    = 0,
	kOSAModePreventGetSource        = 0x00000001,
	kOSAModeCantSwitchLayer         = 0x00000040,
	kOSAModeDoRecord                = 0x00001000,
	kOSAModeCompileIntoContext      = 0x00000002,
	kOSAModeAugmentContext          = 0x00000004,
	kOSAModeDisplayForHumans        = 0x00000008,
	kOSAModeDontStoreParent         = 0x00010000,
	kOSAModeDispatchToDirectObject  = 0x00020000,
	kOSAModeDontGetDataForArguments = 0x00040000,
	kOSAModeFullyQualifyDescriptors = 0x00080000,
	kOSANullMode                    = 0,
};

enum {
	kOSAModeNeverInteract = kAENeverInteract,
	kOSAModeCanInteract = kAECanInteract,
	kOSAModeAlwaysInteract = kAEAlwaysInteract,
	kOSAModeDontReconnect = kAEDontReconnect,
};

// OSASetProperty and OSASetHandler: do not create a variable or handler that
// does not exist yet
enum {
	kOSAModeDontDefine = 0x0001,
};

// what a component supports (component flags)
enum {
	kOSASupportsCompiling     = 0x0002,
	kOSASupportsGetSource     = 0x0004,
	kOSASupportsAECoercion    = 0x0008,
	kOSASupportsAESending     = 0x0010,
	kOSASupportsRecording     = 0x0020,
	kOSASupportsConvenience   = 0x0040,
	kOSASupportsDialects      = 0x0080,
	kOSASupportsEventHandling = 0x0100,
};

// Component Manager selectors of the OSA calls
enum {
	kOSASelectLoad                     = 0x0001,
	kOSASelectStore                    = 0x0002,
	kOSASelectExecute                  = 0x0003,
	kOSASelectDisplay                  = 0x0004,
	kOSASelectScriptError              = 0x0005,
	kOSASelectDispose                  = 0x0006,
	kOSASelectSetScriptInfo            = 0x0007,
	kOSASelectGetScriptInfo            = 0x0008,
	kOSASelectSetActiveProc            = 0x0009,
	kOSASelectGetActiveProc            = 0x000A,
	kOSASelectScriptingComponentName   = 0x0102,
	kOSASelectCompile                  = 0x0103,
	kOSASelectCopyID                   = 0x0104,
	kOSASelectCopyScript               = 0x0105,
	kOSASelectGetSource                = 0x0201,
	kOSASelectCoerceFromDesc           = 0x0301,
	kOSASelectCoerceToDesc             = 0x0302,
	kOSASelectSetSendProc              = 0x0401,
	kOSASelectGetSendProc              = 0x0402,
	kOSASelectSetCreateProc            = 0x0403,
	kOSASelectGetCreateProc            = 0x0404,
	kOSASelectSetDefaultTarget         = 0x0405,
	kOSASelectStartRecording           = 0x0501,
	kOSASelectStopRecording            = 0x0502,
	kOSASelectLoadExecute              = 0x0601,
	kOSASelectCompileExecute           = 0x0602,
	kOSASelectDoScript                 = 0x0603,
	kOSASelectSetCurrentDialect        = 0x0701,
	kOSASelectGetCurrentDialect        = 0x0702,
	kOSASelectAvailableDialects        = 0x0703,
	kOSASelectGetDialectInfo           = 0x0704,
	kOSASelectAvailableDialectCodeList = 0x0705,
	kOSASelectSetResumeDispatchProc    = 0x0801,
	kOSASelectGetResumeDispatchProc    = 0x0802,
	kOSASelectExecuteEvent             = 0x0803,
	kOSASelectDoEvent                  = 0x0804,
	kOSASelectMakeContext              = 0x0805,
	kOSASelectComponentSpecificStart   = 0x1001,
};

// OSAScriptError selectors
enum {
	kOSAErrorApp             = 'erap',
	kOSAErrorArgs            = 'erra',
	kOSAErrorBriefMessage    = 'errb',
	kOSAErrorExpectedType    = 'errt',
	kOSAErrorOffendingObject = 'erob',
	kOSAErrorPartialResult   = 'ptlr',
	kOSAErrorRange           = 'erng',
};
enum {
	kOSAErrorNumber = keyErrorNumber,
	kOSAErrorMessage = keyErrorString,
};
enum {
	typeOSAErrorRange = 'erng',
	keyOSASourceStart = 'srcs',
	keyOSASourceEnd   = 'srce',
};

// OSAGetScriptInfo and OSASetScriptInfo selectors
enum {
	kOSAScriptIsModified           = 'modi',
	kOSAScriptIsTypeCompiledScript = 'cscr',
	kOSAScriptIsTypeScriptValue    = 'valu',
	kOSAScriptIsTypeScriptContext  = 'cntx',
	kOSAScriptBestType             = 'best',
	kOSACanGetSource               = 'gsrc',
};

// dialects
enum {
	typeOSADialectInfo      = 'difo',
	keyOSADialectName       = 'dnam',
	keyOSADialectCode       = 'dcod',
	keyOSADialectLangCode   = 'dlcd',
	keyOSADialectScriptCode = 'dscd',
};

// OSASetResumeDispatchProc
enum {
	kOSAUseStandardDispatch = kAEUseStandardDispatch,
	kOSANoDispatch = kAENoDispatch,
	kOSADontUsePhac = 0x0001,
};

// hook procedures
typedef OSErr (*OSACreateAppleEventProcPtr)(AEEventClass theAEEventClass, AEEventID theAEEventID,
	const AEAddressDesc* target, short returnID, SInt32 transactionID, AppleEvent* result, SRefCon refCon);
typedef OSErr (*OSASendProcPtr)(const AppleEvent* theAppleEvent, AppleEvent* reply, AESendMode sendMode,
	AESendPriority sendPriority, SInt32 timeOutInTicks, AEIdleUPP idleProc, AEFilterUPP filterProc, SRefCon refCon);
typedef OSErr (*OSAActiveProcPtr)(SRefCon refCon);
typedef OSACreateAppleEventProcPtr OSACreateAppleEventUPP;
typedef OSASendProcPtr OSASendUPP;
typedef OSAActiveProcPtr OSAActiveUPP;

#if !__LP64__
OSACreateAppleEventUPP NewOSACreateAppleEventUPP(OSACreateAppleEventProcPtr userRoutine);
OSASendUPP NewOSASendUPP(OSASendProcPtr userRoutine);
OSAActiveUPP NewOSAActiveUPP(OSAActiveProcPtr userRoutine);
void DisposeOSACreateAppleEventUPP(OSACreateAppleEventUPP userUPP);
void DisposeOSASendUPP(OSASendUPP userUPP);
void DisposeOSAActiveUPP(OSAActiveUPP userUPP);
OSErr InvokeOSACreateAppleEventUPP(AEEventClass theAEEventClass, AEEventID theAEEventID,
	const AEAddressDesc* target, short returnID, long transactionID, AppleEvent* result, long refCon,
	OSACreateAppleEventUPP userUPP);
OSErr InvokeOSASendUPP(const AppleEvent* theAppleEvent, AppleEvent* reply, AESendMode sendMode,
	AESendPriority sendPriority, long timeOutInTicks, AEIdleUPP idleProc, AEFilterUPP filterProc, long refCon,
	OSASendUPP userUPP);
OSErr InvokeOSAActiveUPP(long refCon, OSAActiveUPP userUPP);
#else
// On Mac OS X a universal procedure pointer is the procedure itself.
static inline OSACreateAppleEventUPP NewOSACreateAppleEventUPP(OSACreateAppleEventProcPtr userRoutine) { return userRoutine; }
static inline OSASendUPP NewOSASendUPP(OSASendProcPtr userRoutine) { return userRoutine; }
static inline OSAActiveUPP NewOSAActiveUPP(OSAActiveProcPtr userRoutine) { return userRoutine; }
static inline void DisposeOSACreateAppleEventUPP(OSACreateAppleEventUPP userUPP) { (void) userUPP; }
static inline void DisposeOSASendUPP(OSASendUPP userUPP) { (void) userUPP; }
static inline void DisposeOSAActiveUPP(OSAActiveUPP userUPP) { (void) userUPP; }
static inline OSErr InvokeOSACreateAppleEventUPP(AEEventClass theAEEventClass, AEEventID theAEEventID,
	const AEAddressDesc* target, short returnID, SInt32 transactionID, AppleEvent* result, SRefCon refCon,
	OSACreateAppleEventUPP userUPP)
{
	return userUPP(theAEEventClass, theAEEventID, target, returnID, transactionID, result, refCon);
}
static inline OSErr InvokeOSASendUPP(const AppleEvent* theAppleEvent, AppleEvent* reply, AESendMode sendMode,
	AESendPriority sendPriority, SInt32 timeOutInTicks, AEIdleUPP idleProc, AEFilterUPP filterProc, SRefCon refCon,
	OSASendUPP userUPP)
{
	return userUPP(theAppleEvent, reply, sendMode, sendPriority, timeOutInTicks, idleProc, filterProc, refCon);
}
static inline OSErr InvokeOSAActiveUPP(SRefCon refCon, OSAActiveUPP userUPP) { return userUPP(refCon); }

#endif

// script debugging (Mac OS X 10.0 to 10.4)
typedef OSAID OSADebugSessionRef;
typedef OSAID OSADebugCallFrameRef;
typedef UInt32 OSAProgramState;
enum {
	eNotStarted = 0,
	eRunnable   = 1,
	eRunning    = 2,
	eStopped    = 3,
	eTerminated = 4,
};
typedef UInt32 OSADebugStepKind;
enum {
	eStepOver = 0,
	eStepIn   = 1,
	eStepOut  = 2,
	eRun      = 3,
};

// required calls
OSAError OSALoad(ComponentInstance scriptingComponent, const AEDesc* scriptData, SInt32 modeFlags, OSAID* resultingScriptID);
OSAError OSAStore(ComponentInstance scriptingComponent, OSAID scriptID, DescType desiredType, SInt32 modeFlags, AEDesc* resultingScriptData);
OSAError OSAExecute(ComponentInstance scriptingComponent, OSAID compiledScriptID, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID);
OSAError OSADisplay(ComponentInstance scriptingComponent, OSAID scriptValueID, DescType desiredType, SInt32 modeFlags, AEDesc* resultingText);
OSAError OSAScriptError(ComponentInstance scriptingComponent, OSType selector, DescType desiredType, AEDesc* resultingErrorDescription);
OSAError OSADispose(ComponentInstance scriptingComponent, OSAID scriptID);
OSAError OSASetScriptInfo(ComponentInstance scriptingComponent, OSAID scriptID, OSType selector, long value);
OSAError OSAGetScriptInfo(ComponentInstance scriptingComponent, OSAID scriptID, OSType selector, long* result);
OSAError OSASetActiveProc(ComponentInstance scriptingComponent, OSAActiveUPP activeProc, SRefCon refCon);
OSAError OSAGetActiveProc(ComponentInstance scriptingComponent, OSAActiveUPP* activeProc, SRefCon* refCon);

// compiling
OSAError OSAScriptingComponentName(ComponentInstance scriptingComponent, AEDesc* resultingScriptingComponentName);
OSAError OSACompile(ComponentInstance scriptingComponent, const AEDesc* sourceData, SInt32 modeFlags, OSAID* previousAndResultingScriptID);
OSAError OSACopyID(ComponentInstance scriptingComponent, OSAID fromID, OSAID* toID);

// source
OSAError OSAGetSource(ComponentInstance scriptingComponent, OSAID scriptID, DescType desiredType, AEDesc* resultingSourceData);
OSAError OSACopySourceString(ComponentInstance scriptingComponent, OSAID scriptID, SInt32 modeFlags, CFAttributedStringRef* result);
OSAError OSACopyDisplayString(ComponentInstance scriptingComponent, OSAID scriptID, SInt32 modeFlags, CFAttributedStringRef* result);

// coercion
OSAError OSACoerceFromDesc(ComponentInstance scriptingComponent, const AEDesc* scriptData, SInt32 modeFlags, OSAID* resultingScriptID);
OSAError OSACoerceToDesc(ComponentInstance scriptingComponent, OSAID scriptID, DescType desiredType, SInt32 modeFlags, AEDesc* result);

// sending Apple events
OSAError OSASetSendProc(ComponentInstance scriptingComponent, OSASendUPP sendProc, SRefCon refCon);
OSAError OSAGetSendProc(ComponentInstance scriptingComponent, OSASendUPP* sendProc, SRefCon* refCon);
OSAError OSASetCreateProc(ComponentInstance scriptingComponent, OSACreateAppleEventUPP createProc, SRefCon refCon);
OSAError OSAGetCreateProc(ComponentInstance scriptingComponent, OSACreateAppleEventUPP* createProc, SRefCon* refCon);
OSAError OSASetDefaultTarget(ComponentInstance scriptingComponent, const AEAddressDesc* target);

// recording
OSAError OSAStartRecording(ComponentInstance scriptingComponent, OSAID* compiledScriptToModifyID);
OSAError OSAStopRecording(ComponentInstance scriptingComponent, OSAID compiledScriptID);

// convenience
OSAError OSALoadExecute(ComponentInstance scriptingComponent, const AEDesc* scriptData, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID);
OSAError OSACompileExecute(ComponentInstance scriptingComponent, const AEDesc* sourceData, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID);
OSAError OSADoScript(ComponentInstance scriptingComponent, const AEDesc* sourceData, OSAID contextID, DescType desiredType, SInt32 modeFlags, AEDesc* resultingText);

// script files
OSAError OSALoadFile(ComponentInstance scriptingComponent, const FSRef* scriptFile, Boolean* storable, SInt32 modeFlags, OSAID* resultingScriptID);
OSAError OSAStoreFile(ComponentInstance scriptingComponent, OSAID scriptID, DescType desiredType, SInt32 modeFlags, const FSRef* scriptFile);
OSAError OSALoadExecuteFile(ComponentInstance scriptingComponent, const FSRef* scriptFile, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID);
OSAError OSADoScriptFile(ComponentInstance scriptingComponent, const FSRef* scriptFile, OSAID contextID, DescType desiredType, SInt32 modeFlags, AEDesc* resultingText);

// dialects
OSAError OSASetCurrentDialect(ComponentInstance scriptingComponent, short dialectCode);
OSAError OSAGetCurrentDialect(ComponentInstance scriptingComponent, short* resultingDialectCode);
OSAError OSAAvailableDialects(ComponentInstance scriptingComponent, AEDesc* resultingDialectInfoList);
OSAError OSAGetDialectInfo(ComponentInstance scriptingComponent, short dialectCode, OSType selector, AEDesc* resultingDialectInfo);
OSAError OSAAvailableDialectCodeList(ComponentInstance scriptingComponent, AEDesc* resultingDialectCodeList);

// event handling
OSAError OSASetResumeDispatchProc(ComponentInstance scriptingComponent, AEEventHandlerUPP resumeDispatchProc, SRefCon refCon);
OSAError OSAGetResumeDispatchProc(ComponentInstance scriptingComponent, AEEventHandlerUPP* resumeDispatchProc, SRefCon* refCon);
OSAError OSAExecuteEvent(ComponentInstance scriptingComponent, const AppleEvent* theAppleEvent, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID);
OSAError OSADoEvent(ComponentInstance scriptingComponent, const AppleEvent* theAppleEvent, OSAID contextID, SInt32 modeFlags, AppleEvent* reply);
OSAError OSAMakeContext(ComponentInstance scriptingComponent, const AEDesc* contextName, OSAID parentContext, OSAID* resultingContextID);

// debugging
OSAError OSADebuggerCreateSession(ComponentInstance scriptingComponent, OSAID inScript, OSAID inContext, OSADebugSessionRef* outSession);
OSAError OSADebuggerGetSessionState(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, AERecord* outState);
OSAError OSADebuggerSessionStep(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, OSADebugStepKind inKind);
OSAError OSADebuggerDisposeSession(ComponentInstance scriptingComponent, OSADebugSessionRef inSession);
OSAError OSADebuggerGetStatementRanges(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, AEDescList* outStatementRangeArray);
OSAError OSADebuggerGetBreakpoint(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, UInt32 inSrcOffset, OSAID* outBreakpoint);
OSAError OSADebuggerSetBreakpoint(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, UInt32 inSrcOffset, OSAID inBreakpoint);
OSAError OSADebuggerGetDefaultBreakpoint(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, OSAID* outBreakpoint);
OSAError OSADebuggerGetCurrentCallFrame(ComponentInstance scriptingComponent, OSADebugSessionRef inSession, OSADebugCallFrameRef* outCallFrame);
OSAError OSADebuggerGetCallFrameState(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCallFrame, AERecord* outState);
OSAError OSADebuggerGetVariable(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCallFrame, const AEDesc* inVariableName, OSAID* outVariable);
OSAError OSADebuggerSetVariable(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCallFrame, const AEDesc* inVariableName, OSAID inVariable);
OSAError OSADebuggerGetPreviousCallFrame(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCurrentFrame, OSADebugCallFrameRef* outPrevFrame);
OSAError OSADebuggerDisposeCallFrame(ComponentInstance scriptingComponent, OSADebugCallFrameRef inCallFrame);

#ifdef __cplusplus
}
#endif

#endif
