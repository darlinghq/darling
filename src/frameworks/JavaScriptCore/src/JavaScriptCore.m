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


#include <JavaScriptCore/JavaScriptCore.h>
#include <stdlib.h>
#include <stdio.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

void* JSCheckScriptSyntax(void)
{
    if (verbose) puts("STUB: JSCheckScriptSyntax called");
    return NULL;
}

void* JSClassCreate(void)
{
    if (verbose) puts("STUB: JSClassCreate called");
    return NULL;
}

void* JSClassRelease(void)
{
    if (verbose) puts("STUB: JSClassRelease called");
    return NULL;
}

void* JSClassRetain(void)
{
    if (verbose) puts("STUB: JSClassRetain called");
    return NULL;
}

void* JSContextCreateBacktrace(void)
{
    if (verbose) puts("STUB: JSContextCreateBacktrace called");
    return NULL;
}

void* JSContextGetGlobalContext(void)
{
    if (verbose) puts("STUB: JSContextGetGlobalContext called");
    return NULL;
}

void* JSContextGetGlobalObject(void)
{
    if (verbose) puts("STUB: JSContextGetGlobalObject called");
    return NULL;
}

void* JSContextGetGroup(void)
{
    if (verbose) puts("STUB: JSContextGetGroup called");
    return NULL;
}

void* JSContextGroupClearExecutionTimeLimit(void)
{
    if (verbose) puts("STUB: JSContextGroupClearExecutionTimeLimit called");
    return NULL;
}

void* JSContextGroupCreate(void)
{
    if (verbose) puts("STUB: JSContextGroupCreate called");
    return NULL;
}

void* JSContextGroupRelease(void)
{
    if (verbose) puts("STUB: JSContextGroupRelease called");
    return NULL;
}

void* JSContextGroupRetain(void)
{
    if (verbose) puts("STUB: JSContextGroupRetain called");
    return NULL;
}

void* JSContextGroupSetExecutionTimeLimit(void)
{
    if (verbose) puts("STUB: JSContextGroupSetExecutionTimeLimit called");
    return NULL;
}

void* JSDisableGCTimer(void)
{
    if (verbose) puts("STUB: JSDisableGCTimer called");
    return NULL;
}

void* JSEvaluateScript(void)
{
    if (verbose) puts("STUB: JSEvaluateScript called");
    return NULL;
}

void* JSGarbageCollect(void)
{
    if (verbose) puts("STUB: JSGarbageCollect called");
    return NULL;
}

void* JSGlobalContextCopyName(void)
{
    if (verbose) puts("STUB: JSGlobalContextCopyName called");
    return NULL;
}

void* JSGlobalContextCreate(void)
{
    if (verbose) puts("STUB: JSGlobalContextCreate called");
    return NULL;
}

void* JSGlobalContextCreateInGroup(void)
{
    if (verbose) puts("STUB: JSGlobalContextCreateInGroup called");
    return NULL;
}

void* JSGlobalContextGetAugmentableInspectorController(void)
{
    if (verbose) puts("STUB: JSGlobalContextGetAugmentableInspectorController called");
    return NULL;
}

void* JSGlobalContextGetDebuggerRunLoop(void)
{
    if (verbose) puts("STUB: JSGlobalContextGetDebuggerRunLoop called");
    return NULL;
}

void* JSGlobalContextGetIncludesNativeCallStackWhenReportingExceptions(void)
{
    if (verbose) puts("STUB: JSGlobalContextGetIncludesNativeCallStackWhenReportingExceptions called");
    return NULL;
}

void* JSGlobalContextGetRemoteInspectionEnabled(void)
{
    if (verbose) puts("STUB: JSGlobalContextGetRemoteInspectionEnabled called");
    return NULL;
}

void* JSGlobalContextRelease(void)
{
    if (verbose) puts("STUB: JSGlobalContextRelease called");
    return NULL;
}

void* JSGlobalContextRetain(void)
{
    if (verbose) puts("STUB: JSGlobalContextRetain called");
    return NULL;
}

void* JSGlobalContextSetDebuggerRunLoop(void)
{
    if (verbose) puts("STUB: JSGlobalContextSetDebuggerRunLoop called");
    return NULL;
}

void* JSGlobalContextSetIncludesNativeCallStackWhenReportingExceptions(void)
{
    if (verbose) puts("STUB: JSGlobalContextSetIncludesNativeCallStackWhenReportingExceptions called");
    return NULL;
}

void* JSGlobalContextSetName(void)
{
    if (verbose) puts("STUB: JSGlobalContextSetName called");
    return NULL;
}

void* JSGlobalContextSetRemoteInspectionEnabled(void)
{
    if (verbose) puts("STUB: JSGlobalContextSetRemoteInspectionEnabled called");
    return NULL;
}

void* JSObjectCallAsConstructor(void)
{
    if (verbose) puts("STUB: JSObjectCallAsConstructor called");
    return NULL;
}

void* JSObjectCallAsFunction(void)
{
    if (verbose) puts("STUB: JSObjectCallAsFunction called");
    return NULL;
}

void* JSObjectCopyPropertyNames(void)
{
    if (verbose) puts("STUB: JSObjectCopyPropertyNames called");
    return NULL;
}

void* JSObjectDeletePrivateProperty(void)
{
    if (verbose) puts("STUB: JSObjectDeletePrivateProperty called");
    return NULL;
}

void* JSObjectDeleteProperty(void)
{
    if (verbose) puts("STUB: JSObjectDeleteProperty called");
    return NULL;
}

void* JSObjectGetArrayBufferByteLength(void)
{
    if (verbose) puts("STUB: JSObjectGetArrayBufferByteLength called");
    return NULL;
}

void* JSObjectGetArrayBufferBytesPtr(void)
{
    if (verbose) puts("STUB: JSObjectGetArrayBufferBytesPtr called");
    return NULL;
}

void* JSObjectGetPrivate(void)
{
    if (verbose) puts("STUB: JSObjectGetPrivate called");
    return NULL;
}

void* JSObjectGetPrivateProperty(void)
{
    if (verbose) puts("STUB: JSObjectGetPrivateProperty called");
    return NULL;
}

void* JSObjectGetProperty(void)
{
    if (verbose) puts("STUB: JSObjectGetProperty called");
    return NULL;
}

void* JSObjectGetPropertyAtIndex(void)
{
    if (verbose) puts("STUB: JSObjectGetPropertyAtIndex called");
    return NULL;
}

void* JSObjectGetPrototype(void)
{
    if (verbose) puts("STUB: JSObjectGetPrototype called");
    return NULL;
}

void* JSObjectGetTypedArrayBuffer(void)
{
    if (verbose) puts("STUB: JSObjectGetTypedArrayBuffer called");
    return NULL;
}

void* JSObjectGetTypedArrayByteLength(void)
{
    if (verbose) puts("STUB: JSObjectGetTypedArrayByteLength called");
    return NULL;
}

void* JSObjectGetTypedArrayByteOffset(void)
{
    if (verbose) puts("STUB: JSObjectGetTypedArrayByteOffset called");
    return NULL;
}

void* JSObjectGetTypedArrayBytesPtr(void)
{
    if (verbose) puts("STUB: JSObjectGetTypedArrayBytesPtr called");
    return NULL;
}

void* JSObjectGetTypedArrayLength(void)
{
    if (verbose) puts("STUB: JSObjectGetTypedArrayLength called");
    return NULL;
}

void* JSObjectHasProperty(void)
{
    if (verbose) puts("STUB: JSObjectHasProperty called");
    return NULL;
}

void* JSObjectIsConstructor(void)
{
    if (verbose) puts("STUB: JSObjectIsConstructor called");
    return NULL;
}

void* JSObjectIsFunction(void)
{
    if (verbose) puts("STUB: JSObjectIsFunction called");
    return NULL;
}

void* JSObjectMake(void)
{
    if (verbose) puts("STUB: JSObjectMake called");
    return NULL;
}

void* JSObjectMakeArray(void)
{
    if (verbose) puts("STUB: JSObjectMakeArray called");
    return NULL;
}

void* JSObjectMakeArrayBufferWithBytesNoCopy(void)
{
    if (verbose) puts("STUB: JSObjectMakeArrayBufferWithBytesNoCopy called");
    return NULL;
}

void* JSObjectMakeConstructor(void)
{
    if (verbose) puts("STUB: JSObjectMakeConstructor called");
    return NULL;
}

void* JSObjectMakeDate(void)
{
    if (verbose) puts("STUB: JSObjectMakeDate called");
    return NULL;
}

void* JSObjectMakeError(void)
{
    if (verbose) puts("STUB: JSObjectMakeError called");
    return NULL;
}

void* JSObjectMakeFunction(void)
{
    if (verbose) puts("STUB: JSObjectMakeFunction called");
    return NULL;
}

void* JSObjectMakeFunctionWithCallback(void)
{
    if (verbose) puts("STUB: JSObjectMakeFunctionWithCallback called");
    return NULL;
}

void* JSObjectMakeRegExp(void)
{
    if (verbose) puts("STUB: JSObjectMakeRegExp called");
    return NULL;
}

void* JSObjectMakeTypedArray(void)
{
    if (verbose) puts("STUB: JSObjectMakeTypedArray called");
    return NULL;
}

void* JSObjectMakeTypedArrayWithArrayBuffer(void)
{
    if (verbose) puts("STUB: JSObjectMakeTypedArrayWithArrayBuffer called");
    return NULL;
}

void* JSObjectMakeTypedArrayWithArrayBufferAndOffset(void)
{
    if (verbose) puts("STUB: JSObjectMakeTypedArrayWithArrayBufferAndOffset called");
    return NULL;
}

void* JSObjectMakeTypedArrayWithBytesNoCopy(void)
{
    if (verbose) puts("STUB: JSObjectMakeTypedArrayWithBytesNoCopy called");
    return NULL;
}

void* JSObjectSetPrivate(void)
{
    if (verbose) puts("STUB: JSObjectSetPrivate called");
    return NULL;
}

void* JSObjectSetPrivateProperty(void)
{
    if (verbose) puts("STUB: JSObjectSetPrivateProperty called");
    return NULL;
}

void* JSObjectSetProperty(void)
{
    if (verbose) puts("STUB: JSObjectSetProperty called");
    return NULL;
}

void* JSObjectSetPropertyAtIndex(void)
{
    if (verbose) puts("STUB: JSObjectSetPropertyAtIndex called");
    return NULL;
}

void* JSObjectSetPrototype(void)
{
    if (verbose) puts("STUB: JSObjectSetPrototype called");
    return NULL;
}

void* JSPropertyNameAccumulatorAddName(void)
{
    if (verbose) puts("STUB: JSPropertyNameAccumulatorAddName called");
    return NULL;
}

void* JSPropertyNameArrayGetCount(void)
{
    if (verbose) puts("STUB: JSPropertyNameArrayGetCount called");
    return NULL;
}

void* JSPropertyNameArrayGetNameAtIndex(void)
{
    if (verbose) puts("STUB: JSPropertyNameArrayGetNameAtIndex called");
    return NULL;
}

void* JSPropertyNameArrayRelease(void)
{
    if (verbose) puts("STUB: JSPropertyNameArrayRelease called");
    return NULL;
}

void* JSPropertyNameArrayRetain(void)
{
    if (verbose) puts("STUB: JSPropertyNameArrayRetain called");
    return NULL;
}

void* JSRemoteInspectorDisableAutoStart(void)
{
    if (verbose) puts("STUB: JSRemoteInspectorDisableAutoStart called");
    return NULL;
}

void* JSRemoteInspectorGetInspectionEnabledByDefault(void)
{
    if (verbose) puts("STUB: JSRemoteInspectorGetInspectionEnabledByDefault called");
    return NULL;
}

void* JSRemoteInspectorSetInspectionEnabledByDefault(void)
{
    if (verbose) puts("STUB: JSRemoteInspectorSetInspectionEnabledByDefault called");
    return NULL;
}

void* JSRemoteInspectorSetLogToSystemConsole(void)
{
    if (verbose) puts("STUB: JSRemoteInspectorSetLogToSystemConsole called");
    return NULL;
}

void* JSRemoteInspectorSetParentProcessInformation(void)
{
    if (verbose) puts("STUB: JSRemoteInspectorSetParentProcessInformation called");
    return NULL;
}

void* JSRemoteInspectorStart(void)
{
    if (verbose) puts("STUB: JSRemoteInspectorStart called");
    return NULL;
}

void* JSReportExtraMemoryCost(void)
{
    if (verbose) puts("STUB: JSReportExtraMemoryCost called");
    return NULL;
}

void* JSScriptCreateFromString(void)
{
    if (verbose) puts("STUB: JSScriptCreateFromString called");
    return NULL;
}

void* JSScriptCreateReferencingImmortalASCIIText(void)
{
    if (verbose) puts("STUB: JSScriptCreateReferencingImmortalASCIIText called");
    return NULL;
}

void* JSScriptEvaluate(void)
{
    if (verbose) puts("STUB: JSScriptEvaluate called");
    return NULL;
}

void* JSScriptRelease(void)
{
    if (verbose) puts("STUB: JSScriptRelease called");
    return NULL;
}

void* JSScriptRetain(void)
{
    if (verbose) puts("STUB: JSScriptRetain called");
    return NULL;
}

void* JSStringCopyCFString(void)
{
    if (verbose) puts("STUB: JSStringCopyCFString called");
    return NULL;
}

void* JSStringCreateWithCFString(void)
{
    if (verbose) puts("STUB: JSStringCreateWithCFString called");
    return NULL;
}

void* JSStringCreateWithCharacters(void)
{
    if (verbose) puts("STUB: JSStringCreateWithCharacters called");
    return NULL;
}

void* JSStringCreateWithCharactersNoCopy(void)
{
    if (verbose) puts("STUB: JSStringCreateWithCharactersNoCopy called");
    return NULL;
}

void* JSStringCreateWithUTF8CString(void)
{
    if (verbose) puts("STUB: JSStringCreateWithUTF8CString called");
    return NULL;
}

void* JSStringGetCharactersPtr(void)
{
    if (verbose) puts("STUB: JSStringGetCharactersPtr called");
    return NULL;
}

void* JSStringGetLength(void)
{
    if (verbose) puts("STUB: JSStringGetLength called");
    return NULL;
}

void* JSStringGetMaximumUTF8CStringSize(void)
{
    if (verbose) puts("STUB: JSStringGetMaximumUTF8CStringSize called");
    return NULL;
}

void* JSStringGetUTF8CString(void)
{
    if (verbose) puts("STUB: JSStringGetUTF8CString called");
    return NULL;
}

void* JSStringIsEqual(void)
{
    if (verbose) puts("STUB: JSStringIsEqual called");
    return NULL;
}

void* JSStringIsEqualToUTF8CString(void)
{
    if (verbose) puts("STUB: JSStringIsEqualToUTF8CString called");
    return NULL;
}

void* JSStringRelease(void)
{
    if (verbose) puts("STUB: JSStringRelease called");
    return NULL;
}

void* JSStringRetain(void)
{
    if (verbose) puts("STUB: JSStringRetain called");
    return NULL;
}

void* JSSynchronousEdenCollectForDebugging(void)
{
    if (verbose) puts("STUB: JSSynchronousEdenCollectForDebugging called");
    return NULL;
}

void* JSSynchronousGarbageCollectForDebugging(void)
{
    if (verbose) puts("STUB: JSSynchronousGarbageCollectForDebugging called");
    return NULL;
}

void* JSValueCreateJSONString(void)
{
    if (verbose) puts("STUB: JSValueCreateJSONString called");
    return NULL;
}

void* JSValueGetType(void)
{
    if (verbose) puts("STUB: JSValueGetType called");
    return NULL;
}

void* JSValueGetTypedArrayType(void)
{
    if (verbose) puts("STUB: JSValueGetTypedArrayType called");
    return NULL;
}

void* JSValueIsArray(void)
{
    if (verbose) puts("STUB: JSValueIsArray called");
    return NULL;
}

void* JSValueIsBoolean(void)
{
    if (verbose) puts("STUB: JSValueIsBoolean called");
    return NULL;
}

void* JSValueIsDate(void)
{
    if (verbose) puts("STUB: JSValueIsDate called");
    return NULL;
}

void* JSValueIsEqual(void)
{
    if (verbose) puts("STUB: JSValueIsEqual called");
    return NULL;
}

void* JSValueIsInstanceOfConstructor(void)
{
    if (verbose) puts("STUB: JSValueIsInstanceOfConstructor called");
    return NULL;
}

void* JSValueIsNull(void)
{
    if (verbose) puts("STUB: JSValueIsNull called");
    return NULL;
}

void* JSValueIsNumber(void)
{
    if (verbose) puts("STUB: JSValueIsNumber called");
    return NULL;
}

void* JSValueIsObject(void)
{
    if (verbose) puts("STUB: JSValueIsObject called");
    return NULL;
}

void* JSValueIsObjectOfClass(void)
{
    if (verbose) puts("STUB: JSValueIsObjectOfClass called");
    return NULL;
}

void* JSValueIsStrictEqual(void)
{
    if (verbose) puts("STUB: JSValueIsStrictEqual called");
    return NULL;
}

void* JSValueIsString(void)
{
    if (verbose) puts("STUB: JSValueIsString called");
    return NULL;
}

void* JSValueIsUndefined(void)
{
    if (verbose) puts("STUB: JSValueIsUndefined called");
    return NULL;
}

void* JSValueMakeBoolean(void)
{
    if (verbose) puts("STUB: JSValueMakeBoolean called");
    return NULL;
}

void* JSValueMakeFromJSONString(void)
{
    if (verbose) puts("STUB: JSValueMakeFromJSONString called");
    return NULL;
}

void* JSValueMakeNull(void)
{
    if (verbose) puts("STUB: JSValueMakeNull called");
    return NULL;
}

void* JSValueMakeNumber(void)
{
    if (verbose) puts("STUB: JSValueMakeNumber called");
    return NULL;
}

void* JSValueMakeString(void)
{
    if (verbose) puts("STUB: JSValueMakeString called");
    return NULL;
}

void* JSValueMakeUndefined(void)
{
    if (verbose) puts("STUB: JSValueMakeUndefined called");
    return NULL;
}

void* JSValueProtect(void)
{
    if (verbose) puts("STUB: JSValueProtect called");
    return NULL;
}

void* JSValueToBoolean(void)
{
    if (verbose) puts("STUB: JSValueToBoolean called");
    return NULL;
}

void* JSValueToNumber(void)
{
    if (verbose) puts("STUB: JSValueToNumber called");
    return NULL;
}

void* JSValueToObject(void)
{
    if (verbose) puts("STUB: JSValueToObject called");
    return NULL;
}

void* JSValueToStringCopy(void)
{
    if (verbose) puts("STUB: JSValueToStringCopy called");
    return NULL;
}

void* JSValueUnprotect(void)
{
    if (verbose) puts("STUB: JSValueUnprotect called");
    return NULL;
}

void* JSWeakObjectMapClear(void)
{
    if (verbose) puts("STUB: JSWeakObjectMapClear called");
    return NULL;
}

void* JSWeakObjectMapCreate(void)
{
    if (verbose) puts("STUB: JSWeakObjectMapCreate called");
    return NULL;
}

void* JSWeakObjectMapGet(void)
{
    if (verbose) puts("STUB: JSWeakObjectMapGet called");
    return NULL;
}

void* JSWeakObjectMapRemove(void)
{
    if (verbose) puts("STUB: JSWeakObjectMapRemove called");
    return NULL;
}

void* JSWeakObjectMapSet(void)
{
    if (verbose) puts("STUB: JSWeakObjectMapSet called");
    return NULL;
}

void* WTFCrash(void)
{
    if (verbose) puts("STUB: WTFCrash called");
    return NULL;
}

void* WTFCrashWithSecurityImplication(void)
{
    if (verbose) puts("STUB: WTFCrashWithSecurityImplication called");
    return NULL;
}

void* WTFGetBacktrace(void)
{
    if (verbose) puts("STUB: WTFGetBacktrace called");
    return NULL;
}

void* WTFInitializeLogChannelStatesFromString(void)
{
    if (verbose) puts("STUB: WTFInitializeLogChannelStatesFromString called");
    return NULL;
}

void* WTFInstallReportBacktraceOnCrashHook(void)
{
    if (verbose) puts("STUB: WTFInstallReportBacktraceOnCrashHook called");
    return NULL;
}

void* WTFIsDebuggerAttached(void)
{
    if (verbose) puts("STUB: WTFIsDebuggerAttached called");
    return NULL;
}

void* WTFLog(void)
{
    if (verbose) puts("STUB: WTFLog called");
    return NULL;
}

void* WTFLogAlways(void)
{
    if (verbose) puts("STUB: WTFLogAlways called");
    return NULL;
}

void* WTFLogAlwaysAndCrash(void)
{
    if (verbose) puts("STUB: WTFLogAlwaysAndCrash called");
    return NULL;
}

void* WTFLogAlwaysV(void)
{
    if (verbose) puts("STUB: WTFLogAlwaysV called");
    return NULL;
}

void* WTFLogChannelByName(void)
{
    if (verbose) puts("STUB: WTFLogChannelByName called");
    return NULL;
}

void* WTFLogVerbose(void)
{
    if (verbose) puts("STUB: WTFLogVerbose called");
    return NULL;
}

void* WTFPrintBacktrace(void)
{
    if (verbose) puts("STUB: WTFPrintBacktrace called");
    return NULL;
}

void* WTFReportArgumentAssertionFailure(void)
{
    if (verbose) puts("STUB: WTFReportArgumentAssertionFailure called");
    return NULL;
}

void* WTFReportAssertionFailure(void)
{
    if (verbose) puts("STUB: WTFReportAssertionFailure called");
    return NULL;
}

void* WTFReportAssertionFailureWithMessage(void)
{
    if (verbose) puts("STUB: WTFReportAssertionFailureWithMessage called");
    return NULL;
}

void* WTFReportBacktrace(void)
{
    if (verbose) puts("STUB: WTFReportBacktrace called");
    return NULL;
}

void* WTFReportError(void)
{
    if (verbose) puts("STUB: WTFReportError called");
    return NULL;
}

void* WTFReportFatalError(void)
{
    if (verbose) puts("STUB: WTFReportFatalError called");
    return NULL;
}

void* WTFSetCrashHook(void)
{
    if (verbose) puts("STUB: WTFSetCrashHook called");
    return NULL;
}

void* _Z26ReportBlockedObjCExceptionP11NSException(void)
{
    if (verbose) puts("STUB: _Z26ReportBlockedObjCExceptionP11NSException called");
    return NULL;
}

void* _ZN10Deprecated11ScriptValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated11ScriptValueD0Ev called");
    return NULL;
}

void* _ZN10Deprecated11ScriptValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated11ScriptValueD1Ev called");
    return NULL;
}

void* _ZN10Deprecated11ScriptValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated11ScriptValueD2Ev called");
    return NULL;
}

void* _ZN10Deprecated12ScriptObjectC1EPN3JSC9ExecStateEPNS1_8JSObjectE(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated12ScriptObjectC1EPN3JSC9ExecStateEPNS1_8JSObjectE called");
    return NULL;
}

void* _ZN10Deprecated12ScriptObjectC1EPN3JSC9ExecStateERKNS_11ScriptValueE(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated12ScriptObjectC1EPN3JSC9ExecStateERKNS_11ScriptValueE called");
    return NULL;
}

void* _ZN10Deprecated12ScriptObjectC2EPN3JSC9ExecStateEPNS1_8JSObjectE(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated12ScriptObjectC2EPN3JSC9ExecStateEPNS1_8JSObjectE called");
    return NULL;
}

void* _ZN10Deprecated12ScriptObjectC2EPN3JSC9ExecStateERKNS_11ScriptValueE(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated12ScriptObjectC2EPN3JSC9ExecStateERKNS_11ScriptValueE called");
    return NULL;
}

void* _ZN10Deprecated18ScriptFunctionCall4callERb(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated18ScriptFunctionCall4callERb called");
    return NULL;
}

void* _ZN10Deprecated18ScriptFunctionCall4callEv(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated18ScriptFunctionCall4callEv called");
    return NULL;
}

void* _ZN10Deprecated18ScriptFunctionCallC1ERKNS_12ScriptObjectERKN3WTF6StringEPFN3JSC7JSValueEPNS8_9ExecStateES9_NS8_8CallTypeERKNS8_8CallDataES9_RKNS8_7ArgListERNS4_8NakedPtrINS8_9ExceptionEEEE(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated18ScriptFunctionCallC1ERKNS_12ScriptObjectERKN3WTF6StringEPFN3JSC7JSValueEPNS8_9ExecStateES9_NS8_8CallTypeERKNS8_8CallDataES9_RKNS8_7ArgListERNS4_8NakedPtrINS8_9ExceptionEEEE called");
    return NULL;
}

void* _ZN10Deprecated18ScriptFunctionCallC2ERKNS_12ScriptObjectERKN3WTF6StringEPFN3JSC7JSValueEPNS8_9ExecStateES9_NS8_8CallTypeERKNS8_8CallDataES9_RKNS8_7ArgListERNS4_8NakedPtrINS8_9ExceptionEEEE(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated18ScriptFunctionCallC2ERKNS_12ScriptObjectERKN3WTF6StringEPFN3JSC7JSValueEPNS8_9ExecStateES9_NS8_8CallTypeERKNS8_8CallDataES9_RKNS8_7ArgListERNS4_8NakedPtrINS8_9ExceptionEEEE called");
    return NULL;
}

void* _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEN3JSC7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEN3JSC7JSValueE called");
    return NULL;
}

void* _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEPKc(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEPKc called");
    return NULL;
}

void* _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentERKN3WTF6StringE called");
    return NULL;
}

void* _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEb(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEb called");
    return NULL;
}

void* _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEi(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEi called");
    return NULL;
}

void* _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEj(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEj called");
    return NULL;
}

void* _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEl(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEl called");
    return NULL;
}

void* _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEm(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEm called");
    return NULL;
}

void* _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEx(void)
{
    if (verbose) puts("STUB: _ZN10Deprecated25ScriptCallArgumentHandler14appendArgumentEx called");
    return NULL;
}

void* _ZN13OpaqueJSClassD1Ev(void)
{
    if (verbose) puts("STUB: _ZN13OpaqueJSClassD1Ev called");
    return NULL;
}

void* _ZN13OpaqueJSClassD2Ev(void)
{
    if (verbose) puts("STUB: _ZN13OpaqueJSClassD2Ev called");
    return NULL;
}

void* _ZN14OpaqueJSString6createERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN14OpaqueJSString6createERKN3WTF6StringE called");
    return NULL;
}

void* _ZN14OpaqueJSStringD1Ev(void)
{
    if (verbose) puts("STUB: _ZN14OpaqueJSStringD1Ev called");
    return NULL;
}

void* _ZN14OpaqueJSStringD2Ev(void)
{
    if (verbose) puts("STUB: _ZN14OpaqueJSStringD2Ev called");
    return NULL;
}

void* _ZN3JSC10Identifier29checkCurrentAtomicStringTableEPNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC10Identifier29checkCurrentAtomicStringTableEPNS_2VME called");
    return NULL;
}

void* _ZN3JSC10Identifier29checkCurrentAtomicStringTableEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC10Identifier29checkCurrentAtomicStringTableEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC10Identifier3addEPNS_2VMEPKc(void)
{
    if (verbose) puts("STUB: _ZN3JSC10Identifier3addEPNS_2VMEPKc called");
    return NULL;
}

void* _ZN3JSC10Identifier3addEPNS_9ExecStateEPKc(void)
{
    if (verbose) puts("STUB: _ZN3JSC10Identifier3addEPNS_9ExecStateEPKc called");
    return NULL;
}

void* _ZN3JSC10Identifier4fromEPNS_9ExecStateEi(void)
{
    if (verbose) puts("STUB: _ZN3JSC10Identifier4fromEPNS_9ExecStateEi called");
    return NULL;
}

void* _ZN3JSC10Identifier4fromEPNS_9ExecStateEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC10Identifier4fromEPNS_9ExecStateEj called");
    return NULL;
}

void* _ZN3JSC10JSDataView6createEPNS_9ExecStateEPNS_9StructureEN3WTF10PassRefPtrINS_11ArrayBufferEEEjj(void)
{
    if (verbose) puts("STUB: _ZN3JSC10JSDataView6createEPNS_9ExecStateEPNS_9StructureEN3WTF10PassRefPtrINS_11ArrayBufferEEEjj called");
    return NULL;
}

void* _ZN3JSC10JSFunction11displayNameERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC10JSFunction11displayNameERNS_2VME called");
    return NULL;
}

void* _ZN3JSC10JSFunction21createBuiltinFunctionERNS_2VMEPNS_18FunctionExecutableEPNS_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC10JSFunction21createBuiltinFunctionERNS_2VMEPNS_18FunctionExecutableEPNS_14JSGlobalObjectE called");
    return NULL;
}

void* _ZN3JSC10JSFunction4nameERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC10JSFunction4nameERNS_2VME called");
    return NULL;
}

void* _ZN3JSC10JSFunction6createERNS_2VMEPNS_14JSGlobalObjectEiRKN3WTF6StringEPFxPNS_9ExecStateEENS_9IntrinsicESC_PKNS_6DOMJIT9SignatureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC10JSFunction6createERNS_2VMEPNS_14JSGlobalObjectEiRKN3WTF6StringEPFxPNS_9ExecStateEENS_9IntrinsicESC_PKNS_6DOMJIT9SignatureE called");
    return NULL;
}

void* _ZN3JSC10JSFunctionC1ERNS_2VMEPNS_14JSGlobalObjectEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC10JSFunctionC1ERNS_2VMEPNS_14JSGlobalObjectEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC10JSFunctionC2ERNS_2VMEPNS_14JSGlobalObjectEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC10JSFunctionC2ERNS_2VMEPNS_14JSGlobalObjectEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC10LinkBuffer27finalizeCodeWithDisassemblyEPKcz(void)
{
    if (verbose) puts("STUB: _ZN3JSC10LinkBuffer27finalizeCodeWithDisassemblyEPKcz called");
    return NULL;
}

void* _ZN3JSC10LinkBuffer30finalizeCodeWithoutDisassemblyEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC10LinkBuffer30finalizeCodeWithoutDisassemblyEv called");
    return NULL;
}

void* _ZN3JSC10LinkBuffer8linkCodeERNS_14MacroAssemblerEPvNS_20JITCompilationEffortE(void)
{
    if (verbose) puts("STUB: _ZN3JSC10LinkBuffer8linkCodeERNS_14MacroAssemblerEPvNS_20JITCompilationEffortE called");
    return NULL;
}

void* _ZN3JSC10callSetterEPNS_9ExecStateENS_7JSValueES2_S2_NS_8ECMAModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC10callSetterEPNS_9ExecStateENS_7JSValueES2_S2_NS_8ECMAModeE called");
    return NULL;
}

void* _ZN3JSC10loadModuleEPNS_9ExecStateERKN3WTF6StringENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC10loadModuleEPNS_9ExecStateERKN3WTF6StringENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC10loadModuleEPNS_9ExecStateERKNS_10SourceCodeENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC10loadModuleEPNS_9ExecStateERKNS_10SourceCodeENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer10transferToERNS_19ArrayBufferContentsE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer10transferToERNS_19ArrayBufferContentsE called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer13createAdoptedEPKvj(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer13createAdoptedEPKvj called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer15createFromBytesEPKvjON3WTF8FunctionIFvPvEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer15createFromBytesEPKvjON3WTF8FunctionIFvPvEEE called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer19createUninitializedEjj(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer19createUninitializedEjj called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer22tryCreateUninitializedEjj(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer22tryCreateUninitializedEjj called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer6createEONS_19ArrayBufferContentsE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer6createEONS_19ArrayBufferContentsE called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer6createEPKvj(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer6createEPKvj called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer6createERS0_(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer6createERS0_ called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer6createEjj(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer6createEjj called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer9shareWithERNS_19ArrayBufferContentsE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer9shareWithERNS_19ArrayBufferContentsE called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer9tryCreateEPKvj(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer9tryCreateEPKvj called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer9tryCreateERS0_(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer9tryCreateERS0_ called");
    return NULL;
}

void* _ZN3JSC11ArrayBuffer9tryCreateEjj(void)
{
    if (verbose) puts("STUB: _ZN3JSC11ArrayBuffer9tryCreateEjj called");
    return NULL;
}

void* _ZN3JSC11HandleStack4growEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC11HandleStack4growEv called");
    return NULL;
}

void* _ZN3JSC11Interpreter13dumpCallFrameEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11Interpreter13dumpCallFrameEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC11JSWithScope6createERNS_2VMEPNS_14JSGlobalObjectEPNS_8JSObjectEPNS_7JSScopeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11JSWithScope6createERNS_2VMEPNS_14JSGlobalObjectEPNS_8JSObjectEPNS_7JSScopeE called");
    return NULL;
}

void* _ZN3JSC11MarkedBlock13areMarksStaleEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC11MarkedBlock13areMarksStaleEv called");
    return NULL;
}

void* _ZN3JSC11MarkedBlock6Handle13areMarksStaleEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC11MarkedBlock6Handle13areMarksStaleEv called");
    return NULL;
}

void* _ZN3JSC11RegisterSet14stackRegistersEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC11RegisterSet14stackRegistersEv called");
    return NULL;
}

void* _ZN3JSC11RegisterSet19calleeSaveRegistersEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC11RegisterSet19calleeSaveRegistersEv called");
    return NULL;
}

void* _ZN3JSC11RegisterSet21macroScratchRegistersEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC11RegisterSet21macroScratchRegistersEv called");
    return NULL;
}

void* _ZN3JSC11RegisterSet25reservedHardwareRegistersEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC11RegisterSet25reservedHardwareRegistersEv called");
    return NULL;
}

void* _ZN3JSC11RegisterSet7allFPRsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC11RegisterSet7allFPRsEv called");
    return NULL;
}

void* _ZN3JSC11RegisterSet7allGPRsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC11RegisterSet7allGPRsEv called");
    return NULL;
}

void* _ZN3JSC11SlotVisitor13addOpaqueRootEPv(void)
{
    if (verbose) puts("STUB: _ZN3JSC11SlotVisitor13addOpaqueRootEPv called");
    return NULL;
}

void* _ZN3JSC11SlotVisitor16mergeIfNecessaryEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC11SlotVisitor16mergeIfNecessaryEv called");
    return NULL;
}

void* _ZN3JSC11SlotVisitor17appendUnbarrieredENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11SlotVisitor17appendUnbarrieredENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC11SlotVisitor29setMarkedAndAppendToMarkStackEPNS_6JSCellE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11SlotVisitor29setMarkedAndAppendToMarkStackEPNS_6JSCellE called");
    return NULL;
}

void* _ZN3JSC11SymbolTable14finishCreationERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC11SymbolTable14finishCreationERNS_2VME called");
    return NULL;
}

void* _ZN3JSC11SymbolTableC1ERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC11SymbolTableC1ERNS_2VME called");
    return NULL;
}

void* _ZN3JSC11SymbolTableC2ERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC11SymbolTableC2ERNS_2VME called");
    return NULL;
}

void* _ZN3JSC11checkSyntaxEPNS_9ExecStateERKNS_10SourceCodeEPNS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11checkSyntaxEPNS_9ExecStateERKNS_10SourceCodeEPNS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC11checkSyntaxERNS_2VMERKNS_10SourceCodeERNS_11ParserErrorE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11checkSyntaxERNS_2VMERKNS_10SourceCodeERNS_11ParserErrorE called");
    return NULL;
}

void* _ZN3JSC11createErrorEPNS_9ExecStateENS_7JSValueERKN3WTF6StringEPFS4_S6_S6_NS_11RuntimeTypeENS_13ErrorInstance28SourceTextWhereErrorOccurredEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11createErrorEPNS_9ExecStateENS_7JSValueERKN3WTF6StringEPFS4_S6_S6_NS_11RuntimeTypeENS_13ErrorInstance28SourceTextWhereErrorOccurredEE called");
    return NULL;
}

void* _ZN3JSC11createErrorEPNS_9ExecStateENS_9ErrorTypeERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11createErrorEPNS_9ExecStateENS_9ErrorTypeERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC11createErrorEPNS_9ExecStateERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11createErrorEPNS_9ExecStateERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC11regExpFlagsERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC11regExpFlagsERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC12DateInstance14finishCreationERNS_2VMEd(void)
{
    if (verbose) puts("STUB: _ZN3JSC12DateInstance14finishCreationERNS_2VMEd called");
    return NULL;
}

void* _ZN3JSC12DateInstance7destroyEPNS_6JSCellE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12DateInstance7destroyEPNS_6JSCellE called");
    return NULL;
}

void* _ZN3JSC12DateInstanceC1ERNS_2VMEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12DateInstanceC1ERNS_2VMEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC12DateInstanceC2ERNS_2VMEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12DateInstanceC2ERNS_2VMEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC12GlobalJSLockC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC12GlobalJSLockC1Ev called");
    return NULL;
}

void* _ZN3JSC12GlobalJSLockC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC12GlobalJSLockC2Ev called");
    return NULL;
}

void* _ZN3JSC12GlobalJSLockD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC12GlobalJSLockD1Ev called");
    return NULL;
}

void* _ZN3JSC12GlobalJSLockD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC12GlobalJSLockD2Ev called");
    return NULL;
}

void* _ZN3JSC12HeapVerifier15checkIfRecordedEPNS_8JSObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12HeapVerifier15checkIfRecordedEPNS_8JSObjectE called");
    return NULL;
}

void* _ZN3JSC12JSLockHolderC1EPNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC12JSLockHolderC1EPNS_2VME called");
    return NULL;
}

void* _ZN3JSC12JSLockHolderC1EPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12JSLockHolderC1EPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC12JSLockHolderC1ERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC12JSLockHolderC1ERNS_2VME called");
    return NULL;
}

void* _ZN3JSC12JSLockHolderC2EPNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC12JSLockHolderC2EPNS_2VME called");
    return NULL;
}

void* _ZN3JSC12JSLockHolderC2EPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12JSLockHolderC2EPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC12JSLockHolderC2ERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC12JSLockHolderC2ERNS_2VME called");
    return NULL;
}

void* _ZN3JSC12JSLockHolderD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC12JSLockHolderD1Ev called");
    return NULL;
}

void* _ZN3JSC12JSLockHolderD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC12JSLockHolderD2Ev called");
    return NULL;
}

void* _ZN3JSC12PrototypeMap12addPrototypeEPNS_8JSObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12PrototypeMap12addPrototypeEPNS_8JSObjectE called");
    return NULL;
}

void* _ZN3JSC12PrototypeMap32emptyObjectStructureForPrototypeEPNS_14JSGlobalObjectEPNS_8JSObjectEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC12PrototypeMap32emptyObjectStructureForPrototypeEPNS_14JSGlobalObjectEPNS_8JSObjectEj called");
    return NULL;
}

void* _ZN3JSC12PrototypeMap43emptyStructureForPrototypeFromBaseStructureEPNS_14JSGlobalObjectEPNS_8JSObjectEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12PrototypeMap43emptyStructureForPrototypeFromBaseStructureEPNS_14JSGlobalObjectEPNS_8JSObjectEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC12RegExpObject14deletePropertyEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12RegExpObject14deletePropertyEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameE called");
    return NULL;
}

void* _ZN3JSC12RegExpObject14finishCreationERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC12RegExpObject14finishCreationERNS_2VME called");
    return NULL;
}

void* _ZN3JSC12RegExpObject16getPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12RegExpObject16getPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC12RegExpObject17defineOwnPropertyEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC12RegExpObject17defineOwnPropertyEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb called");
    return NULL;
}

void* _ZN3JSC12RegExpObject23getGenericPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12RegExpObject23getGenericPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC12RegExpObject27getOwnNonIndexPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12RegExpObject27getOwnNonIndexPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC12RegExpObjectC1ERNS_2VMEPNS_9StructureEPNS_6RegExpE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12RegExpObjectC1ERNS_2VMEPNS_9StructureEPNS_6RegExpE called");
    return NULL;
}

void* _ZN3JSC12RegExpObjectC2ERNS_2VMEPNS_9StructureEPNS_6RegExpE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12RegExpObjectC2ERNS_2VMEPNS_9StructureEPNS_6RegExpE called");
    return NULL;
}

void* _ZN3JSC12SmallStrings24singleCharacterStringRepEh(void)
{
    if (verbose) puts("STUB: _ZN3JSC12SmallStrings24singleCharacterStringRepEh called");
    return NULL;
}

void* _ZN3JSC12StackVisitor13gotoNextFrameEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StackVisitor13gotoNextFrameEv called");
    return NULL;
}

void* _ZN3JSC12StackVisitorC1EPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StackVisitorC1EPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC12StackVisitorC2EPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StackVisitorC2EPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC12StringObject10putByIndexEPNS_6JSCellEPNS_9ExecStateEjNS_7JSValueEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StringObject10putByIndexEPNS_6JSCellEPNS_9ExecStateEjNS_7JSValueEb called");
    return NULL;
}

void* _ZN3JSC12StringObject14deletePropertyEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StringObject14deletePropertyEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameE called");
    return NULL;
}

void* _ZN3JSC12StringObject14finishCreationERNS_2VMEPNS_8JSStringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StringObject14finishCreationERNS_2VMEPNS_8JSStringE called");
    return NULL;
}

void* _ZN3JSC12StringObject17defineOwnPropertyEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StringObject17defineOwnPropertyEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb called");
    return NULL;
}

void* _ZN3JSC12StringObject18getOwnPropertySlotEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERNS_12PropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StringObject18getOwnPropertySlotEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERNS_12PropertySlotE called");
    return NULL;
}

void* _ZN3JSC12StringObject19getOwnPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StringObject19getOwnPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC12StringObject21deletePropertyByIndexEPNS_6JSCellEPNS_9ExecStateEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StringObject21deletePropertyByIndexEPNS_6JSCellEPNS_9ExecStateEj called");
    return NULL;
}

void* _ZN3JSC12StringObject25getOwnPropertySlotByIndexEPNS_8JSObjectEPNS_9ExecStateEjRNS_12PropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StringObject25getOwnPropertySlotByIndexEPNS_8JSObjectEPNS_9ExecStateEjRNS_12PropertySlotE called");
    return NULL;
}

void* _ZN3JSC12StringObject3putEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameENS_7JSValueERNS_15PutPropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StringObject3putEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameENS_7JSValueERNS_15PutPropertySlotE called");
    return NULL;
}

void* _ZN3JSC12StringObjectC1ERNS_2VMEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StringObjectC1ERNS_2VMEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC12StringObjectC2ERNS_2VMEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12StringObjectC2ERNS_2VMEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC12SymbolObject14finishCreationERNS_2VMEPNS_6SymbolE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12SymbolObject14finishCreationERNS_2VMEPNS_6SymbolE called");
    return NULL;
}

void* _ZN3JSC12SymbolObjectC1ERNS_2VMEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12SymbolObjectC1ERNS_2VMEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC12SymbolObjectC2ERNS_2VMEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12SymbolObjectC2ERNS_2VMEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC12TypeProfiler36typeInformationForExpressionAtOffsetENS_28TypeProfilerSearchDescriptorEjlRNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC12TypeProfiler36typeInformationForExpressionAtOffsetENS_28TypeProfilerSearchDescriptorEjlRNS_2VME called");
    return NULL;
}

void* _ZN3JSC12VMEntryScopeC1ERNS_2VMEPNS_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12VMEntryScopeC1ERNS_2VMEPNS_14JSGlobalObjectE called");
    return NULL;
}

void* _ZN3JSC12VMEntryScopeC2ERNS_2VMEPNS_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12VMEntryScopeC2ERNS_2VMEPNS_14JSGlobalObjectE called");
    return NULL;
}

void* _ZN3JSC12VMEntryScopeD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC12VMEntryScopeD1Ev called");
    return NULL;
}

void* _ZN3JSC12VMEntryScopeD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC12VMEntryScopeD2Ev called");
    return NULL;
}

void* _ZN3JSC12addErrorInfoEPNS_9ExecStateEPNS_8JSObjectEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC12addErrorInfoEPNS_9ExecStateEPNS_8JSObjectEb called");
    return NULL;
}

void* _ZN3JSC12iteratorStepEPNS_9ExecStateENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12iteratorStepEPNS_9ExecStateENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC12profiledCallEPNS_9ExecStateENS_15ProfilingReasonENS_7JSValueENS_8CallTypeERKNS_8CallDataES3_RKNS_7ArgListE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12profiledCallEPNS_9ExecStateENS_15ProfilingReasonENS_7JSValueENS_8CallTypeERKNS_8CallDataES3_RKNS_7ArgListE called");
    return NULL;
}

void* _ZN3JSC12profiledCallEPNS_9ExecStateENS_15ProfilingReasonENS_7JSValueENS_8CallTypeERKNS_8CallDataES3_RKNS_7ArgListERN3WTF8NakedPtrINS_9ExceptionEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC12profiledCallEPNS_9ExecStateENS_15ProfilingReasonENS_7JSValueENS_8CallTypeERKNS_8CallDataES3_RKNS_7ArgListERN3WTF8NakedPtrINS_9ExceptionEEE called");
    return NULL;
}

void* _ZN3JSC13BooleanObject14finishCreationERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC13BooleanObject14finishCreationERNS_2VME called");
    return NULL;
}

void* _ZN3JSC13BooleanObjectC1ERNS_2VMEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13BooleanObjectC1ERNS_2VMEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC13BooleanObjectC2ERNS_2VMEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13BooleanObjectC2ERNS_2VMEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC13ConsoleClient19printConsoleMessageENS_13MessageSourceENS_11MessageTypeENS_12MessageLevelERKN3WTF6StringES7_jj(void)
{
    if (verbose) puts("STUB: _ZN3JSC13ConsoleClient19printConsoleMessageENS_13MessageSourceENS_11MessageTypeENS_12MessageLevelERKN3WTF6StringES7_jj called");
    return NULL;
}

void* _ZN3JSC13ConsoleClient32printConsoleMessageWithArgumentsENS_13MessageSourceENS_11MessageTypeENS_12MessageLevelEPNS_9ExecStateEON3WTF6RefPtrIN9Inspector15ScriptArgumentsEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13ConsoleClient32printConsoleMessageWithArgumentsENS_13MessageSourceENS_11MessageTypeENS_12MessageLevelEPNS_9ExecStateEON3WTF6RefPtrIN9Inspector15ScriptArgumentsEEE called");
    return NULL;
}

void* _ZN3JSC13DebuggerScope6createERNS_2VMEPNS_7JSScopeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13DebuggerScope6createERNS_2VMEPNS_7JSScopeE called");
    return NULL;
}

void* _ZN3JSC13ErrorInstance17sanitizedToStringEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13ErrorInstance17sanitizedToStringEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC13InferredValue15notifyWriteSlowERNS_2VMENS_7JSValueEPKc(void)
{
    if (verbose) puts("STUB: _ZN3JSC13InferredValue15notifyWriteSlowERNS_2VMENS_7JSValueEPKc called");
    return NULL;
}

void* _ZN3JSC13InferredValue15notifyWriteSlowERNS_2VMENS_7JSValueERKNS_10FireDetailE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13InferredValue15notifyWriteSlowERNS_2VMENS_7JSValueERKNS_10FireDetailE called");
    return NULL;
}

void* _ZN3JSC13JSArrayBuffer6createERNS_2VMEPNS_9StructureEN3WTF10PassRefPtrINS_11ArrayBufferEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13JSArrayBuffer6createERNS_2VMEPNS_9StructureEN3WTF10PassRefPtrINS_11ArrayBufferEEE called");
    return NULL;
}

void* _ZN3JSC13JSFinalObject13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13JSFinalObject13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE called");
    return NULL;
}

void* _ZN3JSC13JSMapIterator14finishCreationERNS_2VMEPNS_5JSMapE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13JSMapIterator14finishCreationERNS_2VMEPNS_5JSMapE called");
    return NULL;
}

void* _ZN3JSC13JSONStringifyEPNS_9ExecStateENS_7JSValueEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC13JSONStringifyEPNS_9ExecStateENS_7JSValueEj called");
    return NULL;
}

void* _ZN3JSC13JSSetIterator10createPairEPNS_9ExecStateENS_7JSValueES3_(void)
{
    if (verbose) puts("STUB: _ZN3JSC13JSSetIterator10createPairEPNS_9ExecStateENS_7JSValueES3_ called");
    return NULL;
}

void* _ZN3JSC13JSSetIterator14finishCreationERNS_2VMEPNS_5JSSetE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13JSSetIterator14finishCreationERNS_2VMEPNS_5JSSetE called");
    return NULL;
}

void* _ZN3JSC13ShadowChicken16functionsOnStackEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13ShadowChicken16functionsOnStackEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC13WatchpointSet11fireAllSlowERNS_2VMEPKc(void)
{
    if (verbose) puts("STUB: _ZN3JSC13WatchpointSet11fireAllSlowERNS_2VMEPKc called");
    return NULL;
}

void* _ZN3JSC13WatchpointSet11fireAllSlowERNS_2VMERKNS_10FireDetailE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13WatchpointSet11fireAllSlowERNS_2VMERKNS_10FireDetailE called");
    return NULL;
}

void* _ZN3JSC13WatchpointSetC1ENS_15WatchpointStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13WatchpointSetC1ENS_15WatchpointStateE called");
    return NULL;
}

void* _ZN3JSC13WatchpointSetC2ENS_15WatchpointStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13WatchpointSetC2ENS_15WatchpointStateE called");
    return NULL;
}

void* _ZN3JSC13WatchpointSetD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC13WatchpointSetD1Ev called");
    return NULL;
}

void* _ZN3JSC13WatchpointSetD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC13WatchpointSetD2Ev called");
    return NULL;
}

void* _ZN3JSC13iteratorCloseEPNS_9ExecStateENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13iteratorCloseEPNS_9ExecStateENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC13iteratorValueEPNS_9ExecStateENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13iteratorValueEPNS_9ExecStateENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC13vmEntryToWasmEPvPNS_2VMEPNS_14ProtoCallFrameE(void)
{
    if (verbose) puts("STUB: _ZN3JSC13vmEntryToWasmEPvPNS_2VMEPNS_14ProtoCallFrameE called");
    return NULL;
}

void* _ZN3JSC14HeapStatistics13reportSuccessEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC14HeapStatistics13reportSuccessEv called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObject10globalExecEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObject10globalExecEv called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObject13clearRareDataEPNS_6JSCellE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObject13clearRareDataEPNS_6JSCellE called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObject13setGlobalThisERNS_2VMEPNS_8JSObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObject13setGlobalThisERNS_2VMEPNS_8JSObjectE called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObject13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObject13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObject16addStaticGlobalsEPNS0_18GlobalPropertyInfoEi(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObject16addStaticGlobalsEPNS0_18GlobalPropertyInfoEi called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObject17defineOwnPropertyEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObject17defineOwnPropertyEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObject18getOwnPropertySlotEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERNS_12PropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObject18getOwnPropertySlotEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERNS_12PropertySlotE called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObject25setRemoteDebuggingEnabledEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObject25setRemoteDebuggingEnabledEb called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObject3putEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameENS_7JSValueERNS_15PutPropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObject3putEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameENS_7JSValueERNS_15PutPropertySlotE called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObject4initERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObject4initERNS_2VME called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObject6toThisEPNS_6JSCellEPNS_9ExecStateENS_8ECMAModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObject6toThisEPNS_6JSCellEPNS_9ExecStateENS_8ECMAModeE called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObject7destroyEPNS_6JSCellE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObject7destroyEPNS_6JSCellE called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObjectC1ERNS_2VMEPNS_9StructureEPKNS_23GlobalObjectMethodTableE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObjectC1ERNS_2VMEPNS_9StructureEPKNS_23GlobalObjectMethodTableE called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObjectC2ERNS_2VMEPNS_9StructureEPKNS_23GlobalObjectMethodTableE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObjectC2ERNS_2VMEPNS_9StructureEPKNS_23GlobalObjectMethodTableE called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObjectD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObjectD1Ev called");
    return NULL;
}

void* _ZN3JSC14JSGlobalObjectD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSGlobalObjectD2Ev called");
    return NULL;
}

void* _ZN3JSC14JSModuleRecord8evaluateEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14JSModuleRecord8evaluateEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC14MachineThreads16addCurrentThreadEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC14MachineThreads16addCurrentThreadEv called");
    return NULL;
}

void* _ZN3JSC14ProtoCallFrame4initEPNS_9CodeBlockEPNS_8JSObjectENS_7JSValueEiPS5_(void)
{
    if (verbose) puts("STUB: _ZN3JSC14ProtoCallFrame4initEPNS_9CodeBlockEPNS_8JSObjectENS_7JSValueEiPS5_ called");
    return NULL;
}

void* _ZN3JSC14SourceProvider5getIDEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC14SourceProvider5getIDEv called");
    return NULL;
}

void* _ZN3JSC14SourceProviderC2ERKN3WTF6StringERKNS1_12TextPositionENS_24SourceProviderSourceTypeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14SourceProviderC2ERKN3WTF6StringERKNS1_12TextPositionENS_24SourceProviderSourceTypeE called");
    return NULL;
}

void* _ZN3JSC14SourceProviderD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC14SourceProviderD0Ev called");
    return NULL;
}

void* _ZN3JSC14SourceProviderD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC14SourceProviderD1Ev called");
    return NULL;
}

void* _ZN3JSC14SourceProviderD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC14SourceProviderD2Ev called");
    return NULL;
}

void* _ZN3JSC14createURIErrorEPNS_9ExecStateERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14createURIErrorEPNS_9ExecStateERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC14formatDateTimeERKN3WTF17GregorianDateTimeENS_14DateTimeFormatEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC14formatDateTimeERKN3WTF17GregorianDateTimeENS_14DateTimeFormatEb called");
    return NULL;
}

void* _ZN3JSC14setNeverInlineENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14setNeverInlineENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC14setNeverInlineEPK15OpaqueJSContextPK13OpaqueJSValue(void)
{
    if (verbose) puts("STUB: _ZN3JSC14setNeverInlineEPK15OpaqueJSContextPK13OpaqueJSValue called");
    return NULL;
}

void* _ZN3JSC14setNeverInlineEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14setNeverInlineEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC14throwTypeErrorEPNS_9ExecStateERNS_10ThrowScopeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14throwTypeErrorEPNS_9ExecStateERNS_10ThrowScopeE called");
    return NULL;
}

void* _ZN3JSC14throwTypeErrorEPNS_9ExecStateERNS_10ThrowScopeEN3WTF12ASCIILiteralE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14throwTypeErrorEPNS_9ExecStateERNS_10ThrowScopeEN3WTF12ASCIILiteralE called");
    return NULL;
}

void* _ZN3JSC14throwTypeErrorEPNS_9ExecStateERNS_10ThrowScopeERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC14throwTypeErrorEPNS_9ExecStateERNS_10ThrowScopeERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC15ArrayBufferView13setNeuterableEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC15ArrayBufferView13setNeuterableEb called");
    return NULL;
}

void* _ZN3JSC15ArrayBufferViewC2EN3WTF10PassRefPtrINS_11ArrayBufferEEEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC15ArrayBufferViewC2EN3WTF10PassRefPtrINS_11ArrayBufferEEEj called");
    return NULL;
}

void* _ZN3JSC15ArrayBufferViewD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC15ArrayBufferViewD0Ev called");
    return NULL;
}

void* _ZN3JSC15ArrayBufferViewD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC15ArrayBufferViewD1Ev called");
    return NULL;
}

void* _ZN3JSC15ArrayBufferViewD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC15ArrayBufferViewD2Ev called");
    return NULL;
}

void* _ZN3JSC15AssemblyHelpers18emitExceptionCheckENS0_18ExceptionCheckKindENS0_18ExceptionJumpWidthE(void)
{
    if (verbose) puts("STUB: _ZN3JSC15AssemblyHelpers18emitExceptionCheckENS0_18ExceptionCheckKindENS0_18ExceptionJumpWidthE called");
    return NULL;
}

void* _ZN3JSC15AssemblyHelpers30emitNonPatchableExceptionCheckEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC15AssemblyHelpers30emitNonPatchableExceptionCheckEv called");
    return NULL;
}

void* _ZN3JSC15JSWrapperObject13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE(void)
{
    if (verbose) puts("STUB: _ZN3JSC15JSWrapperObject13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE called");
    return NULL;
}

void* _ZN3JSC15MarkedAllocator16allocateSlowCaseEPNS_17GCDeferralContextE(void)
{
    if (verbose) puts("STUB: _ZN3JSC15MarkedAllocator16allocateSlowCaseEPNS_17GCDeferralContextE called");
    return NULL;
}

void* _ZN3JSC15MarkedAllocator19tryAllocateSlowCaseEPNS_17GCDeferralContextE(void)
{
    if (verbose) puts("STUB: _ZN3JSC15MarkedAllocator19tryAllocateSlowCaseEPNS_17GCDeferralContextE called");
    return NULL;
}

void* _ZN3JSC15RegExpPrototype13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE(void)
{
    if (verbose) puts("STUB: _ZN3JSC15RegExpPrototype13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE called");
    return NULL;
}

void* _ZN3JSC15TypeProfilerLog17processLogEntriesERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC15TypeProfilerLog17processLogEntriesERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC15WeakHandleOwner26isReachableFromOpaqueRootsENS_6HandleINS_7UnknownEEEPvRNS_11SlotVisitorE(void)
{
    if (verbose) puts("STUB: _ZN3JSC15WeakHandleOwner26isReachableFromOpaqueRootsENS_6HandleINS_7UnknownEEEPvRNS_11SlotVisitorE called");
    return NULL;
}

void* _ZN3JSC15WeakHandleOwner8finalizeENS_6HandleINS_7UnknownEEEPv(void)
{
    if (verbose) puts("STUB: _ZN3JSC15WeakHandleOwner8finalizeENS_6HandleINS_7UnknownEEEPv called");
    return NULL;
}

void* _ZN3JSC15WeakHandleOwnerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC15WeakHandleOwnerD0Ev called");
    return NULL;
}

void* _ZN3JSC15WeakHandleOwnerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC15WeakHandleOwnerD1Ev called");
    return NULL;
}

void* _ZN3JSC15WeakHandleOwnerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC15WeakHandleOwnerD2Ev called");
    return NULL;
}

void* _ZN3JSC15constructNumberEPNS_9ExecStateEPNS_14JSGlobalObjectENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC15constructNumberEPNS_9ExecStateEPNS_14JSGlobalObjectENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC15constructStringERNS_2VMEPNS_14JSGlobalObjectENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC15constructStringERNS_2VMEPNS_14JSGlobalObjectENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC15createEvalErrorEPNS_9ExecStateERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC15createEvalErrorEPNS_9ExecStateERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC15createTypeErrorEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC15createTypeErrorEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC15createTypeErrorEPNS_9ExecStateERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC15createTypeErrorEPNS_9ExecStateERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC15ordinarySetSlowEPNS_9ExecStateEPNS_8JSObjectENS_12PropertyNameENS_7JSValueES5_b(void)
{
    if (verbose) puts("STUB: _ZN3JSC15ordinarySetSlowEPNS_9ExecStateEPNS_8JSObjectENS_12PropertyNameENS_7JSValueES5_b called");
    return NULL;
}

void* _ZN3JSC16InternalFunction13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16InternalFunction13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE called");
    return NULL;
}

void* _ZN3JSC16InternalFunction14finishCreationERNS_2VMERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16InternalFunction14finishCreationERNS_2VMERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC16InternalFunction23createSubclassStructureEPNS_9ExecStateENS_7JSValueEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16InternalFunction23createSubclassStructureEPNS_9ExecStateENS_7JSValueEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC16InternalFunction4nameEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC16InternalFunction4nameEv called");
    return NULL;
}

void* _ZN3JSC16InternalFunctionC1ERNS_2VMEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16InternalFunctionC1ERNS_2VMEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC16InternalFunctionC2ERNS_2VMEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16InternalFunctionC2ERNS_2VMEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC16JSStringSubspaceC1EN3WTF7CStringERNS_4HeapE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16JSStringSubspaceC1EN3WTF7CStringERNS_4HeapE called");
    return NULL;
}

void* _ZN3JSC16JSStringSubspaceC2EN3WTF7CStringERNS_4HeapE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16JSStringSubspaceC2EN3WTF7CStringERNS_4HeapE called");
    return NULL;
}

void* _ZN3JSC16JSStringSubspaceD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC16JSStringSubspaceD0Ev called");
    return NULL;
}

void* _ZN3JSC16JSStringSubspaceD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC16JSStringSubspaceD1Ev called");
    return NULL;
}

void* _ZN3JSC16JSStringSubspaceD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC16JSStringSubspaceD2Ev called");
    return NULL;
}

void* _ZN3JSC16SamplingProfiler17stackTracesAsJSONEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC16SamplingProfiler17stackTracesAsJSONEv called");
    return NULL;
}

void* _ZN3JSC16SamplingProfiler18reportTopBytecodesERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16SamplingProfiler18reportTopBytecodesERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZN3JSC16SamplingProfiler18reportTopBytecodesEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC16SamplingProfiler18reportTopBytecodesEv called");
    return NULL;
}

void* _ZN3JSC16SamplingProfiler18reportTopFunctionsERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16SamplingProfiler18reportTopFunctionsERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZN3JSC16SamplingProfiler18reportTopFunctionsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC16SamplingProfiler18reportTopFunctionsEv called");
    return NULL;
}

void* _ZN3JSC16SamplingProfiler39noticeCurrentThreadAsJSCExecutionThreadEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC16SamplingProfiler39noticeCurrentThreadAsJSCExecutionThreadEv called");
    return NULL;
}

void* _ZN3JSC16SamplingProfiler5startEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC16SamplingProfiler5startEv called");
    return NULL;
}

void* _ZN3JSC16SymbolTableEntry16freeFatEntrySlowEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC16SymbolTableEntry16freeFatEntrySlowEv called");
    return NULL;
}

void* _ZN3JSC16callCustomSetterEPNS_9ExecStateENS_7JSValueEbPNS_8JSObjectES2_S2_(void)
{
    if (verbose) puts("STUB: _ZN3JSC16callCustomSetterEPNS_9ExecStateENS_7JSValueEbPNS_8JSObjectES2_S2_ called");
    return NULL;
}

void* _ZN3JSC16callCustomSetterEPNS_9ExecStateEPFbS1_xxEbNS_7JSValueES4_(void)
{
    if (verbose) puts("STUB: _ZN3JSC16callCustomSetterEPNS_9ExecStateEPFbS1_xxEbNS_7JSValueES4_ called");
    return NULL;
}

void* _ZN3JSC16clearArrayMemsetEPNS_12WriteBarrierINS_7UnknownEEEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC16clearArrayMemsetEPNS_12WriteBarrierINS_7UnknownEEEj called");
    return NULL;
}

void* _ZN3JSC16clearArrayMemsetEPdj(void)
{
    if (verbose) puts("STUB: _ZN3JSC16clearArrayMemsetEPdj called");
    return NULL;
}

void* _ZN3JSC16createRangeErrorEPNS_9ExecStateERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16createRangeErrorEPNS_9ExecStateERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC16profiledEvaluateEPNS_9ExecStateENS_15ProfilingReasonERKNS_10SourceCodeENS_7JSValueERN3WTF8NakedPtrINS_9ExceptionEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16profiledEvaluateEPNS_9ExecStateENS_15ProfilingReasonERKNS_10SourceCodeENS_7JSValueERN3WTF8NakedPtrINS_9ExceptionEEE called");
    return NULL;
}

void* _ZN3JSC16setNeverOptimizeENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16setNeverOptimizeENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC16setNeverOptimizeEPK15OpaqueJSContextPK13OpaqueJSValue(void)
{
    if (verbose) puts("STUB: _ZN3JSC16setNeverOptimizeEPK15OpaqueJSContextPK13OpaqueJSValue called");
    return NULL;
}

void* _ZN3JSC16setNeverOptimizeEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16setNeverOptimizeEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC16slowValidateCellEPNS_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16slowValidateCellEPNS_14JSGlobalObjectE called");
    return NULL;
}

void* _ZN3JSC16slowValidateCellEPNS_6JSCellE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16slowValidateCellEPNS_6JSCellE called");
    return NULL;
}

void* _ZN3JSC16throwSyntaxErrorEPNS_9ExecStateERNS_10ThrowScopeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16throwSyntaxErrorEPNS_9ExecStateERNS_10ThrowScopeE called");
    return NULL;
}

void* _ZN3JSC16throwSyntaxErrorEPNS_9ExecStateERNS_10ThrowScopeERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC16throwSyntaxErrorEPNS_9ExecStateERNS_10ThrowScopeERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC17CommonIdentifiers18appendExternalNameERKNS_10IdentifierES3_(void)
{
    if (verbose) puts("STUB: _ZN3JSC17CommonIdentifiers18appendExternalNameERKNS_10IdentifierES3_ called");
    return NULL;
}

void* _ZN3JSC17DebuggerCallFrame10invalidateEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC17DebuggerCallFrame10invalidateEv called");
    return NULL;
}

void* _ZN3JSC17DebuggerCallFrame11callerFrameEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC17DebuggerCallFrame11callerFrameEv called");
    return NULL;
}

void* _ZN3JSC17DebuggerCallFrame15currentPositionEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC17DebuggerCallFrame15currentPositionEv called");
    return NULL;
}

void* _ZN3JSC17DebuggerCallFrame20positionForCallFrameEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17DebuggerCallFrame20positionForCallFrameEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC17DebuggerCallFrame20sourceIDForCallFrameEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17DebuggerCallFrame20sourceIDForCallFrameEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC17DebuggerCallFrame5scopeEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC17DebuggerCallFrame5scopeEv called");
    return NULL;
}

void* _ZN3JSC17FunctionOverrides18reinstallOverridesEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC17FunctionOverrides18reinstallOverridesEv called");
    return NULL;
}

void* _ZN3JSC17JSArrayBufferView14finishCreationERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSArrayBufferView14finishCreationERNS_2VME called");
    return NULL;
}

void* _ZN3JSC17JSArrayBufferView14unsharedBufferEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSArrayBufferView14unsharedBufferEv called");
    return NULL;
}

void* _ZN3JSC17JSArrayBufferView19ConstructionContextC1ERNS_2VMEPNS_9StructureEN3WTF10PassRefPtrINS_11ArrayBufferEEEjj(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSArrayBufferView19ConstructionContextC1ERNS_2VMEPNS_9StructureEN3WTF10PassRefPtrINS_11ArrayBufferEEEjj called");
    return NULL;
}

void* _ZN3JSC17JSArrayBufferView19ConstructionContextC1ERNS_2VMEPNS_9StructureEjjNS1_18InitializationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSArrayBufferView19ConstructionContextC1ERNS_2VMEPNS_9StructureEjjNS1_18InitializationModeE called");
    return NULL;
}

void* _ZN3JSC17JSArrayBufferView19ConstructionContextC2ERNS_2VMEPNS_9StructureEN3WTF10PassRefPtrINS_11ArrayBufferEEEjj(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSArrayBufferView19ConstructionContextC2ERNS_2VMEPNS_9StructureEN3WTF10PassRefPtrINS_11ArrayBufferEEEjj called");
    return NULL;
}

void* _ZN3JSC17JSArrayBufferView19ConstructionContextC2ERNS_2VMEPNS_9StructureEjjNS1_18InitializationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSArrayBufferView19ConstructionContextC2ERNS_2VMEPNS_9StructureEjjNS1_18InitializationModeE called");
    return NULL;
}

void* _ZN3JSC17JSArrayBufferViewC1ERNS_2VMERNS0_19ConstructionContextE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSArrayBufferViewC1ERNS_2VMERNS0_19ConstructionContextE called");
    return NULL;
}

void* _ZN3JSC17JSArrayBufferViewC2ERNS_2VMERNS0_19ConstructionContextE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSArrayBufferViewC2ERNS_2VMERNS0_19ConstructionContextE called");
    return NULL;
}

void* _ZN3JSC17JSInternalPromise4thenEPNS_9ExecStateEPNS_10JSFunctionES4_(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSInternalPromise4thenEPNS_9ExecStateEPNS_10JSFunctionES4_ called");
    return NULL;
}

void* _ZN3JSC17JSPromiseDeferred6createEPNS_9ExecStateEPNS_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSPromiseDeferred6createEPNS_9ExecStateEPNS_14JSGlobalObjectE called");
    return NULL;
}

void* _ZN3JSC17JSPromiseDeferred6createERNS_2VMEPNS_8JSObjectENS_7JSValueES5_(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSPromiseDeferred6createERNS_2VMEPNS_8JSObjectENS_7JSValueES5_ called");
    return NULL;
}

void* _ZN3JSC17JSPromiseDeferred6rejectEPNS_9ExecStateENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSPromiseDeferred6rejectEPNS_9ExecStateENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC17JSPromiseDeferred7resolveEPNS_9ExecStateENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17JSPromiseDeferred7resolveEPNS_9ExecStateENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC17MarkingConstraintC1EN3WTF7CStringES2_NS1_8FunctionIFvRNS_11SlotVisitorERKNS_15VisitingTimeoutEEEENS3_IFdS5_EEENS_20ConstraintVolatilityE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17MarkingConstraintC1EN3WTF7CStringES2_NS1_8FunctionIFvRNS_11SlotVisitorERKNS_15VisitingTimeoutEEEENS3_IFdS5_EEENS_20ConstraintVolatilityE called");
    return NULL;
}

void* _ZN3JSC17MarkingConstraintC1EN3WTF7CStringES2_NS1_8FunctionIFvRNS_11SlotVisitorERKNS_15VisitingTimeoutEEEENS_20ConstraintVolatilityE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17MarkingConstraintC1EN3WTF7CStringES2_NS1_8FunctionIFvRNS_11SlotVisitorERKNS_15VisitingTimeoutEEEENS_20ConstraintVolatilityE called");
    return NULL;
}

void* _ZN3JSC17MarkingConstraintC2EN3WTF7CStringES2_NS1_8FunctionIFvRNS_11SlotVisitorERKNS_15VisitingTimeoutEEEENS3_IFdS5_EEENS_20ConstraintVolatilityE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17MarkingConstraintC2EN3WTF7CStringES2_NS1_8FunctionIFvRNS_11SlotVisitorERKNS_15VisitingTimeoutEEEENS3_IFdS5_EEENS_20ConstraintVolatilityE called");
    return NULL;
}

void* _ZN3JSC17MarkingConstraintC2EN3WTF7CStringES2_NS1_8FunctionIFvRNS_11SlotVisitorERKNS_15VisitingTimeoutEEEENS_20ConstraintVolatilityE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17MarkingConstraintC2EN3WTF7CStringES2_NS1_8FunctionIFvRNS_11SlotVisitorERKNS_15VisitingTimeoutEEEENS_20ConstraintVolatilityE called");
    return NULL;
}

void* _ZN3JSC17MarkingConstraintD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC17MarkingConstraintD1Ev called");
    return NULL;
}

void* _ZN3JSC17MarkingConstraintD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC17MarkingConstraintD2Ev called");
    return NULL;
}

void* _ZN3JSC17checkModuleSyntaxEPNS_9ExecStateERKNS_10SourceCodeERNS_11ParserErrorE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17checkModuleSyntaxEPNS_9ExecStateERKNS_10SourceCodeERNS_11ParserErrorE called");
    return NULL;
}

void* _ZN3JSC17createSyntaxErrorEPNS_9ExecStateERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17createSyntaxErrorEPNS_9ExecStateERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC17profiledConstructEPNS_9ExecStateENS_15ProfilingReasonENS_7JSValueENS_13ConstructTypeERKNS_13ConstructDataERKNS_7ArgListES3_(void)
{
    if (verbose) puts("STUB: _ZN3JSC17profiledConstructEPNS_9ExecStateENS_15ProfilingReasonENS_7JSValueENS_13ConstructTypeERKNS_13ConstructDataERKNS_7ArgListES3_ called");
    return NULL;
}

void* _ZN3JSC17weakClearSlowCaseERPNS_8WeakImplE(void)
{
    if (verbose) puts("STUB: _ZN3JSC17weakClearSlowCaseERPNS_8WeakImplE called");
    return NULL;
}

void* _ZN3JSC18ErrorHandlingScopeC1ERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC18ErrorHandlingScopeC1ERNS_2VME called");
    return NULL;
}

void* _ZN3JSC18ErrorHandlingScopeC2ERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC18ErrorHandlingScopeC2ERNS_2VME called");
    return NULL;
}

void* _ZN3JSC18ErrorHandlingScopeD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC18ErrorHandlingScopeD1Ev called");
    return NULL;
}

void* _ZN3JSC18ErrorHandlingScopeD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC18ErrorHandlingScopeD2Ev called");
    return NULL;
}

void* _ZN3JSC18GCActivityCallback11cancelTimerEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC18GCActivityCallback11cancelTimerEv called");
    return NULL;
}

void* _ZN3JSC18GCActivityCallback11didAllocateEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC18GCActivityCallback11didAllocateEm called");
    return NULL;
}

void* _ZN3JSC18GCActivityCallback11willCollectEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC18GCActivityCallback11willCollectEv called");
    return NULL;
}

void* _ZN3JSC18GCActivityCallback13scheduleTimerEd(void)
{
    if (verbose) puts("STUB: _ZN3JSC18GCActivityCallback13scheduleTimerEd called");
    return NULL;
}

void* _ZN3JSC18GCActivityCallback6cancelEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC18GCActivityCallback6cancelEv called");
    return NULL;
}

void* _ZN3JSC18GCActivityCallback6doWorkEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC18GCActivityCallback6doWorkEv called");
    return NULL;
}

void* _ZN3JSC18GCActivityCallbackC2EPNS_4HeapE(void)
{
    if (verbose) puts("STUB: _ZN3JSC18GCActivityCallbackC2EPNS_4HeapE called");
    return NULL;
}

void* _ZN3JSC18IncrementalSweeper6doWorkEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC18IncrementalSweeper6doWorkEv called");
    return NULL;
}

void* _ZN3JSC18IncrementalSweeperC1EPNS_4HeapE(void)
{
    if (verbose) puts("STUB: _ZN3JSC18IncrementalSweeperC1EPNS_4HeapE called");
    return NULL;
}

void* _ZN3JSC18IncrementalSweeperC2EPNS_4HeapE(void)
{
    if (verbose) puts("STUB: _ZN3JSC18IncrementalSweeperC2EPNS_4HeapE called");
    return NULL;
}

void* _ZN3JSC18PropertyDescriptor11setWritableEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC18PropertyDescriptor11setWritableEb called");
    return NULL;
}

void* _ZN3JSC18PropertyDescriptor12setUndefinedEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC18PropertyDescriptor12setUndefinedEv called");
    return NULL;
}

void* _ZN3JSC18PropertyDescriptor13setDescriptorENS_7JSValueEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC18PropertyDescriptor13setDescriptorENS_7JSValueEj called");
    return NULL;
}

void* _ZN3JSC18PropertyDescriptor13setEnumerableEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC18PropertyDescriptor13setEnumerableEb called");
    return NULL;
}

void* _ZN3JSC18PropertyDescriptor15setConfigurableEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC18PropertyDescriptor15setConfigurableEb called");
    return NULL;
}

void* _ZN3JSC18PropertyDescriptor19setCustomDescriptorEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC18PropertyDescriptor19setCustomDescriptorEj called");
    return NULL;
}

void* _ZN3JSC18PropertyDescriptor21setAccessorDescriptorEPNS_12GetterSetterEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC18PropertyDescriptor21setAccessorDescriptorEPNS_12GetterSetterEj called");
    return NULL;
}

void* _ZN3JSC18PropertyDescriptor9setGetterENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC18PropertyDescriptor9setGetterENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC18PropertyDescriptor9setSetterENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC18PropertyDescriptor9setSetterENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC19ArrayBufferContents5clearEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC19ArrayBufferContents5clearEv called");
    return NULL;
}

void* _ZN3JSC19ArrayBufferContentsC1EOS0_(void)
{
    if (verbose) puts("STUB: _ZN3JSC19ArrayBufferContentsC1EOS0_ called");
    return NULL;
}

void* _ZN3JSC19ArrayBufferContentsC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC19ArrayBufferContentsC1Ev called");
    return NULL;
}

void* _ZN3JSC19ArrayBufferContentsC2EOS0_(void)
{
    if (verbose) puts("STUB: _ZN3JSC19ArrayBufferContentsC2EOS0_ called");
    return NULL;
}

void* _ZN3JSC19ArrayBufferContentsC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC19ArrayBufferContentsC2Ev called");
    return NULL;
}

void* _ZN3JSC19ArrayBufferContentsD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC19ArrayBufferContentsD1Ev called");
    return NULL;
}

void* _ZN3JSC19ArrayBufferContentsD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC19ArrayBufferContentsD2Ev called");
    return NULL;
}

void* _ZN3JSC19ArrayBufferContentsaSEOS0_(void)
{
    if (verbose) puts("STUB: _ZN3JSC19ArrayBufferContentsaSEOS0_ called");
    return NULL;
}

void* _ZN3JSC19ControlFlowProfiler36basicBlockExecutionCountAtTextOffsetEilRNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC19ControlFlowProfiler36basicBlockExecutionCountAtTextOffsetEilRNS_2VME called");
    return NULL;
}

void* _ZN3JSC19ControlFlowProfiler37hasBasicBlockAtTextOffsetBeenExecutedEilRNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC19ControlFlowProfiler37hasBasicBlockAtTextOffsetBeenExecutedEilRNS_2VME called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilder10appendEdgeEPNS_6JSCellES2_(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilder10appendEdgeEPNS_6JSCellES2_ called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilder10appendNodeEPNS_6JSCellE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilder10appendNodeEPNS_6JSCellE called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilder13buildSnapshotEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilder13buildSnapshotEv called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilder15appendIndexEdgeEPNS_6JSCellES2_j(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilder15appendIndexEdgeEPNS_6JSCellES2_j called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilder22appendPropertyNameEdgeEPNS_6JSCellES2_PN3WTF17UniquedStringImplE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilder22appendPropertyNameEdgeEPNS_6JSCellES2_PN3WTF17UniquedStringImplE called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilder22appendVariableNameEdgeEPNS_6JSCellES2_PN3WTF17UniquedStringImplE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilder22appendVariableNameEdgeEPNS_6JSCellES2_PN3WTF17UniquedStringImplE called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilder22hasExistingNodeForCellEPNS_6JSCellE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilder22hasExistingNodeForCellEPNS_6JSCellE called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilder23getNextObjectIdentifierEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilder23getNextObjectIdentifierEv called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilder34resetNextAvailableObjectIdentifierEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilder34resetNextAvailableObjectIdentifierEv called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilder4jsonENSt3__18functionIFbRKNS_16HeapSnapshotNodeEEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilder4jsonENSt3__18functionIFbRKNS_16HeapSnapshotNodeEEEE called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilder4jsonEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilder4jsonEv called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilderC1ERNS_12HeapProfilerE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilderC1ERNS_12HeapProfilerE called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilderC2ERNS_12HeapProfilerE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilderC2ERNS_12HeapProfilerE called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilderD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilderD1Ev called");
    return NULL;
}

void* _ZN3JSC19HeapSnapshotBuilderD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC19HeapSnapshotBuilderD2Ev called");
    return NULL;
}

void* _ZN3JSC19InlineWatchpointSet11inflateSlowEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC19InlineWatchpointSet11inflateSlowEv called");
    return NULL;
}

void* _ZN3JSC19InlineWatchpointSet7fireAllERNS_2VMEPKc(void)
{
    if (verbose) puts("STUB: _ZN3JSC19InlineWatchpointSet7fireAllERNS_2VMEPKc called");
    return NULL;
}

void* _ZN3JSC19InlineWatchpointSet7freeFatEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC19InlineWatchpointSet7freeFatEv called");
    return NULL;
}

void* _ZN3JSC19JSDollarVMPrototype10printStackEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSDollarVMPrototype10printStackEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC19JSDollarVMPrototype10printValueENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSDollarVMPrototype10printValueENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC19JSDollarVMPrototype11isValidCellEPNS_4HeapEPNS_6JSCellE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSDollarVMPrototype11isValidCellEPNS_4HeapEPNS_6JSCellE called");
    return NULL;
}

void* _ZN3JSC19JSDollarVMPrototype14printCallFrameEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSDollarVMPrototype14printCallFrameEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC19JSDollarVMPrototype15isInObjectSpaceEPNS_4HeapEPv(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSDollarVMPrototype15isInObjectSpaceEPNS_4HeapEPv called");
    return NULL;
}

void* _ZN3JSC19JSDollarVMPrototype16isInStorageSpaceEPNS_4HeapEPv(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSDollarVMPrototype16isInStorageSpaceEPNS_4HeapEPv called");
    return NULL;
}

void* _ZN3JSC19JSDollarVMPrototype16isValidCodeBlockEPNS_9ExecStateEPNS_9CodeBlockE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSDollarVMPrototype16isValidCodeBlockEPNS_9ExecStateEPNS_9CodeBlockE called");
    return NULL;
}

void* _ZN3JSC19JSDollarVMPrototype17codeBlockForFrameEPNS_9ExecStateEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSDollarVMPrototype17codeBlockForFrameEPNS_9ExecStateEj called");
    return NULL;
}

void* _ZN3JSC19JSDollarVMPrototype23currentThreadOwnsJSLockEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSDollarVMPrototype23currentThreadOwnsJSLockEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC19JSDollarVMPrototype2gcEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSDollarVMPrototype2gcEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC19JSDollarVMPrototype6edenGCEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSDollarVMPrototype6edenGCEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC19JSDollarVMPrototype8isInHeapEPNS_4HeapEPv(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSDollarVMPrototype8isInHeapEPNS_4HeapEPv called");
    return NULL;
}

void* _ZN3JSC19JSNativeStdFunction6createERNS_2VMEPNS_14JSGlobalObjectEiRKN3WTF6StringEONSt3__18functionIFxPNS_9ExecStateEEEENS_9IntrinsicEPSD_(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSNativeStdFunction6createERNS_2VMEPNS_14JSGlobalObjectEiRKN3WTF6StringEONSt3__18functionIFxPNS_9ExecStateEEEENS_9IntrinsicEPSD_ called");
    return NULL;
}

void* _ZN3JSC19JSSymbolTableObject14deletePropertyEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSSymbolTableObject14deletePropertyEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameE called");
    return NULL;
}

void* _ZN3JSC19JSSymbolTableObject27getOwnNonIndexPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19JSSymbolTableObject27getOwnNonIndexPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC19SourceProviderCache5clearEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC19SourceProviderCache5clearEv called");
    return NULL;
}

void* _ZN3JSC19SourceProviderCacheD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC19SourceProviderCacheD1Ev called");
    return NULL;
}

void* _ZN3JSC19SourceProviderCacheD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC19SourceProviderCacheD2Ev called");
    return NULL;
}

void* _ZN3JSC19WebAssemblyFunction6createERNS_2VMEPNS_14JSGlobalObjectEjRKN3WTF6StringEPNS_21JSWebAssemblyInstanceEPNS_19JSWebAssemblyCalleeESC_PNS_4Wasm9SignatureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19WebAssemblyFunction6createERNS_2VMEPNS_14JSGlobalObjectEjRKN3WTF6StringEPNS_21JSWebAssemblyInstanceEPNS_19JSWebAssemblyCalleeESC_PNS_4Wasm9SignatureE called");
    return NULL;
}

void* _ZN3JSC19initializeThreadingEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC19initializeThreadingEv called");
    return NULL;
}

void* _ZN3JSC19iteratorForIterableEPNS_9ExecStateENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19iteratorForIterableEPNS_9ExecStateENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC19numberOfDFGCompilesENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19numberOfDFGCompilesENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC19numberOfDFGCompilesEPK15OpaqueJSContextPK13OpaqueJSValue(void)
{
    if (verbose) puts("STUB: _ZN3JSC19numberOfDFGCompilesEPK15OpaqueJSContextPK13OpaqueJSValue called");
    return NULL;
}

void* _ZN3JSC19numberOfDFGCompilesEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19numberOfDFGCompilesEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC19reifyStaticAccessorERNS_2VMERKNS_14HashTableValueERNS_8JSObjectENS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZN3JSC19reifyStaticAccessorERNS_2VMERKNS_14HashTableValueERNS_8JSObjectENS_12PropertyNameE called");
    return NULL;
}

void* _ZN3JSC20MarkedArgumentBuffer10slowAppendENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC20MarkedArgumentBuffer10slowAppendENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC20TypedArrayControllerC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC20TypedArrayControllerC2Ev called");
    return NULL;
}

void* _ZN3JSC20TypedArrayControllerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC20TypedArrayControllerD0Ev called");
    return NULL;
}

void* _ZN3JSC20TypedArrayControllerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC20TypedArrayControllerD1Ev called");
    return NULL;
}

void* _ZN3JSC20TypedArrayControllerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC20TypedArrayControllerD2Ev called");
    return NULL;
}

void* _ZN3JSC20createReferenceErrorEPNS_9ExecStateERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC20createReferenceErrorEPNS_9ExecStateERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC20failNextNewCodeBlockEPK15OpaqueJSContext(void)
{
    if (verbose) puts("STUB: _ZN3JSC20failNextNewCodeBlockEPK15OpaqueJSContext called");
    return NULL;
}

void* _ZN3JSC20failNextNewCodeBlockEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC20failNextNewCodeBlockEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC21createUint8TypedArrayEPNS_9ExecStateEPNS_9StructureEON3WTF6RefPtrINS_11ArrayBufferEEEjj(void)
{
    if (verbose) puts("STUB: _ZN3JSC21createUint8TypedArrayEPNS_9ExecStateEPNS_9StructureEON3WTF6RefPtrINS_11ArrayBufferEEEjj called");
    return NULL;
}

void* _ZN3JSC21getInt8ArrayClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC21getInt8ArrayClassInfoEv called");
    return NULL;
}

void* _ZN3JSC21gregorianDateTimeToMSERNS_2VMERKN3WTF17GregorianDateTimeEdNS2_8TimeTypeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC21gregorianDateTimeToMSERNS_2VMERKN3WTF17GregorianDateTimeEdNS2_8TimeTypeE called");
    return NULL;
}

void* _ZN3JSC21linkAndEvaluateModuleEPNS_9ExecStateERKNS_10IdentifierENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC21linkAndEvaluateModuleEPNS_9ExecStateERKNS_10IdentifierENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC21loadAndEvaluateModuleEPNS_9ExecStateERKN3WTF6StringENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC21loadAndEvaluateModuleEPNS_9ExecStateERKN3WTF6StringENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC21loadAndEvaluateModuleEPNS_9ExecStateERKNS_10SourceCodeENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC21loadAndEvaluateModuleEPNS_9ExecStateERKNS_10SourceCodeENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC21msToGregorianDateTimeERNS_2VMEdN3WTF8TimeTypeERNS2_17GregorianDateTimeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC21msToGregorianDateTimeERNS_2VMEdN3WTF8TimeTypeERNS2_17GregorianDateTimeE called");
    return NULL;
}

void* _ZN3JSC21throwOutOfMemoryErrorEPNS_9ExecStateERNS_10ThrowScopeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC21throwOutOfMemoryErrorEPNS_9ExecStateERNS_10ThrowScopeE called");
    return NULL;
}

void* _ZN3JSC22ArrayAllocationProfile18updateIndexingTypeEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22ArrayAllocationProfile18updateIndexingTypeEv called");
    return NULL;
}

void* _ZN3JSC22EdenGCActivityCallback11gcTimeSliceEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC22EdenGCActivityCallback11gcTimeSliceEm called");
    return NULL;
}

void* _ZN3JSC22EdenGCActivityCallback12doCollectionEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22EdenGCActivityCallback12doCollectionEv called");
    return NULL;
}

void* _ZN3JSC22EdenGCActivityCallback12lastGCLengthEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22EdenGCActivityCallback12lastGCLengthEv called");
    return NULL;
}

void* _ZN3JSC22EdenGCActivityCallback9deathRateEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22EdenGCActivityCallback9deathRateEv called");
    return NULL;
}

void* _ZN3JSC22EdenGCActivityCallbackC1EPNS_4HeapE(void)
{
    if (verbose) puts("STUB: _ZN3JSC22EdenGCActivityCallbackC1EPNS_4HeapE called");
    return NULL;
}

void* _ZN3JSC22EdenGCActivityCallbackC2EPNS_4HeapE(void)
{
    if (verbose) puts("STUB: _ZN3JSC22EdenGCActivityCallbackC2EPNS_4HeapE called");
    return NULL;
}

void* _ZN3JSC22FullGCActivityCallback11gcTimeSliceEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC22FullGCActivityCallback11gcTimeSliceEm called");
    return NULL;
}

void* _ZN3JSC22FullGCActivityCallback12doCollectionEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22FullGCActivityCallback12doCollectionEv called");
    return NULL;
}

void* _ZN3JSC22FullGCActivityCallback12lastGCLengthEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22FullGCActivityCallback12lastGCLengthEv called");
    return NULL;
}

void* _ZN3JSC22FullGCActivityCallback9deathRateEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22FullGCActivityCallback9deathRateEv called");
    return NULL;
}

void* _ZN3JSC22FullGCActivityCallbackC1EPNS_4HeapE(void)
{
    if (verbose) puts("STUB: _ZN3JSC22FullGCActivityCallbackC1EPNS_4HeapE called");
    return NULL;
}

void* _ZN3JSC22FullGCActivityCallbackC2EPNS_4HeapE(void)
{
    if (verbose) puts("STUB: _ZN3JSC22FullGCActivityCallbackC2EPNS_4HeapE called");
    return NULL;
}

void* _ZN3JSC22createOutOfMemoryErrorEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC22createOutOfMemoryErrorEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC22getInt16ArrayClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22getInt16ArrayClassInfoEv called");
    return NULL;
}

void* _ZN3JSC22getInt32ArrayClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22getInt32ArrayClassInfoEv called");
    return NULL;
}

void* _ZN3JSC22getUint8ArrayClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22getUint8ArrayClassInfoEv called");
    return NULL;
}

void* _ZN3JSC22globalMemoryStatisticsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22globalMemoryStatisticsEv called");
    return NULL;
}

void* _ZN3JSC22optimizeNextInvocationENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC22optimizeNextInvocationENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC22optimizeNextInvocationEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC22optimizeNextInvocationEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC22printSuperSamplerStateEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22printSuperSamplerStateEv called");
    return NULL;
}

void* _ZN3JSC22resetSuperSamplerStateEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC22resetSuperSamplerStateEv called");
    return NULL;
}

void* _ZN3JSC23AbstractSamplingCounter4dumpEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC23AbstractSamplingCounter4dumpEv called");
    return NULL;
}

void* _ZN3JSC23JSModuleNamespaceObject10putByIndexEPNS_6JSCellEPNS_9ExecStateEjNS_7JSValueEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC23JSModuleNamespaceObject10putByIndexEPNS_6JSCellEPNS_9ExecStateEjNS_7JSValueEb called");
    return NULL;
}

void* _ZN3JSC23JSModuleNamespaceObject14deletePropertyEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23JSModuleNamespaceObject14deletePropertyEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameE called");
    return NULL;
}

void* _ZN3JSC23JSModuleNamespaceObject14finishCreationEPNS_9ExecStateEPNS_14JSGlobalObjectEPNS_20AbstractModuleRecordERKN3WTF7HashSetINS7_6RefPtrINS7_17UniquedStringImplEEENS_17IdentifierRepHashENS7_10HashTraitsISB_EEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23JSModuleNamespaceObject14finishCreationEPNS_9ExecStateEPNS_14JSGlobalObjectEPNS_20AbstractModuleRecordERKN3WTF7HashSetINS7_6RefPtrINS7_17UniquedStringImplEEENS_17IdentifierRepHashENS7_10HashTraitsISB_EEEE called");
    return NULL;
}

void* _ZN3JSC23JSModuleNamespaceObject17defineOwnPropertyEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC23JSModuleNamespaceObject17defineOwnPropertyEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb called");
    return NULL;
}

void* _ZN3JSC23JSModuleNamespaceObject18getOwnPropertySlotEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERNS_12PropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23JSModuleNamespaceObject18getOwnPropertySlotEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERNS_12PropertySlotE called");
    return NULL;
}

void* _ZN3JSC23JSModuleNamespaceObject19getOwnPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23JSModuleNamespaceObject19getOwnPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC23JSModuleNamespaceObject3putEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameENS_7JSValueERNS_15PutPropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23JSModuleNamespaceObject3putEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameENS_7JSValueERNS_15PutPropertySlotE called");
    return NULL;
}

void* _ZN3JSC23JSModuleNamespaceObjectC1ERNS_2VMEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23JSModuleNamespaceObjectC1ERNS_2VMEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC23JSModuleNamespaceObjectC2ERNS_2VMEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23JSModuleNamespaceObjectC2ERNS_2VMEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC23VariableWriteFireDetail5touchERNS_2VMEPNS_13WatchpointSetEPNS_8JSObjectERKNS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23VariableWriteFireDetail5touchERNS_2VMEPNS_13WatchpointSetEPNS_8JSObjectERKNS_12PropertyNameE called");
    return NULL;
}

void* _ZN3JSC23WebAssemblyModuleRecord8evaluateEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23WebAssemblyModuleRecord8evaluateEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC23createBuiltinExecutableERNS_2VMERKNS_10SourceCodeERKNS_10IdentifierENS_15ConstructorKindENS_16ConstructAbilityE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23createBuiltinExecutableERNS_2VMERKNS_10SourceCodeERKNS_10IdentifierENS_15ConstructorKindENS_16ConstructAbilityE called");
    return NULL;
}

void* _ZN3JSC23createBuiltinExecutableERNS_2VMERKNS_10SourceCodeERKNS_10IdentifierENS_16ConstructAbilityE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23createBuiltinExecutableERNS_2VMERKNS_10SourceCodeERKNS_10IdentifierENS_16ConstructAbilityE called");
    return NULL;
}

void* _ZN3JSC23getUint16ArrayClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC23getUint16ArrayClassInfoEv called");
    return NULL;
}

void* _ZN3JSC23getUint32ArrayClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC23getUint32ArrayClassInfoEv called");
    return NULL;
}

void* _ZN3JSC23objectConstructorFreezeEPNS_9ExecStateEPNS_8JSObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23objectConstructorFreezeEPNS_9ExecStateEPNS_8JSObjectE called");
    return NULL;
}

void* _ZN3JSC23objectProtoFuncToStringEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23objectProtoFuncToStringEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC23setUpStaticFunctionSlotERNS_2VMEPKNS_14HashTableValueEPNS_8JSObjectENS_12PropertyNameERNS_12PropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23setUpStaticFunctionSlotERNS_2VMEPKNS_14HashTableValueEPNS_8JSObjectENS_12PropertyNameERNS_12PropertySlotE called");
    return NULL;
}

void* _ZN3JSC23throwStackOverflowErrorEPNS_9ExecStateERNS_10ThrowScopeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC23throwStackOverflowErrorEPNS_9ExecStateERNS_10ThrowScopeE called");
    return NULL;
}

void* _ZN3JSC24createStackOverflowErrorEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC24createStackOverflowErrorEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC24getCalculatedDisplayNameERNS_2VMEPNS_8JSObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC24getCalculatedDisplayNameERNS_2VMEPNS_8JSObjectE called");
    return NULL;
}

void* _ZN3JSC24getExecutableForFunctionENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC24getExecutableForFunctionENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC24getFloat32ArrayClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC24getFloat32ArrayClassInfoEv called");
    return NULL;
}

void* _ZN3JSC24getFloat64ArrayClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC24getFloat64ArrayClassInfoEv called");
    return NULL;
}

void* _ZN3JSC25JSInternalPromiseDeferred6createEPNS_9ExecStateEPNS_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC25JSInternalPromiseDeferred6createEPNS_9ExecStateEPNS_14JSGlobalObjectE called");
    return NULL;
}

void* _ZN3JSC25JSInternalPromiseDeferred6rejectEPNS_9ExecStateENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC25JSInternalPromiseDeferred6rejectEPNS_9ExecStateENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC25JSInternalPromiseDeferred7resolveEPNS_9ExecStateENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC25JSInternalPromiseDeferred7resolveEPNS_9ExecStateENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC25JSSegmentedVariableObject12addVariablesEjNS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC25JSSegmentedVariableObject12addVariablesEjNS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC25JSSegmentedVariableObject12heapSnapshotEPNS_6JSCellERNS_19HeapSnapshotBuilderE(void)
{
    if (verbose) puts("STUB: _ZN3JSC25JSSegmentedVariableObject12heapSnapshotEPNS_6JSCellERNS_19HeapSnapshotBuilderE called");
    return NULL;
}

void* _ZN3JSC25JSSegmentedVariableObject13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE(void)
{
    if (verbose) puts("STUB: _ZN3JSC25JSSegmentedVariableObject13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE called");
    return NULL;
}

void* _ZN3JSC25JSSegmentedVariableObject17findVariableIndexEPv(void)
{
    if (verbose) puts("STUB: _ZN3JSC25JSSegmentedVariableObject17findVariableIndexEPv called");
    return NULL;
}

void* _ZN3JSC25jsStringWithCacheSlowCaseERNS_2VMERN3WTF10StringImplE(void)
{
    if (verbose) puts("STUB: _ZN3JSC25jsStringWithCacheSlowCaseERNS_2VMERN3WTF10StringImplE called");
    return NULL;
}

void* _ZN3JSC25numberOfOSRExitFuzzChecksEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC25numberOfOSRExitFuzzChecksEv called");
    return NULL;
}

void* _ZN3JSC26UnlinkedFunctionExecutable4linkERNS_2VMERKNS_10SourceCodeESt8optionalIiENS_9IntrinsicE(void)
{
    if (verbose) puts("STUB: _ZN3JSC26UnlinkedFunctionExecutable4linkERNS_2VMERKNS_10SourceCodeESt8optionalIiENS_9IntrinsicE called");
    return NULL;
}

void* _ZN3JSC26createIteratorResultObjectEPNS_9ExecStateENS_7JSValueEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC26createIteratorResultObjectEPNS_9ExecStateENS_7JSValueEb called");
    return NULL;
}

void* _ZN3JSC26evaluateWithScopeExtensionEPNS_9ExecStateERKNS_10SourceCodeEPNS_8JSObjectERN3WTF8NakedPtrINS_9ExceptionEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC26evaluateWithScopeExtensionEPNS_9ExecStateERKNS_10SourceCodeEPNS_8JSObjectERN3WTF8NakedPtrINS_9ExceptionEEE called");
    return NULL;
}

void* _ZN3JSC26getHashMapImplKeyClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC26getHashMapImplKeyClassInfoEv called");
    return NULL;
}

void* _ZN3JSC26setCannotUseOSRExitFuzzingEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC26setCannotUseOSRExitFuzzingEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC27finalizeStatsAtEndOfTestingEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC27finalizeStatsAtEndOfTestingEv called");
    return NULL;
}

void* _ZN3JSC27numberOfExceptionFuzzChecksEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC27numberOfExceptionFuzzChecksEv called");
    return NULL;
}

void* _ZN3JSC27objectPrivateFuncInstanceOfEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC27objectPrivateFuncInstanceOfEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC28JSDestructibleObjectSubspaceC1EN3WTF7CStringERNS_4HeapE(void)
{
    if (verbose) puts("STUB: _ZN3JSC28JSDestructibleObjectSubspaceC1EN3WTF7CStringERNS_4HeapE called");
    return NULL;
}

void* _ZN3JSC28JSDestructibleObjectSubspaceC2EN3WTF7CStringERNS_4HeapE(void)
{
    if (verbose) puts("STUB: _ZN3JSC28JSDestructibleObjectSubspaceC2EN3WTF7CStringERNS_4HeapE called");
    return NULL;
}

void* _ZN3JSC28JSDestructibleObjectSubspaceD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC28JSDestructibleObjectSubspaceD0Ev called");
    return NULL;
}

void* _ZN3JSC28JSDestructibleObjectSubspaceD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC28JSDestructibleObjectSubspaceD1Ev called");
    return NULL;
}

void* _ZN3JSC28JSDestructibleObjectSubspaceD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC28JSDestructibleObjectSubspaceD2Ev called");
    return NULL;
}

void* _ZN3JSC28getHashMapBucketKeyClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC28getHashMapBucketKeyClassInfoEv called");
    return NULL;
}

void* _ZN3JSC29callHostFunctionAsConstructorEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC29callHostFunctionAsConstructorEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC29createNotEnoughArgumentsErrorEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC29createNotEnoughArgumentsErrorEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC29getUint8ClampedArrayClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC29getUint8ClampedArrayClassInfoEv called");
    return NULL;
}

void* _ZN3JSC2B310BasicBlock11replaceLastERNS0_9ProcedureEPNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310BasicBlock11replaceLastERNS0_9ProcedureEPNS0_5ValueE called");
    return NULL;
}

void* _ZN3JSC2B310BasicBlock13setSuccessorsENS0_22GenericFrequentedBlockIS1_EE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310BasicBlock13setSuccessorsENS0_22GenericFrequentedBlockIS1_EE called");
    return NULL;
}

void* _ZN3JSC2B310BasicBlock13setSuccessorsENS0_22GenericFrequentedBlockIS1_EES3_(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310BasicBlock13setSuccessorsENS0_22GenericFrequentedBlockIS1_EES3_ called");
    return NULL;
}

void* _ZN3JSC2B310BasicBlock15appendSuccessorENS0_22GenericFrequentedBlockIS1_EE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310BasicBlock15appendSuccessorENS0_22GenericFrequentedBlockIS1_EE called");
    return NULL;
}

void* _ZN3JSC2B310BasicBlock17appendIntConstantERNS0_9ProcedureENS0_6OriginENS0_4TypeEx(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310BasicBlock17appendIntConstantERNS0_9ProcedureENS0_6OriginENS0_4TypeEx called");
    return NULL;
}

void* _ZN3JSC2B310BasicBlock17appendNonTerminalEPNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310BasicBlock17appendNonTerminalEPNS0_5ValueE called");
    return NULL;
}

void* _ZN3JSC2B310BasicBlock21appendNewControlValueERNS0_9ProcedureENS0_6OpcodeENS0_6OriginE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310BasicBlock21appendNewControlValueERNS0_9ProcedureENS0_6OpcodeENS0_6OriginE called");
    return NULL;
}

void* _ZN3JSC2B310BasicBlock21appendNewControlValueERNS0_9ProcedureENS0_6OpcodeENS0_6OriginEPNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310BasicBlock21appendNewControlValueERNS0_9ProcedureENS0_6OpcodeENS0_6OriginEPNS0_5ValueE called");
    return NULL;
}

void* _ZN3JSC2B310BasicBlock21appendNewControlValueERNS0_9ProcedureENS0_6OpcodeENS0_6OriginEPNS0_5ValueERKNS0_22GenericFrequentedBlockIS1_EESB_(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310BasicBlock21appendNewControlValueERNS0_9ProcedureENS0_6OpcodeENS0_6OriginEPNS0_5ValueERKNS0_22GenericFrequentedBlockIS1_EESB_ called");
    return NULL;
}

void* _ZN3JSC2B310BasicBlock21appendNewControlValueERNS0_9ProcedureENS0_6OpcodeENS0_6OriginERKNS0_22GenericFrequentedBlockIS1_EE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310BasicBlock21appendNewControlValueERNS0_9ProcedureENS0_6OpcodeENS0_6OriginERKNS0_22GenericFrequentedBlockIS1_EE called");
    return NULL;
}

void* _ZN3JSC2B310BasicBlock6appendEPNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310BasicBlock6appendEPNS0_5ValueE called");
    return NULL;
}

void* _ZN3JSC2B310CCallValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310CCallValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B310CCallValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310CCallValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B310CCallValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310CCallValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B310CheckValueC1ENS0_4KindENS0_6OriginEPNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310CheckValueC1ENS0_4KindENS0_6OriginEPNS0_5ValueE called");
    return NULL;
}

void* _ZN3JSC2B310CheckValueC1ENS0_4KindENS0_6OriginEPNS0_5ValueES5_(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310CheckValueC1ENS0_4KindENS0_6OriginEPNS0_5ValueES5_ called");
    return NULL;
}

void* _ZN3JSC2B310CheckValueC2ENS0_4KindENS0_6OriginEPNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310CheckValueC2ENS0_4KindENS0_6OriginEPNS0_5ValueE called");
    return NULL;
}

void* _ZN3JSC2B310CheckValueC2ENS0_4KindENS0_6OriginEPNS0_5ValueES5_(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310CheckValueC2ENS0_4KindENS0_6OriginEPNS0_5ValueES5_ called");
    return NULL;
}

void* _ZN3JSC2B310FenceValueC1ENS0_6OriginE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310FenceValueC1ENS0_6OriginE called");
    return NULL;
}

void* _ZN3JSC2B310FenceValueC1ENS0_6OriginENS0_9HeapRangeES3_(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310FenceValueC1ENS0_6OriginENS0_9HeapRangeES3_ called");
    return NULL;
}

void* _ZN3JSC2B310FenceValueC2ENS0_6OriginE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310FenceValueC2ENS0_6OriginE called");
    return NULL;
}

void* _ZN3JSC2B310FenceValueC2ENS0_6OriginENS0_9HeapRangeES3_(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310FenceValueC2ENS0_6OriginENS0_9HeapRangeES3_ called");
    return NULL;
}

void* _ZN3JSC2B310FenceValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310FenceValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B310FenceValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310FenceValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B310FenceValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310FenceValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B310lowerToAirERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B310lowerToAirERNS0_9ProcedureE called");
    return NULL;
}

void* _ZN3JSC2B311CompilationC1ENS_21MacroAssemblerCodeRefENSt3__110unique_ptrINS0_16OpaqueByproductsENS3_14default_deleteIS5_EEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311CompilationC1ENS_21MacroAssemblerCodeRefENSt3__110unique_ptrINS0_16OpaqueByproductsENS3_14default_deleteIS5_EEEE called");
    return NULL;
}

void* _ZN3JSC2B311CompilationC1EOS1_(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311CompilationC1EOS1_ called");
    return NULL;
}

void* _ZN3JSC2B311CompilationC2ENS_21MacroAssemblerCodeRefENSt3__110unique_ptrINS0_16OpaqueByproductsENS3_14default_deleteIS5_EEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311CompilationC2ENS_21MacroAssemblerCodeRefENSt3__110unique_ptrINS0_16OpaqueByproductsENS3_14default_deleteIS5_EEEE called");
    return NULL;
}

void* _ZN3JSC2B311CompilationC2EOS1_(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311CompilationC2EOS1_ called");
    return NULL;
}

void* _ZN3JSC2B311CompilationD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311CompilationD1Ev called");
    return NULL;
}

void* _ZN3JSC2B311CompilationD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311CompilationD2Ev called");
    return NULL;
}

void* _ZN3JSC2B311MemoryValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311MemoryValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B311MemoryValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311MemoryValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B311MemoryValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311MemoryValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B311SwitchValue10appendCaseERKNS0_10SwitchCaseE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311SwitchValue10appendCaseERKNS0_10SwitchCaseE called");
    return NULL;
}

void* _ZN3JSC2B311SwitchValue14setFallThroughERKNS0_22GenericFrequentedBlockINS0_10BasicBlockEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311SwitchValue14setFallThroughERKNS0_22GenericFrequentedBlockINS0_10BasicBlockEEE called");
    return NULL;
}

void* _ZN3JSC2B311SwitchValueC1ENS0_6OriginEPNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311SwitchValueC1ENS0_6OriginEPNS0_5ValueE called");
    return NULL;
}

void* _ZN3JSC2B311SwitchValueC2ENS0_6OriginEPNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B311SwitchValueC2ENS0_6OriginEPNS0_5ValueE called");
    return NULL;
}

void* _ZN3JSC2B312Const32ValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B312Const32ValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B312Const32ValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B312Const32ValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B312Const32ValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B312Const32ValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B312Const64ValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B312Const64ValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B312Const64ValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B312Const64ValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B312Const64ValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B312Const64ValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B312UpsilonValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B312UpsilonValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B312UpsilonValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B312UpsilonValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B312UpsilonValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B312UpsilonValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B312shouldDumpIRENS0_18B3ComplitationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B312shouldDumpIRENS0_18B3ComplitationModeE called");
    return NULL;
}

void* _ZN3JSC2B313SlotBaseValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313SlotBaseValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B313SlotBaseValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313SlotBaseValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B313SlotBaseValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313SlotBaseValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B313StackmapValue13setConstraintEjRKNS0_8ValueRepE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313StackmapValue13setConstraintEjRKNS0_8ValueRepE called");
    return NULL;
}

void* _ZN3JSC2B313StackmapValue18appendSomeRegisterEPNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313StackmapValue18appendSomeRegisterEPNS0_5ValueE called");
    return NULL;
}

void* _ZN3JSC2B313StackmapValue19setConstrainedChildEjRKNS0_16ConstrainedValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313StackmapValue19setConstrainedChildEjRKNS0_16ConstrainedValueE called");
    return NULL;
}

void* _ZN3JSC2B313StackmapValue6appendEPNS0_5ValueERKNS0_8ValueRepE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313StackmapValue6appendEPNS0_5ValueERKNS0_8ValueRepE called");
    return NULL;
}

void* _ZN3JSC2B313StackmapValueC1ENS0_5Value16CheckedOpcodeTagENS0_4KindENS0_4TypeENS0_6OriginE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313StackmapValueC1ENS0_5Value16CheckedOpcodeTagENS0_4KindENS0_4TypeENS0_6OriginE called");
    return NULL;
}

void* _ZN3JSC2B313StackmapValueC2ENS0_5Value16CheckedOpcodeTagENS0_4KindENS0_4TypeENS0_6OriginE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313StackmapValueC2ENS0_5Value16CheckedOpcodeTagENS0_4KindENS0_4TypeENS0_6OriginE called");
    return NULL;
}

void* _ZN3JSC2B313StackmapValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313StackmapValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B313StackmapValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313StackmapValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B313StackmapValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313StackmapValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B313VariableValueC1ENS0_4KindENS0_6OriginEPNS0_8VariableE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313VariableValueC1ENS0_4KindENS0_6OriginEPNS0_8VariableE called");
    return NULL;
}

void* _ZN3JSC2B313VariableValueC1ENS0_4KindENS0_6OriginEPNS0_8VariableEPNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313VariableValueC1ENS0_4KindENS0_6OriginEPNS0_8VariableEPNS0_5ValueE called");
    return NULL;
}

void* _ZN3JSC2B313VariableValueC2ENS0_4KindENS0_6OriginEPNS0_8VariableE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313VariableValueC2ENS0_4KindENS0_6OriginEPNS0_8VariableE called");
    return NULL;
}

void* _ZN3JSC2B313VariableValueC2ENS0_4KindENS0_6OriginEPNS0_8VariableEPNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313VariableValueC2ENS0_4KindENS0_6OriginEPNS0_8VariableEPNS0_5ValueE called");
    return NULL;
}

void* _ZN3JSC2B313VariableValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313VariableValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B313VariableValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313VariableValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B313VariableValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313VariableValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B313moveConstantsERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B313moveConstantsERNS0_9ProcedureE called");
    return NULL;
}

void* _ZN3JSC2B314powDoubleInt32ERNS0_9ProcedureEPNS0_10BasicBlockENS0_6OriginEPNS0_5ValueES7_(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B314powDoubleInt32ERNS0_9ProcedureEPNS0_10BasicBlockENS0_6OriginEPNS0_5ValueES7_ called");
    return NULL;
}

void* _ZN3JSC2B314reduceStrengthERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B314reduceStrengthERNS0_9ProcedureE called");
    return NULL;
}

void* _ZN3JSC2B315ConstFloatValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B315ConstFloatValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B315ConstFloatValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B315ConstFloatValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B315ConstFloatValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B315ConstFloatValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B315PatchpointValueC1ENS0_4TypeENS0_6OriginE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B315PatchpointValueC1ENS0_4TypeENS0_6OriginE called");
    return NULL;
}

void* _ZN3JSC2B315PatchpointValueC2ENS0_4TypeENS0_6OriginE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B315PatchpointValueC2ENS0_4TypeENS0_6OriginE called");
    return NULL;
}

void* _ZN3JSC2B316ArgumentRegValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316ArgumentRegValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B316ArgumentRegValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316ArgumentRegValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B316ArgumentRegValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316ArgumentRegValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B316ConstDoubleValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316ConstDoubleValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B316ConstDoubleValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316ConstDoubleValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B316ConstDoubleValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316ConstDoubleValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B316OpaqueByproductsD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316OpaqueByproductsD1Ev called");
    return NULL;
}

void* _ZN3JSC2B316OpaqueByproductsD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316OpaqueByproductsD2Ev called");
    return NULL;
}

void* _ZN3JSC2B316WasmAddressValueC1ENS0_6OriginEPNS0_5ValueENS_12X86Registers10RegisterIDE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316WasmAddressValueC1ENS0_6OriginEPNS0_5ValueENS_12X86Registers10RegisterIDE called");
    return NULL;
}

void* _ZN3JSC2B316WasmAddressValueC2ENS0_6OriginEPNS0_5ValueENS_12X86Registers10RegisterIDE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316WasmAddressValueC2ENS0_6OriginEPNS0_5ValueENS_12X86Registers10RegisterIDE called");
    return NULL;
}

void* _ZN3JSC2B316WasmAddressValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316WasmAddressValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B316WasmAddressValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316WasmAddressValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B316WasmAddressValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B316WasmAddressValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B320WasmBoundsCheckValueC1ENS0_6OriginEPNS0_5ValueENS_12X86Registers10RegisterIDEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B320WasmBoundsCheckValueC1ENS0_6OriginEPNS0_5ValueENS_12X86Registers10RegisterIDEj called");
    return NULL;
}

void* _ZN3JSC2B320WasmBoundsCheckValueC2ENS0_6OriginEPNS0_5ValueENS_12X86Registers10RegisterIDEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B320WasmBoundsCheckValueC2ENS0_6OriginEPNS0_5ValueENS_12X86Registers10RegisterIDEj called");
    return NULL;
}

void* _ZN3JSC2B320prepareForGenerationERNS0_9ProcedureEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B320prepareForGenerationERNS0_9ProcedureEj called");
    return NULL;
}

void* _ZN3JSC2B33Air20prepareForGenerationERNS1_4CodeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B33Air20prepareForGenerationERNS1_4CodeE called");
    return NULL;
}

void* _ZN3JSC2B33Air4Code12addStackSlotEjNS1_13StackSlotKindEPNS0_9StackSlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B33Air4Code12addStackSlotEjNS1_13StackSlotKindEPNS0_9StackSlotE called");
    return NULL;
}

void* _ZN3JSC2B33Air4Code8addBlockEd(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B33Air4Code8addBlockEd called");
    return NULL;
}

void* _ZN3JSC2B33Air8generateERNS1_4CodeERNS_12CCallHelpersE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B33Air8generateERNS1_4CodeERNS_12CCallHelpersE called");
    return NULL;
}

void* _ZN3JSC2B33Air8validateERNS1_4CodeEPKc(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B33Air8validateERNS1_4CodeEPKc called");
    return NULL;
}

void* _ZN3JSC2B35Value14replaceWithNopEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35Value14replaceWithNopEv called");
    return NULL;
}

void* _ZN3JSC2B35Value14replaceWithPhiEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35Value14replaceWithPhiEv called");
    return NULL;
}

void* _ZN3JSC2B35Value15replaceWithJumpENS0_22GenericFrequentedBlockINS0_10BasicBlockEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35Value15replaceWithJumpENS0_22GenericFrequentedBlockINS0_10BasicBlockEEE called");
    return NULL;
}

void* _ZN3JSC2B35Value15replaceWithJumpEPNS0_10BasicBlockENS0_22GenericFrequentedBlockIS2_EE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35Value15replaceWithJumpEPNS0_10BasicBlockENS0_22GenericFrequentedBlockIS2_EE called");
    return NULL;
}

void* _ZN3JSC2B35Value15replaceWithOopsEPNS0_10BasicBlockE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35Value15replaceWithOopsEPNS0_10BasicBlockE called");
    return NULL;
}

void* _ZN3JSC2B35Value15replaceWithOopsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35Value15replaceWithOopsEv called");
    return NULL;
}

void* _ZN3JSC2B35Value17replaceWithBottomERNS0_12InsertionSetEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35Value17replaceWithBottomERNS0_12InsertionSetEm called");
    return NULL;
}

void* _ZN3JSC2B35Value19performSubstitutionEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35Value19performSubstitutionEv called");
    return NULL;
}

void* _ZN3JSC2B35Value19replaceWithIdentityEPS1_(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35Value19replaceWithIdentityEPS1_ called");
    return NULL;
}

void* _ZN3JSC2B35Value26replaceWithNopIgnoringTypeEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35Value26replaceWithNopIgnoringTypeEv called");
    return NULL;
}

void* _ZN3JSC2B35Value7badKindENS0_4KindEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35Value7badKindENS0_4KindEj called");
    return NULL;
}

void* _ZN3JSC2B35Value7typeForENS0_4KindEPS1_S3_(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35Value7typeForENS0_4KindEPS1_S3_ called");
    return NULL;
}

void* _ZN3JSC2B35ValueD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35ValueD0Ev called");
    return NULL;
}

void* _ZN3JSC2B35ValueD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35ValueD1Ev called");
    return NULL;
}

void* _ZN3JSC2B35ValueD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B35ValueD2Ev called");
    return NULL;
}

void* _ZN3JSC2B37compileERNS_2VMERNS0_9ProcedureEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B37compileERNS_2VMERNS0_9ProcedureEj called");
    return NULL;
}

void* _ZN3JSC2B38generateERNS0_9ProcedureERNS_12CCallHelpersE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B38generateERNS0_9ProcedureERNS_12CCallHelpersE called");
    return NULL;
}

void* _ZN3JSC2B38validateERNS0_9ProcedureEPKc(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B38validateERNS0_9ProcedureEPKc called");
    return NULL;
}

void* _ZN3JSC2B39Procedure11addVariableENS0_4TypeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39Procedure11addVariableENS0_4TypeE called");
    return NULL;
}

void* _ZN3JSC2B39Procedure11pinRegisterENS_3RegE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39Procedure11pinRegisterENS_3RegE called");
    return NULL;
}

void* _ZN3JSC2B39Procedure12addStackSlotEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39Procedure12addStackSlotEj called");
    return NULL;
}

void* _ZN3JSC2B39Procedure12addValueImplEPNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39Procedure12addValueImplEPNS0_5ValueE called");
    return NULL;
}

void* _ZN3JSC2B39Procedure14addDataSectionEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39Procedure14addDataSectionEm called");
    return NULL;
}

void* _ZN3JSC2B39Procedure17resetReachabilityEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39Procedure17resetReachabilityEv called");
    return NULL;
}

void* _ZN3JSC2B39Procedure27setWasmBoundsCheckGeneratorEN3WTF6RefPtrINS2_10SharedTaskIFvRNS_12CCallHelpersENS_12X86Registers10RegisterIDEjEEEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39Procedure27setWasmBoundsCheckGeneratorEN3WTF6RefPtrINS2_10SharedTaskIFvRNS_12CCallHelpersENS_12X86Registers10RegisterIDEjEEEEE called");
    return NULL;
}

void* _ZN3JSC2B39Procedure8addBlockEd(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39Procedure8addBlockEd called");
    return NULL;
}

void* _ZN3JSC2B39ProcedureC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39ProcedureC1Ev called");
    return NULL;
}

void* _ZN3JSC2B39ProcedureC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39ProcedureC2Ev called");
    return NULL;
}

void* _ZN3JSC2B39ProcedureD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39ProcedureD1Ev called");
    return NULL;
}

void* _ZN3JSC2B39ProcedureD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39ProcedureD2Ev called");
    return NULL;
}

void* _ZN3JSC2B39UseCountsC1ERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39UseCountsC1ERNS0_9ProcedureE called");
    return NULL;
}

void* _ZN3JSC2B39UseCountsC2ERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39UseCountsC2ERNS0_9ProcedureE called");
    return NULL;
}

void* _ZN3JSC2B39UseCountsD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39UseCountsD1Ev called");
    return NULL;
}

void* _ZN3JSC2B39UseCountsD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2B39UseCountsD2Ev called");
    return NULL;
}

void* _ZN3JSC2VM10ClientDataD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM10ClientDataD0Ev called");
    return NULL;
}

void* _ZN3JSC2VM10ClientDataD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM10ClientDataD1Ev called");
    return NULL;
}

void* _ZN3JSC2VM10ClientDataD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM10ClientDataD2Ev called");
    return NULL;
}

void* _ZN3JSC2VM12createLeakedENS_8HeapTypeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM12createLeakedENS_8HeapTypeE called");
    return NULL;
}

void* _ZN3JSC2VM13deleteAllCodeENS_19DeleteAllCodeEffortE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM13deleteAllCodeENS_19DeleteAllCodeEffortE called");
    return NULL;
}

void* _ZN3JSC2VM14ensureWatchdogEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM14ensureWatchdogEv called");
    return NULL;
}

void* _ZN3JSC2VM14queueMicrotaskEPNS_14JSGlobalObjectEN3WTF10PassRefPtrINS_9MicrotaskEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM14queueMicrotaskEPNS_14JSGlobalObjectEN3WTF10PassRefPtrINS_9MicrotaskEEE called");
    return NULL;
}

void* _ZN3JSC2VM14resetDateCacheEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM14resetDateCacheEv called");
    return NULL;
}

void* _ZN3JSC2VM14sharedInstanceEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM14sharedInstanceEv called");
    return NULL;
}

void* _ZN3JSC2VM14throwExceptionEPNS_9ExecStateENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM14throwExceptionEPNS_9ExecStateENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC2VM14throwExceptionEPNS_9ExecStateEPNS_8JSObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM14throwExceptionEPNS_9ExecStateEPNS_8JSObjectE called");
    return NULL;
}

void* _ZN3JSC2VM14throwExceptionEPNS_9ExecStateEPNS_9ExceptionE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM14throwExceptionEPNS_9ExecStateEPNS_9ExceptionE called");
    return NULL;
}

void* _ZN3JSC2VM15drainMicrotasksEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM15drainMicrotasksEv called");
    return NULL;
}

void* _ZN3JSC2VM15dumpRegExpTraceEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM15dumpRegExpTraceEv called");
    return NULL;
}

void* _ZN3JSC2VM17addImpurePropertyERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM17addImpurePropertyERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC2VM18ensureHeapProfilerEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM18ensureHeapProfilerEv called");
    return NULL;
}

void* _ZN3JSC2VM19deleteAllLinkedCodeENS_19DeleteAllCodeEffortE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM19deleteAllLinkedCodeENS_19DeleteAllCodeEffortE called");
    return NULL;
}

void* _ZN3JSC2VM20dumpTypeProfilerDataEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM20dumpTypeProfilerDataEv called");
    return NULL;
}

void* _ZN3JSC2VM20sharedInstanceExistsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM20sharedInstanceExistsEv called");
    return NULL;
}

void* _ZN3JSC2VM22ensureSamplingProfilerEON3WTF6RefPtrINS1_9StopwatchEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM22ensureSamplingProfilerEON3WTF6RefPtrINS1_9StopwatchEEE called");
    return NULL;
}

void* _ZN3JSC2VM6createENS_8HeapTypeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM6createENS_8HeapTypeE called");
    return NULL;
}

void* _ZN3JSC2VM8whenIdleENSt3__18functionIFvvEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VM8whenIdleENSt3__18functionIFvvEEE called");
    return NULL;
}

void* _ZN3JSC2VMD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VMD1Ev called");
    return NULL;
}

void* _ZN3JSC2VMD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC2VMD2Ev called");
    return NULL;
}

void* _ZN3JSC30isTerminatedExecutionExceptionEPNS_9ExceptionE(void)
{
    if (verbose) puts("STUB: _ZN3JSC30isTerminatedExecutionExceptionEPNS_9ExceptionE called");
    return NULL;
}

void* _ZN3JSC30waitForAsynchronousDisassemblyEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC30waitForAsynchronousDisassemblyEv called");
    return NULL;
}

void* _ZN3JSC31getHashMapImplKeyValueClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC31getHashMapImplKeyValueClassInfoEv called");
    return NULL;
}

void* _ZN3JSC31numberOfStaticOSRExitFuzzChecksEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC31numberOfStaticOSRExitFuzzChecksEv called");
    return NULL;
}

void* _ZN3JSC33getHashMapBucketKeyValueClassInfoEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC33getHashMapBucketKeyValueClassInfoEv called");
    return NULL;
}

void* _ZN3JSC33throwTerminatedExecutionExceptionEPNS_9ExecStateERNS_10ThrowScopeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC33throwTerminatedExecutionExceptionEPNS_9ExecStateERNS_10ThrowScopeE called");
    return NULL;
}

void* _ZN3JSC35getSomeBaselineCodeBlockForFunctionENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC35getSomeBaselineCodeBlockForFunctionENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC37parseDateFromNullTerminatedCharactersERNS_2VMEPKc(void)
{
    if (verbose) puts("STUB: _ZN3JSC37parseDateFromNullTerminatedCharactersERNS_2VMEPKc called");
    return NULL;
}

void* _ZN3JSC38numberOfExecutableAllocationFuzzChecksEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC38numberOfExecutableAllocationFuzzChecksEv called");
    return NULL;
}

void* _ZN3JSC3DFG10isCrashingEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC3DFG10isCrashingEv called");
    return NULL;
}

void* _ZN3JSC3DFG18getNumCompilationsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC3DFG18getNumCompilationsEv called");
    return NULL;
}

void* _ZN3JSC3JIT16compileTimeStatsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC3JIT16compileTimeStatsEv called");
    return NULL;
}

void* _ZN3JSC41DeferredStructureTransitionWatchpointFireC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC41DeferredStructureTransitionWatchpointFireC1Ev called");
    return NULL;
}

void* _ZN3JSC41DeferredStructureTransitionWatchpointFireC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC41DeferredStructureTransitionWatchpointFireC2Ev called");
    return NULL;
}

void* _ZN3JSC41DeferredStructureTransitionWatchpointFireD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC41DeferredStructureTransitionWatchpointFireD1Ev called");
    return NULL;
}

void* _ZN3JSC41DeferredStructureTransitionWatchpointFireD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC41DeferredStructureTransitionWatchpointFireD2Ev called");
    return NULL;
}

void* _ZN3JSC41constructFunctionSkippingEvalEnabledCheckEPNS_9ExecStateEPNS_14JSGlobalObjectERKNS_7ArgListERKNS_10IdentifierERKN3WTF6StringERKNSA_12TextPositionEiNS_24FunctionConstructionModeENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC41constructFunctionSkippingEvalEnabledCheckEPNS_9ExecStateEPNS_14JSGlobalObjectERKNS_7ArgListERKNS_10IdentifierERKN3WTF6StringERKNSA_12TextPositionEiNS_24FunctionConstructionModeENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC49throwConstructorCannotBeCalledAsFunctionTypeErrorEPNS_9ExecStateERNS_10ThrowScopeEPKc(void)
{
    if (verbose) puts("STUB: _ZN3JSC49throwConstructorCannotBeCalledAsFunctionTypeErrorEPNS_9ExecStateERNS_10ThrowScopeEPKc called");
    return NULL;
}

void* _ZN3JSC4Heap10setRunLoopEP11__CFRunLoop(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap10setRunLoopEP11__CFRunLoop called");
    return NULL;
}

void* _ZN3JSC4Heap11collectSyncESt8optionalINS_15CollectionScopeEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap11collectSyncESt8optionalINS_15CollectionScopeEE called");
    return NULL;
}

void* _ZN3JSC4Heap11objectCountEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap11objectCountEv called");
    return NULL;
}

void* _ZN3JSC4Heap12addFinalizerEPNS_6JSCellEPFvS2_E(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap12addFinalizerEPNS_6JSCellEPFvS2_E called");
    return NULL;
}

void* _ZN3JSC4Heap12collectAsyncESt8optionalINS_15CollectionScopeEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap12collectAsyncESt8optionalINS_15CollectionScopeEE called");
    return NULL;
}

void* _ZN3JSC4Heap15extraMemorySizeEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap15extraMemorySizeEv called");
    return NULL;
}

void* _ZN3JSC4Heap16objectTypeCountsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap16objectTypeCountsEv called");
    return NULL;
}

void* _ZN3JSC4Heap17acquireAccessSlowEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap17acquireAccessSlowEv called");
    return NULL;
}

void* _ZN3JSC4Heap17collectAllGarbageEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap17collectAllGarbageEv called");
    return NULL;
}

void* _ZN3JSC4Heap17globalObjectCountEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap17globalObjectCountEv called");
    return NULL;
}

void* _ZN3JSC4Heap17isValidAllocationEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap17isValidAllocationEm called");
    return NULL;
}

void* _ZN3JSC4Heap17registerWeakGCMapEPvNSt3__18functionIFvvEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap17registerWeakGCMapEPvNSt3__18functionIFvvEEE called");
    return NULL;
}

void* _ZN3JSC4Heap17releaseAccessSlowEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap17releaseAccessSlowEv called");
    return NULL;
}

void* _ZN3JSC4Heap18addToRememberedSetEPKNS_6JSCellE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap18addToRememberedSetEPKNS_6JSCellE called");
    return NULL;
}

void* _ZN3JSC4Heap19isCurrentThreadBusyEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap19isCurrentThreadBusyEv called");
    return NULL;
}

void* _ZN3JSC4Heap19unregisterWeakGCMapEPv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap19unregisterWeakGCMapEPv called");
    return NULL;
}

void* _ZN3JSC4Heap20addMarkingConstraintENSt3__110unique_ptrINS_17MarkingConstraintENS1_14default_deleteIS3_EEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap20addMarkingConstraintENSt3__110unique_ptrINS_17MarkingConstraintENS1_14default_deleteIS3_EEEE called");
    return NULL;
}

void* _ZN3JSC4Heap20edenActivityCallbackEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap20edenActivityCallbackEv called");
    return NULL;
}

void* _ZN3JSC4Heap20fullActivityCallbackEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap20fullActivityCallbackEv called");
    return NULL;
}

void* _ZN3JSC4Heap20protectedObjectCountEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap20protectedObjectCountEv called");
    return NULL;
}

void* _ZN3JSC4Heap20writeBarrierSlowPathEPKNS_6JSCellE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap20writeBarrierSlowPathEPKNS_6JSCellE called");
    return NULL;
}

void* _ZN3JSC4Heap24reportExtraMemoryVisitedEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap24reportExtraMemoryVisitedEm called");
    return NULL;
}

void* _ZN3JSC4Heap25protectedObjectTypeCountsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap25protectedObjectTypeCountsEv called");
    return NULL;
}

void* _ZN3JSC4Heap26protectedGlobalObjectCountEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap26protectedGlobalObjectCountEv called");
    return NULL;
}

void* _ZN3JSC4Heap26reportAbandonedObjectGraphEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap26reportAbandonedObjectGraphEv called");
    return NULL;
}

void* _ZN3JSC4Heap27reportExternalMemoryVisitedEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap27reportExternalMemoryVisitedEm called");
    return NULL;
}

void* _ZN3JSC4Heap32setGarbageCollectionTimerEnabledEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap32setGarbageCollectionTimerEnabledEb called");
    return NULL;
}

void* _ZN3JSC4Heap34collectAllGarbageIfNotDoneRecentlyEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap34collectAllGarbageIfNotDoneRecentlyEv called");
    return NULL;
}

void* _ZN3JSC4Heap34reportExtraMemoryAllocatedSlowCaseEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap34reportExtraMemoryAllocatedSlowCaseEm called");
    return NULL;
}

void* _ZN3JSC4Heap35deprecatedReportExtraMemorySlowCaseEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap35deprecatedReportExtraMemorySlowCaseEm called");
    return NULL;
}

void* _ZN3JSC4Heap39decrementDeferralDepthAndGCIfNeededSlowEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap39decrementDeferralDepthAndGCIfNeededSlowEv called");
    return NULL;
}

void* _ZN3JSC4Heap4sizeEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap4sizeEv called");
    return NULL;
}

void* _ZN3JSC4Heap7protectENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap7protectENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC4Heap7sweeperEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap7sweeperEv called");
    return NULL;
}

void* _ZN3JSC4Heap8capacityEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap8capacityEv called");
    return NULL;
}

void* _ZN3JSC4Heap9unprotectENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Heap9unprotectENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC4Wasm17ModuleInformationD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Wasm17ModuleInformationD1Ev called");
    return NULL;
}

void* _ZN3JSC4Wasm17ModuleInformationD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Wasm17ModuleInformationD2Ev called");
    return NULL;
}

void* _ZN3JSC4Wasm4Plan17initializeCalleesEPNS_14JSGlobalObjectENSt3__18functionIFvjPNS_19JSWebAssemblyCalleeES7_EEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Wasm4Plan17initializeCalleesEPNS_14JSGlobalObjectENSt3__18functionIFvjPNS_19JSWebAssemblyCalleeES7_EEE called");
    return NULL;
}

void* _ZN3JSC4Wasm4Plan3runEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Wasm4Plan3runEv called");
    return NULL;
}

void* _ZN3JSC4Wasm4PlanC1EPNS_2VMEN3WTF6VectorIhLm0ENS4_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Wasm4PlanC1EPNS_2VMEN3WTF6VectorIhLm0ENS4_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN3JSC4Wasm4PlanC1EPNS_2VMEPKhm(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Wasm4PlanC1EPNS_2VMEPKhm called");
    return NULL;
}

void* _ZN3JSC4Wasm4PlanC2EPNS_2VMEN3WTF6VectorIhLm0ENS4_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Wasm4PlanC2EPNS_2VMEN3WTF6VectorIhLm0ENS4_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN3JSC4Wasm4PlanC2EPNS_2VMEPKhm(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Wasm4PlanC2EPNS_2VMEPKhm called");
    return NULL;
}

void* _ZN3JSC4Wasm4PlanD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Wasm4PlanD1Ev called");
    return NULL;
}

void* _ZN3JSC4Wasm4PlanD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Wasm4PlanD2Ev called");
    return NULL;
}

void* _ZN3JSC4Wasm6MemoryC1ENS0_9PageCountES2_(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Wasm6MemoryC1ENS0_9PageCountES2_ called");
    return NULL;
}

void* _ZN3JSC4Wasm6MemoryC2ENS0_9PageCountES2_(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Wasm6MemoryC2ENS0_9PageCountES2_ called");
    return NULL;
}

void* _ZN3JSC4Yarr11YarrPattern12errorMessageENS1_9ErrorCodeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr11YarrPattern12errorMessageENS1_9ErrorCodeE called");
    return NULL;
}

void* _ZN3JSC4Yarr11YarrPatternC1ERKN3WTF6StringENS_11RegExpFlagsEPPKcPv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr11YarrPatternC1ERKN3WTF6StringENS_11RegExpFlagsEPPKcPv called");
    return NULL;
}

void* _ZN3JSC4Yarr11YarrPatternC2ERKN3WTF6StringENS_11RegExpFlagsEPPKcPv(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr11YarrPatternC2ERKN3WTF6StringENS_11RegExpFlagsEPPKcPv called");
    return NULL;
}

void* _ZN3JSC4Yarr11byteCompileERNS0_11YarrPatternEPN3WTF20BumpPointerAllocatorEPNS3_4LockE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr11byteCompileERNS0_11YarrPatternEPN3WTF20BumpPointerAllocatorEPNS3_4LockE called");
    return NULL;
}

void* _ZN3JSC4Yarr17RegularExpressionC1ERKN3WTF6StringENS2_19TextCaseSensitivityENS0_13MultilineModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr17RegularExpressionC1ERKN3WTF6StringENS2_19TextCaseSensitivityENS0_13MultilineModeE called");
    return NULL;
}

void* _ZN3JSC4Yarr17RegularExpressionC1ERKS1_(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr17RegularExpressionC1ERKS1_ called");
    return NULL;
}

void* _ZN3JSC4Yarr17RegularExpressionC2ERKN3WTF6StringENS2_19TextCaseSensitivityENS0_13MultilineModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr17RegularExpressionC2ERKN3WTF6StringENS2_19TextCaseSensitivityENS0_13MultilineModeE called");
    return NULL;
}

void* _ZN3JSC4Yarr17RegularExpressionC2ERKS1_(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr17RegularExpressionC2ERKS1_ called");
    return NULL;
}

void* _ZN3JSC4Yarr17RegularExpressionD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr17RegularExpressionD1Ev called");
    return NULL;
}

void* _ZN3JSC4Yarr17RegularExpressionD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr17RegularExpressionD2Ev called");
    return NULL;
}

void* _ZN3JSC4Yarr17RegularExpressionaSERKS1_(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr17RegularExpressionaSERKS1_ called");
    return NULL;
}

void* _ZN3JSC4Yarr7replaceERN3WTF6StringERKNS0_17RegularExpressionERKS2_(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr7replaceERN3WTF6StringERKNS0_17RegularExpressionERKS2_ called");
    return NULL;
}

void* _ZN3JSC4Yarr9interpretEPNS0_15BytecodePatternERKN3WTF6StringEjPj(void)
{
    if (verbose) puts("STUB: _ZN3JSC4Yarr9interpretEPNS0_15BytecodePatternERKN3WTF6StringEjPj called");
    return NULL;
}

void* _ZN3JSC4callEPNS_9ExecStateENS_7JSValueENS_8CallTypeERKNS_8CallDataES2_RKNS_7ArgListE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4callEPNS_9ExecStateENS_7JSValueENS_8CallTypeERKNS_8CallDataES2_RKNS_7ArgListE called");
    return NULL;
}

void* _ZN3JSC4callEPNS_9ExecStateENS_7JSValueENS_8CallTypeERKNS_8CallDataES2_RKNS_7ArgListERN3WTF8NakedPtrINS_9ExceptionEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC4callEPNS_9ExecStateENS_7JSValueENS_8CallTypeERKNS_8CallDataES2_RKNS_7ArgListERN3WTF8NakedPtrINS_9ExceptionEEE called");
    return NULL;
}

void* _ZN3JSC5LLInt4Data13finalizeStatsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC5LLInt4Data13finalizeStatsEv called");
    return NULL;
}

void* _ZN3JSC6DOMJIT12AbstractHeap7computeEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC6DOMJIT12AbstractHeap7computeEj called");
    return NULL;
}

void* _ZN3JSC6JSCell11getCallDataEPS0_RNS_8CallDataE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSCell11getCallDataEPS0_RNS_8CallDataE called");
    return NULL;
}

void* _ZN3JSC6JSCell12dumpToStreamEPKS0_RN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSCell12dumpToStreamEPKS0_RN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZN3JSC6JSCell12heapSnapshotEPS0_RNS_19HeapSnapshotBuilderE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSCell12heapSnapshotEPS0_RNS_19HeapSnapshotBuilderE called");
    return NULL;
}

void* _ZN3JSC6JSCell13estimatedSizeEPS0_(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSCell13estimatedSizeEPS0_ called");
    return NULL;
}

void* _ZN3JSC6JSCell16getConstructDataEPS0_RNS_13ConstructDataE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSCell16getConstructDataEPS0_RNS_13ConstructDataE called");
    return NULL;
}

void* _ZN3JSC6JSCell17customHasInstanceEPNS_8JSObjectEPNS_9ExecStateENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSCell17customHasInstanceEPNS_8JSObjectEPNS_9ExecStateENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC6JSCell17getTypedArrayImplEPNS_17JSArrayBufferViewE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSCell17getTypedArrayImplEPNS_17JSArrayBufferViewE called");
    return NULL;
}

void* _ZN3JSC6JSCell22slowDownAndWasteMemoryEPNS_17JSArrayBufferViewE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSCell22slowDownAndWasteMemoryEPNS_17JSArrayBufferViewE called");
    return NULL;
}

void* _ZN3JSC6JSCell7destroyEPS0_(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSCell7destroyEPS0_ called");
    return NULL;
}

void* _ZN3JSC6JSCell9getObjectEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSCell9getObjectEv called");
    return NULL;
}

void* _ZN3JSC6JSLock12DropAllLocksC1EPNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLock12DropAllLocksC1EPNS_2VME called");
    return NULL;
}

void* _ZN3JSC6JSLock12DropAllLocksC1EPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLock12DropAllLocksC1EPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC6JSLock12DropAllLocksC1ERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLock12DropAllLocksC1ERNS_2VME called");
    return NULL;
}

void* _ZN3JSC6JSLock12DropAllLocksC2EPNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLock12DropAllLocksC2EPNS_2VME called");
    return NULL;
}

void* _ZN3JSC6JSLock12DropAllLocksC2EPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLock12DropAllLocksC2EPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC6JSLock12DropAllLocksC2ERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLock12DropAllLocksC2ERNS_2VME called");
    return NULL;
}

void* _ZN3JSC6JSLock12DropAllLocksD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLock12DropAllLocksD1Ev called");
    return NULL;
}

void* _ZN3JSC6JSLock12DropAllLocksD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLock12DropAllLocksD2Ev called");
    return NULL;
}

void* _ZN3JSC6JSLock18setExclusiveThreadENSt3__111__thread_idE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLock18setExclusiveThreadENSt3__111__thread_idE called");
    return NULL;
}

void* _ZN3JSC6JSLock26currentThreadIsHoldingLockEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLock26currentThreadIsHoldingLockEv called");
    return NULL;
}

void* _ZN3JSC6JSLock4lockEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLock4lockEv called");
    return NULL;
}

void* _ZN3JSC6JSLock6unlockEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLock6unlockEv called");
    return NULL;
}

void* _ZN3JSC6JSLockD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLockD1Ev called");
    return NULL;
}

void* _ZN3JSC6JSLockD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC6JSLockD2Ev called");
    return NULL;
}

void* _ZN3JSC6RegExp5matchERNS_2VMERKN3WTF6StringEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC6RegExp5matchERNS_2VMERKN3WTF6StringEj called");
    return NULL;
}

void* _ZN3JSC6RegExp5matchERNS_2VMERKN3WTF6StringEjRNS3_6VectorIiLm0ENS3_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6RegExp5matchERNS_2VMERKN3WTF6StringEjRNS3_6VectorIiLm0ENS3_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN3JSC6RegExp6createERNS_2VMERKN3WTF6StringENS_11RegExpFlagsE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6RegExp6createERNS_2VMERKN3WTF6StringENS_11RegExpFlagsE called");
    return NULL;
}

void* _ZN3JSC6Symbol6createERNS_2VMERN3WTF10SymbolImplE(void)
{
    if (verbose) puts("STUB: _ZN3JSC6Symbol6createERNS_2VMERN3WTF10SymbolImplE called");
    return NULL;
}

void* _ZN3JSC7JSArray11fillArgListEPNS_9ExecStateERNS_20MarkedArgumentBufferE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSArray11fillArgListEPNS_9ExecStateERNS_20MarkedArgumentBufferE called");
    return NULL;
}

void* _ZN3JSC7JSArray15copyToArgumentsEPNS_9ExecStateENS_15VirtualRegisterEjj(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSArray15copyToArgumentsEPNS_9ExecStateENS_15VirtualRegisterEjj called");
    return NULL;
}

void* _ZN3JSC7JSArray17defineOwnPropertyEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSArray17defineOwnPropertyEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb called");
    return NULL;
}

void* _ZN3JSC7JSArray18getOwnPropertySlotEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERNS_12PropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSArray18getOwnPropertySlotEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERNS_12PropertySlotE called");
    return NULL;
}

void* _ZN3JSC7JSArray22tryCreateUninitializedERNS_2VMEPNS_17GCDeferralContextEPNS_9StructureEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSArray22tryCreateUninitializedERNS_2VMEPNS_17GCDeferralContextEPNS_9StructureEj called");
    return NULL;
}

void* _ZN3JSC7JSArray26shiftCountWithArrayStorageERNS_2VMEjjPNS_12ArrayStorageE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSArray26shiftCountWithArrayStorageERNS_2VMEjjPNS_12ArrayStorageE called");
    return NULL;
}

void* _ZN3JSC7JSArray27getOwnNonIndexPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSArray27getOwnNonIndexPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC7JSArray3popEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSArray3popEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC7JSArray4pushEPNS_9ExecStateENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSArray4pushEPNS_9ExecStateENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC7JSArray9setLengthEPNS_9ExecStateEjb(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSArray9setLengthEPNS_9ExecStateEjb called");
    return NULL;
}

void* _ZN3JSC7JSProxy10putByIndexEPNS_6JSCellEPNS_9ExecStateEjNS_7JSValueEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy10putByIndexEPNS_6JSCellEPNS_9ExecStateEjNS_7JSValueEb called");
    return NULL;
}

void* _ZN3JSC7JSProxy12getPrototypeEPNS_8JSObjectEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy12getPrototypeEPNS_8JSObjectEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC7JSProxy12setPrototypeEPNS_8JSObjectEPNS_9ExecStateENS_7JSValueEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy12setPrototypeEPNS_8JSObjectEPNS_9ExecStateENS_7JSValueEb called");
    return NULL;
}

void* _ZN3JSC7JSProxy13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE called");
    return NULL;
}

void* _ZN3JSC7JSProxy14deletePropertyEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy14deletePropertyEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameE called");
    return NULL;
}

void* _ZN3JSC7JSProxy16getPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy16getPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC7JSProxy17defineOwnPropertyEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy17defineOwnPropertyEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb called");
    return NULL;
}

void* _ZN3JSC7JSProxy17preventExtensionsEPNS_8JSObjectEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy17preventExtensionsEPNS_8JSObjectEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC7JSProxy18getOwnPropertySlotEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERNS_12PropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy18getOwnPropertySlotEPNS_8JSObjectEPNS_9ExecStateENS_12PropertyNameERNS_12PropertySlotE called");
    return NULL;
}

void* _ZN3JSC7JSProxy19getEnumerableLengthEPNS_9ExecStateEPNS_8JSObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy19getEnumerableLengthEPNS_9ExecStateEPNS_8JSObjectE called");
    return NULL;
}

void* _ZN3JSC7JSProxy19getOwnPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy19getOwnPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC7JSProxy21deletePropertyByIndexEPNS_6JSCellEPNS_9ExecStateEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy21deletePropertyByIndexEPNS_6JSCellEPNS_9ExecStateEj called");
    return NULL;
}

void* _ZN3JSC7JSProxy23getGenericPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy23getGenericPropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC7JSProxy25getOwnPropertySlotByIndexEPNS_8JSObjectEPNS_9ExecStateEjRNS_12PropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy25getOwnPropertySlotByIndexEPNS_8JSObjectEPNS_9ExecStateEjRNS_12PropertySlotE called");
    return NULL;
}

void* _ZN3JSC7JSProxy25getStructurePropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy25getStructurePropertyNamesEPNS_8JSObjectEPNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC7JSProxy3putEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameENS_7JSValueERNS_15PutPropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy3putEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameENS_7JSValueERNS_15PutPropertySlotE called");
    return NULL;
}

void* _ZN3JSC7JSProxy9classNameEPKNS_8JSObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy9classNameEPKNS_8JSObjectE called");
    return NULL;
}

void* _ZN3JSC7JSProxy9setTargetERNS_2VMEPNS_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSProxy9setTargetERNS_2VMEPNS_14JSGlobalObjectE called");
    return NULL;
}

void* _ZN3JSC7JSValue13isValidCalleeEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSValue13isValidCalleeEv called");
    return NULL;
}

void* _ZN3JSC7JSValue14putToPrimitiveEPNS_9ExecStateENS_12PropertyNameES0_RNS_15PutPropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSValue14putToPrimitiveEPNS_9ExecStateENS_12PropertyNameES0_RNS_15PutPropertySlotE called");
    return NULL;
}

void* _ZN3JSC7JSValue21putToPrimitiveByIndexEPNS_9ExecStateEjS0_b(void)
{
    if (verbose) puts("STUB: _ZN3JSC7JSValue21putToPrimitiveByIndexEPNS_9ExecStateEjS0_b called");
    return NULL;
}

void* _ZN3JSC7Options10initializeEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC7Options10initializeEv called");
    return NULL;
}

void* _ZN3JSC7Options10setOptionsEPKc(void)
{
    if (verbose) puts("STUB: _ZN3JSC7Options10setOptionsEPKc called");
    return NULL;
}

void* _ZN3JSC7Options14dumpAllOptionsEP7__sFILENS0_9DumpLevelEPKc(void)
{
    if (verbose) puts("STUB: _ZN3JSC7Options14dumpAllOptionsEP7__sFILENS0_9DumpLevelEPKc called");
    return NULL;
}

void* _ZN3JSC7Options21dumpAllOptionsInALineERN3WTF13StringBuilderE(void)
{
    if (verbose) puts("STUB: _ZN3JSC7Options21dumpAllOptionsInALineERN3WTF13StringBuilderE called");
    return NULL;
}

void* _ZN3JSC7Options23enableRestrictedOptionsEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC7Options23enableRestrictedOptionsEb called");
    return NULL;
}

void* _ZN3JSC7Options24ensureOptionsAreCoherentEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC7Options24ensureOptionsAreCoherentEv called");
    return NULL;
}

void* _ZN3JSC7Options9setOptionEPKc(void)
{
    if (verbose) puts("STUB: _ZN3JSC7Options9setOptionEPKc called");
    return NULL;
}

void* _ZN3JSC7WeakSet13findAllocatorEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC7WeakSet13findAllocatorEv called");
    return NULL;
}

void* _ZN3JSC8DataView6createEN3WTF10PassRefPtrINS_11ArrayBufferEEEjj(void)
{
    if (verbose) puts("STUB: _ZN3JSC8DataView6createEN3WTF10PassRefPtrINS_11ArrayBufferEEEjj called");
    return NULL;
}

void* _ZN3JSC8Debugger10isAttachedEPNS_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger10isAttachedEPNS_14JSGlobalObjectE called");
    return NULL;
}

void* _ZN3JSC8Debugger11atStatementEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger11atStatementEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger11returnEventEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger11returnEventEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger11unwindEventEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger11unwindEventEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger12atExpressionEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger12atExpressionEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger12breakProgramEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger12breakProgramEv called");
    return NULL;
}

void* _ZN3JSC8Debugger13hasBreakpointEmRKN3WTF12TextPositionEPNS_10BreakpointE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger13hasBreakpointEmRKN3WTF12TextPositionEPNS_10BreakpointE called");
    return NULL;
}

void* _ZN3JSC8Debugger13pauseIfNeededEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger13pauseIfNeededEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger13setBreakpointERNS_10BreakpointERb(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger13setBreakpointERNS_10BreakpointERb called");
    return NULL;
}

void* _ZN3JSC8Debugger14addToBlacklistEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger14addToBlacklistEm called");
    return NULL;
}

void* _ZN3JSC8Debugger14clearBlacklistEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger14clearBlacklistEv called");
    return NULL;
}

void* _ZN3JSC8Debugger15clearParsedDataEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger15clearParsedDataEv called");
    return NULL;
}

void* _ZN3JSC8Debugger15continueProgramEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger15continueProgramEv called");
    return NULL;
}

void* _ZN3JSC8Debugger15setSteppingModeENS0_12SteppingModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger15setSteppingModeENS0_12SteppingModeE called");
    return NULL;
}

void* _ZN3JSC8Debugger15updateCallFrameEPNS_9ExecStateENS0_21CallFrameUpdateActionE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger15updateCallFrameEPNS_9ExecStateENS0_21CallFrameUpdateActionE called");
    return NULL;
}

void* _ZN3JSC8Debugger16applyBreakpointsEPNS_9CodeBlockE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger16applyBreakpointsEPNS_9CodeBlockE called");
    return NULL;
}

void* _ZN3JSC8Debugger16clearBreakpointsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger16clearBreakpointsEv called");
    return NULL;
}

void* _ZN3JSC8Debugger16removeBreakpointEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger16removeBreakpointEm called");
    return NULL;
}

void* _ZN3JSC8Debugger16toggleBreakpointEPNS_9CodeBlockERNS_10BreakpointENS0_15BreakpointStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger16toggleBreakpointEPNS_9CodeBlockERNS_10BreakpointENS0_15BreakpointStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger16toggleBreakpointERNS_10BreakpointENS0_15BreakpointStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger16toggleBreakpointERNS_10BreakpointENS0_15BreakpointStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger17debuggerParseDataEmPNS_14SourceProviderE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger17debuggerParseDataEmPNS_14SourceProviderE called");
    return NULL;
}

void* _ZN3JSC8Debugger17didEvaluateScriptEdNS_15ProfilingReasonE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger17didEvaluateScriptEdNS_15ProfilingReasonE called");
    return NULL;
}

void* _ZN3JSC8Debugger17didExecuteProgramEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger17didExecuteProgramEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger17registerCodeBlockEPNS_9CodeBlockE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger17registerCodeBlockEPNS_9CodeBlockE called");
    return NULL;
}

void* _ZN3JSC8Debugger17resolveBreakpointERNS_10BreakpointEPNS_14SourceProviderE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger17resolveBreakpointERNS_10BreakpointEPNS_14SourceProviderE called");
    return NULL;
}

void* _ZN3JSC8Debugger17stepIntoStatementEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger17stepIntoStatementEv called");
    return NULL;
}

void* _ZN3JSC8Debugger17stepOutOfFunctionEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger17stepOutOfFunctionEv called");
    return NULL;
}

void* _ZN3JSC8Debugger17stepOverStatementEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger17stepOverStatementEv called");
    return NULL;
}

void* _ZN3JSC8Debugger18didReachBreakpointEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger18didReachBreakpointEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger18setProfilingClientEPNS0_15ProfilingClientE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger18setProfilingClientEPNS0_15ProfilingClientE called");
    return NULL;
}

void* _ZN3JSC8Debugger18willEvaluateScriptEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger18willEvaluateScriptEv called");
    return NULL;
}

void* _ZN3JSC8Debugger18willExecuteProgramEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger18willExecuteProgramEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger19clearNextPauseStateEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger19clearNextPauseStateEv called");
    return NULL;
}

void* _ZN3JSC8Debugger21clearDebuggerRequestsEPNS_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger21clearDebuggerRequestsEPNS_14JSGlobalObjectE called");
    return NULL;
}

void* _ZN3JSC8Debugger23recompileAllJSFunctionsEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger23recompileAllJSFunctionsEv called");
    return NULL;
}

void* _ZN3JSC8Debugger23setBreakpointsActivatedEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger23setBreakpointsActivatedEb called");
    return NULL;
}

void* _ZN3JSC8Debugger23setPauseOnNextStatementEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger23setPauseOnNextStatementEb called");
    return NULL;
}

void* _ZN3JSC8Debugger23updateCallFrameInternalEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger23updateCallFrameInternalEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger24currentDebuggerCallFrameEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger24currentDebuggerCallFrameEv called");
    return NULL;
}

void* _ZN3JSC8Debugger25setPauseOnExceptionsStateENS0_22PauseOnExceptionsStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger25setPauseOnExceptionsStateENS0_22PauseOnExceptionsStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger6attachEPNS_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger6attachEPNS_14JSGlobalObjectE called");
    return NULL;
}

void* _ZN3JSC8Debugger6detachEPNS_14JSGlobalObjectENS0_15ReasonForDetachE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger6detachEPNS_14JSGlobalObjectENS0_15ReasonForDetachE called");
    return NULL;
}

void* _ZN3JSC8Debugger9callEventEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger9callEventEPNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8Debugger9exceptionEPNS_9ExecStateENS_7JSValueEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Debugger9exceptionEPNS_9ExecStateENS_7JSValueEb called");
    return NULL;
}

void* _ZN3JSC8DebuggerC2ERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC8DebuggerC2ERNS_2VME called");
    return NULL;
}

void* _ZN3JSC8DebuggerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC8DebuggerD0Ev called");
    return NULL;
}

void* _ZN3JSC8DebuggerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC8DebuggerD1Ev called");
    return NULL;
}

void* _ZN3JSC8DebuggerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC8DebuggerD2Ev called");
    return NULL;
}

void* _ZN3JSC8JSCalleeC1ERNS_2VMEPNS_14JSGlobalObjectEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSCalleeC1ERNS_2VMEPNS_14JSGlobalObjectEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC8JSCalleeC2ERNS_2VMEPNS_14JSGlobalObjectEPNS_9StructureE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSCalleeC2ERNS_2VMEPNS_14JSGlobalObjectEPNS_9StructureE called");
    return NULL;
}

void* _ZN3JSC8JSObject10putByIndexEPNS_6JSCellEPNS_9ExecStateEjNS_7JSValueEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject10putByIndexEPNS_6JSCellEPNS_9ExecStateEjNS_7JSValueEb called");
    return NULL;
}

void* _ZN3JSC8JSObject11hasInstanceEPNS_9ExecStateENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject11hasInstanceEPNS_9ExecStateENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC8JSObject11hasInstanceEPNS_9ExecStateENS_7JSValueES3_(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject11hasInstanceEPNS_9ExecStateENS_7JSValueES3_ called");
    return NULL;
}

void* _ZN3JSC8JSObject12defaultValueEPKS0_PNS_9ExecStateENS_22PreferredPrimitiveTypeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject12defaultValueEPKS0_PNS_9ExecStateENS_22PreferredPrimitiveTypeE called");
    return NULL;
}

void* _ZN3JSC8JSObject12getPrototypeEPS0_PNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject12getPrototypeEPS0_PNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8JSObject12heapSnapshotEPNS_6JSCellERNS_19HeapSnapshotBuilderE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject12heapSnapshotEPNS_6JSCellERNS_19HeapSnapshotBuilderE called");
    return NULL;
}

void* _ZN3JSC8JSObject12isExtensibleEPS0_PNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject12isExtensibleEPS0_PNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8JSObject12setPrototypeEPS0_PNS_9ExecStateENS_7JSValueEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject12setPrototypeEPS0_PNS_9ExecStateENS_7JSValueEb called");
    return NULL;
}

void* _ZN3JSC8JSObject12toStringNameEPKS0_PNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject12toStringNameEPKS0_PNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8JSObject13estimatedSizeEPNS_6JSCellE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject13estimatedSizeEPNS_6JSCellE called");
    return NULL;
}

void* _ZN3JSC8JSObject13putInlineSlowEPNS_9ExecStateENS_12PropertyNameENS_7JSValueERNS_15PutPropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject13putInlineSlowEPNS_9ExecStateENS_12PropertyNameENS_7JSValueERNS_15PutPropertySlotE called");
    return NULL;
}

void* _ZN3JSC8JSObject13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject13visitChildrenEPNS_6JSCellERNS_11SlotVisitorE called");
    return NULL;
}

void* _ZN3JSC8JSObject14deletePropertyEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject14deletePropertyEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameE called");
    return NULL;
}

void* _ZN3JSC8JSObject16getPropertyNamesEPS0_PNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject16getPropertyNamesEPS0_PNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC8JSObject17defineOwnPropertyEPS0_PNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject17defineOwnPropertyEPS0_PNS_9ExecStateENS_12PropertyNameERKNS_18PropertyDescriptorEb called");
    return NULL;
}

void* _ZN3JSC8JSObject17preventExtensionsEPS0_PNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject17preventExtensionsEPS0_PNS_9ExecStateE called");
    return NULL;
}

void* _ZN3JSC8JSObject18setPrototypeDirectERNS_2VMENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject18setPrototypeDirectERNS_2VMENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC8JSObject19calculatedClassNameEPS0_(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject19calculatedClassNameEPS0_ called");
    return NULL;
}

void* _ZN3JSC8JSObject19convertToDictionaryERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject19convertToDictionaryERNS_2VME called");
    return NULL;
}

void* _ZN3JSC8JSObject19getEnumerableLengthEPNS_9ExecStateEPS0_(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject19getEnumerableLengthEPNS_9ExecStateEPS0_ called");
    return NULL;
}

void* _ZN3JSC8JSObject19getOwnPropertyNamesEPS0_PNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject19getOwnPropertyNamesEPS0_PNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC8JSObject19putDirectMayBeIndexEPNS_9ExecStateENS_12PropertyNameENS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject19putDirectMayBeIndexEPNS_9ExecStateENS_12PropertyNameENS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC8JSObject21deletePropertyByIndexEPNS_6JSCellEPNS_9ExecStateEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject21deletePropertyByIndexEPNS_6JSCellEPNS_9ExecStateEj called");
    return NULL;
}

void* _ZN3JSC8JSObject22ensureArrayStorageSlowERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject22ensureArrayStorageSlowERNS_2VME called");
    return NULL;
}

void* _ZN3JSC8JSObject22fillGetterPropertySlotERNS_12PropertySlotENS_7JSValueEji(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject22fillGetterPropertySlotERNS_12PropertySlotENS_7JSValueEji called");
    return NULL;
}

void* _ZN3JSC8JSObject23getGenericPropertyNamesEPS0_PNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject23getGenericPropertyNamesEPS0_PNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC8JSObject23putDirectCustomAccessorERNS_2VMENS_12PropertyNameENS_7JSValueEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject23putDirectCustomAccessorERNS_2VMENS_12PropertyNameENS_7JSValueEj called");
    return NULL;
}

void* _ZN3JSC8JSObject23putDirectNativeFunctionERNS_2VMEPNS_14JSGlobalObjectERKNS_12PropertyNameEjPFxPNS_9ExecStateEENS_9IntrinsicEPKNS_6DOMJIT9SignatureEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject23putDirectNativeFunctionERNS_2VMEPNS_14JSGlobalObjectERKNS_12PropertyNameEjPFxPNS_9ExecStateEENS_9IntrinsicEPKNS_6DOMJIT9SignatureEj called");
    return NULL;
}

void* _ZN3JSC8JSObject23putDirectNativeFunctionERNS_2VMEPNS_14JSGlobalObjectERKNS_12PropertyNameEjPFxPNS_9ExecStateEENS_9IntrinsicEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject23putDirectNativeFunctionERNS_2VMEPNS_14JSGlobalObjectERKNS_12PropertyNameEjPFxPNS_9ExecStateEENS_9IntrinsicEj called");
    return NULL;
}

void* _ZN3JSC8JSObject24getOwnPropertyDescriptorEPNS_9ExecStateENS_12PropertyNameERNS_18PropertyDescriptorE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject24getOwnPropertyDescriptorEPNS_9ExecStateENS_12PropertyNameERNS_18PropertyDescriptorE called");
    return NULL;
}

void* _ZN3JSC8JSObject24getOwnStaticPropertySlotERNS_2VMENS_12PropertyNameERNS_12PropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject24getOwnStaticPropertySlotERNS_2VMENS_12PropertyNameERNS_12PropertySlotE called");
    return NULL;
}

void* _ZN3JSC8JSObject24putDirectBuiltinFunctionERNS_2VMEPNS_14JSGlobalObjectERKNS_12PropertyNameEPNS_18FunctionExecutableEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject24putDirectBuiltinFunctionERNS_2VMEPNS_14JSGlobalObjectERKNS_12PropertyNameEPNS_18FunctionExecutableEj called");
    return NULL;
}

void* _ZN3JSC8JSObject25getOwnPropertySlotByIndexEPS0_PNS_9ExecStateEjRNS_12PropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject25getOwnPropertySlotByIndexEPS0_PNS_9ExecStateEjRNS_12PropertySlotE called");
    return NULL;
}

void* _ZN3JSC8JSObject25getStructurePropertyNamesEPS0_PNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject25getStructurePropertyNamesEPS0_PNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC8JSObject26setIndexQuicklyToUndecidedERNS_2VMEjNS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject26setIndexQuicklyToUndecidedERNS_2VMEjNS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC8JSObject26setPrototypeWithCycleCheckERNS_2VMEPNS_9ExecStateENS_7JSValueEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject26setPrototypeWithCycleCheckERNS_2VMEPNS_9ExecStateENS_7JSValueEb called");
    return NULL;
}

void* _ZN3JSC8JSObject27getOwnNonIndexPropertyNamesEPS0_PNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject27getOwnNonIndexPropertyNamesEPS0_PNS_9ExecStateERNS_17PropertyNameArrayENS_15EnumerationModeE called");
    return NULL;
}

void* _ZN3JSC8JSObject28allocateMoreOutOfLineStorageERNS_2VMEmm(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject28allocateMoreOutOfLineStorageERNS_2VMEmm called");
    return NULL;
}

void* _ZN3JSC8JSObject30putDirectNativeIntrinsicGetterERNS_2VMEPNS_14JSGlobalObjectENS_10IdentifierEPFxPNS_9ExecStateEENS_9IntrinsicEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject30putDirectNativeIntrinsicGetterERNS_2VMEPNS_14JSGlobalObjectENS_10IdentifierEPFxPNS_9ExecStateEENS_9IntrinsicEj called");
    return NULL;
}

void* _ZN3JSC8JSObject38putDirectIndexSlowOrBeyondVectorLengthEPNS_9ExecStateEjNS_7JSValueEjNS_18PutDirectIndexModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject38putDirectIndexSlowOrBeyondVectorLengthEPNS_9ExecStateEjNS_7JSValueEjNS_18PutDirectIndexModeE called");
    return NULL;
}

void* _ZN3JSC8JSObject3putEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameENS_7JSValueERNS_15PutPropertySlotE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject3putEPNS_6JSCellEPNS_9ExecStateENS_12PropertyNameENS_7JSValueERNS_15PutPropertySlotE called");
    return NULL;
}

void* _ZN3JSC8JSObject40putDirectNativeFunctionWithoutTransitionERNS_2VMEPNS_14JSGlobalObjectERKNS_12PropertyNameEjPFxPNS_9ExecStateEENS_9IntrinsicEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject40putDirectNativeFunctionWithoutTransitionERNS_2VMEPNS_14JSGlobalObjectERKNS_12PropertyNameEjPFxPNS_9ExecStateEENS_9IntrinsicEj called");
    return NULL;
}

void* _ZN3JSC8JSObject48convertDoubleToContiguousWhilePerformingSetIndexERNS_2VMEjNS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject48convertDoubleToContiguousWhilePerformingSetIndexERNS_2VMEjNS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC8JSObject4sealERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject4sealERNS_2VME called");
    return NULL;
}

void* _ZN3JSC8JSObject55convertInt32ToDoubleOrContiguousWhilePerformingSetIndexERNS_2VMEjNS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject55convertInt32ToDoubleOrContiguousWhilePerformingSetIndexERNS_2VMEjNS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC8JSObject6freezeERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject6freezeERNS_2VME called");
    return NULL;
}

void* _ZN3JSC8JSObject6toThisEPNS_6JSCellEPNS_9ExecStateENS_8ECMAModeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject6toThisEPNS_6JSCellEPNS_9ExecStateENS_8ECMAModeE called");
    return NULL;
}

void* _ZN3JSC8JSObject9classNameEPKS0_(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject9classNameEPKS0_ called");
    return NULL;
}

void* _ZN3JSC8JSObject9getMethodEPNS_9ExecStateERNS_8CallDataERNS_8CallTypeERKNS_10IdentifierERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8JSObject9getMethodEPNS_9ExecStateERNS_8CallDataERNS_8CallTypeERKNS_10IdentifierERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC8Profiler8Database8logEventEPNS_9CodeBlockEPKcRKN3WTF7CStringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Profiler8Database8logEventEPNS_9CodeBlockEPKcRKN3WTF7CStringE called");
    return NULL;
}

void* _ZN3JSC8Profiler8DatabaseC1ERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Profiler8DatabaseC1ERNS_2VME called");
    return NULL;
}

void* _ZN3JSC8Profiler8DatabaseC2ERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Profiler8DatabaseC2ERNS_2VME called");
    return NULL;
}

void* _ZN3JSC8Profiler8DatabaseD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Profiler8DatabaseD1Ev called");
    return NULL;
}

void* _ZN3JSC8Profiler8DatabaseD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Profiler8DatabaseD2Ev called");
    return NULL;
}

void* _ZN3JSC8Subspace11tryAllocateEPNS_17GCDeferralContextEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Subspace11tryAllocateEPNS_17GCDeferralContextEm called");
    return NULL;
}

void* _ZN3JSC8Subspace11tryAllocateEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Subspace11tryAllocateEm called");
    return NULL;
}

void* _ZN3JSC8Subspace8allocateEPNS_17GCDeferralContextEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Subspace8allocateEPNS_17GCDeferralContextEm called");
    return NULL;
}

void* _ZN3JSC8Subspace8allocateEm(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Subspace8allocateEm called");
    return NULL;
}

void* _ZN3JSC8SubspaceC1EN3WTF7CStringERNS_4HeapENS_19AllocatorAttributesE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8SubspaceC1EN3WTF7CStringERNS_4HeapENS_19AllocatorAttributesE called");
    return NULL;
}

void* _ZN3JSC8SubspaceC2EN3WTF7CStringERNS_4HeapENS_19AllocatorAttributesE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8SubspaceC2EN3WTF7CStringERNS_4HeapENS_19AllocatorAttributesE called");
    return NULL;
}

void* _ZN3JSC8SubspaceD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC8SubspaceD0Ev called");
    return NULL;
}

void* _ZN3JSC8SubspaceD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC8SubspaceD1Ev called");
    return NULL;
}

void* _ZN3JSC8SubspaceD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC8SubspaceD2Ev called");
    return NULL;
}

void* _ZN3JSC8Watchdog13terminateSoonEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC8Watchdog13terminateSoonEv called");
    return NULL;
}

void* _ZN3JSC8evaluateEPNS_9ExecStateERKNS_10SourceCodeENS_7JSValueERN3WTF8NakedPtrINS_9ExceptionEEE(void)
{
    if (verbose) puts("STUB: _ZN3JSC8evaluateEPNS_9ExecStateERKNS_10SourceCodeENS_7JSValueERN3WTF8NakedPtrINS_9ExceptionEEE called");
    return NULL;
}

void* _ZN3JSC9CodeBlock19baselineAlternativeEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC9CodeBlock19baselineAlternativeEv called");
    return NULL;
}

void* _ZN3JSC9CodeBlockD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC9CodeBlockD1Ev called");
    return NULL;
}

void* _ZN3JSC9CodeBlockD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC9CodeBlockD2Ev called");
    return NULL;
}

void* _ZN3JSC9Exception6createERNS_2VMENS_7JSValueENS0_18StackCaptureActionE(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Exception6createERNS_2VMENS_7JSValueENS0_18StackCaptureActionE called");
    return NULL;
}

void* _ZN3JSC9ExecState10codeOriginEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC9ExecState10codeOriginEv called");
    return NULL;
}

void* _ZN3JSC9ExecState11callerFrameERPNS_12VMEntryFrameE(void)
{
    if (verbose) puts("STUB: _ZN3JSC9ExecState11callerFrameERPNS_12VMEntryFrameE called");
    return NULL;
}

void* _ZN3JSC9ExecState13describeFrameEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC9ExecState13describeFrameEv called");
    return NULL;
}

void* _ZN3JSC9ExecState19vmEntryGlobalObjectEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC9ExecState19vmEntryGlobalObjectEv called");
    return NULL;
}

void* _ZN3JSC9HandleSet12writeBarrierEPNS_7JSValueERKS1_(void)
{
    if (verbose) puts("STUB: _ZN3JSC9HandleSet12writeBarrierEPNS_7JSValueERKS1_ called");
    return NULL;
}

void* _ZN3JSC9HandleSet4growEv(void)
{
    if (verbose) puts("STUB: _ZN3JSC9HandleSet4growEv called");
    return NULL;
}

void* _ZN3JSC9HeapTimer10setRunLoopEP11__CFRunLoop(void)
{
    if (verbose) puts("STUB: _ZN3JSC9HeapTimer10setRunLoopEP11__CFRunLoop called");
    return NULL;
}

void* _ZN3JSC9HeapTimerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC9HeapTimerD0Ev called");
    return NULL;
}

void* _ZN3JSC9HeapTimerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC9HeapTimerD1Ev called");
    return NULL;
}

void* _ZN3JSC9HeapTimerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3JSC9HeapTimerD2Ev called");
    return NULL;
}

void* _ZN3JSC9JSONParseEPNS_9ExecStateERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC9JSONParseEPNS_9ExecStateERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3JSC9Structure14sealTransitionERNS_2VMEPS0_(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure14sealTransitionERNS_2VMEPS0_ called");
    return NULL;
}

void* _ZN3JSC9Structure16allocateRareDataERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure16allocateRareDataERNS_2VME called");
    return NULL;
}

void* _ZN3JSC9Structure16freezeTransitionERNS_2VMEPS0_(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure16freezeTransitionERNS_2VMEPS0_ called");
    return NULL;
}

void* _ZN3JSC9Structure18willStoreValueSlowERNS_2VMENS_12PropertyNameENS_7JSValueEbNS_17InferredTypeTable17StoredPropertyAgeE(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure18willStoreValueSlowERNS_2VMENS_12PropertyNameENS_7JSValueEbNS_17InferredTypeTable17StoredPropertyAgeE called");
    return NULL;
}

void* _ZN3JSC9Structure21addPropertyTransitionERNS_2VMEPS0_NS_12PropertyNameEjRi(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure21addPropertyTransitionERNS_2VMEPS0_NS_12PropertyNameEjRi called");
    return NULL;
}

void* _ZN3JSC9Structure21nonPropertyTransitionERNS_2VMEPS0_NS_21NonPropertyTransitionE(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure21nonPropertyTransitionERNS_2VMEPS0_NS_21NonPropertyTransitionE called");
    return NULL;
}

void* _ZN3JSC9Structure24addNewPropertyTransitionERNS_2VMEPS0_NS_12PropertyNameEjRiNS_15PutPropertySlot7ContextEPNS_41DeferredStructureTransitionWatchpointFireE(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure24addNewPropertyTransitionERNS_2VMEPS0_NS_12PropertyNameEjRiNS_15PutPropertySlot7ContextEPNS_41DeferredStructureTransitionWatchpointFireE called");
    return NULL;
}

void* _ZN3JSC9Structure24materializePropertyTableERNS_2VMEb(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure24materializePropertyTableERNS_2VMEb called");
    return NULL;
}

void* _ZN3JSC9Structure25attributeChangeTransitionERNS_2VMEPS0_NS_12PropertyNameEj(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure25attributeChangeTransitionERNS_2VMEPS0_NS_12PropertyNameEj called");
    return NULL;
}

void* _ZN3JSC9Structure25changePrototypeTransitionERNS_2VMEPS0_NS_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure25changePrototypeTransitionERNS_2VMEPS0_NS_7JSValueE called");
    return NULL;
}

void* _ZN3JSC9Structure26flattenDictionaryStructureERNS_2VMEPNS_8JSObjectE(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure26flattenDictionaryStructureERNS_2VMEPNS_8JSObjectE called");
    return NULL;
}

void* _ZN3JSC9Structure31toCacheableDictionaryTransitionERNS_2VMEPS0_PNS_41DeferredStructureTransitionWatchpointFireE(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure31toCacheableDictionaryTransitionERNS_2VMEPS0_PNS_41DeferredStructureTransitionWatchpointFireE called");
    return NULL;
}

void* _ZN3JSC9Structure33prototypeChainMayInterceptStoreToERNS_2VMENS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure33prototypeChainMayInterceptStoreToERNS_2VMENS_12PropertyNameE called");
    return NULL;
}

void* _ZN3JSC9Structure3pinERKN3WTF14AbstractLockerERNS_2VMEPNS_13PropertyTableE(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure3pinERKN3WTF14AbstractLockerERNS_2VMEPNS_13PropertyTableE called");
    return NULL;
}

void* _ZN3JSC9Structure40addPropertyTransitionToExistingStructureEPS0_NS_12PropertyNameEjRi(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure40addPropertyTransitionToExistingStructureEPS0_NS_12PropertyNameEjRi called");
    return NULL;
}

void* _ZN3JSC9Structure8isFrozenERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure8isFrozenERNS_2VME called");
    return NULL;
}

void* _ZN3JSC9Structure8isSealedERNS_2VME(void)
{
    if (verbose) puts("STUB: _ZN3JSC9Structure8isSealedERNS_2VME called");
    return NULL;
}

void* _ZN3JSC9StructureC1ERNS_2VMEPNS_14JSGlobalObjectENS_7JSValueERKNS_8TypeInfoEPKNS_9ClassInfoEhj(void)
{
    if (verbose) puts("STUB: _ZN3JSC9StructureC1ERNS_2VMEPNS_14JSGlobalObjectENS_7JSValueERKNS_8TypeInfoEPKNS_9ClassInfoEhj called");
    return NULL;
}

void* _ZN3JSC9StructureC2ERNS_2VMEPNS_14JSGlobalObjectENS_7JSValueERKNS_8TypeInfoEPKNS_9ClassInfoEhj(void)
{
    if (verbose) puts("STUB: _ZN3JSC9StructureC2ERNS_2VMEPNS_14JSGlobalObjectENS_7JSValueERKNS_8TypeInfoEPKNS_9ClassInfoEhj called");
    return NULL;
}

void* _ZN3JSC9constructEPNS_9ExecStateENS_7JSValueENS_13ConstructTypeERKNS_13ConstructDataERKNS_7ArgListES2_(void)
{
    if (verbose) puts("STUB: _ZN3JSC9constructEPNS_9ExecStateENS_7JSValueENS_13ConstructTypeERKNS_13ConstructDataERKNS_7ArgListES2_ called");
    return NULL;
}

void* _ZN3JSC9parseDateERNS_2VMERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN3JSC9parseDateERNS_2VMERKN3WTF6StringE called");
    return NULL;
}

void* _ZN3WTF10ParkingLot11forEachImplERKNS_12ScopedLambdaIFvjPKvEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF10ParkingLot11forEachImplERKNS_12ScopedLambdaIFvjPKvEEE called");
    return NULL;
}

void* _ZN3WTF10ParkingLot11unparkCountEPKvj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10ParkingLot11unparkCountEPKvj called");
    return NULL;
}

void* _ZN3WTF10ParkingLot13unparkOneImplEPKvRKNS_12ScopedLambdaIFlNS0_12UnparkResultEEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF10ParkingLot13unparkOneImplEPKvRKNS_12ScopedLambdaIFlNS0_12UnparkResultEEEE called");
    return NULL;
}

void* _ZN3WTF10ParkingLot21parkConditionallyImplEPKvRKNS_12ScopedLambdaIFbvEEERKNS3_IFvvEEERKNS_24TimeWithDynamicClockTypeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF10ParkingLot21parkConditionallyImplEPKvRKNS_12ScopedLambdaIFbvEEERKNS3_IFvvEEERKNS_24TimeWithDynamicClockTypeE called");
    return NULL;
}

void* _ZN3WTF10ParkingLot9unparkAllEPKv(void)
{
    if (verbose) puts("STUB: _ZN3WTF10ParkingLot9unparkAllEPKv called");
    return NULL;
}

void* _ZN3WTF10ParkingLot9unparkOneEPKv(void)
{
    if (verbose) puts("STUB: _ZN3WTF10ParkingLot9unparkOneEPKv called");
    return NULL;
}

void* _ZN3WTF10StringImpl11reverseFindEPS0_j(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl11reverseFindEPS0_j called");
    return NULL;
}

void* _ZN3WTF10StringImpl11reverseFindEtj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl11reverseFindEtj called");
    return NULL;
}

void* _ZN3WTF10StringImpl16findIgnoringCaseEPS0_j(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl16findIgnoringCaseEPS0_j called");
    return NULL;
}

void* _ZN3WTF10StringImpl17createFromLiteralEPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl17createFromLiteralEPKc called");
    return NULL;
}

void* _ZN3WTF10StringImpl17createFromLiteralEPKcj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl17createFromLiteralEPKcj called");
    return NULL;
}

void* _ZN3WTF10StringImpl17utf8ForCharactersEPKhj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl17utf8ForCharactersEPKhj called");
    return NULL;
}

void* _ZN3WTF10StringImpl17utf8ForCharactersEPKtjNS_14ConversionModeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl17utf8ForCharactersEPKtjNS_14ConversionModeE called");
    return NULL;
}

void* _ZN3WTF10StringImpl18simplifyWhiteSpaceEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl18simplifyWhiteSpaceEv called");
    return NULL;
}

void* _ZN3WTF10StringImpl19characterStartingAtEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl19characterStartingAtEj called");
    return NULL;
}

void* _ZN3WTF10StringImpl19createUninitializedEjRPh(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl19createUninitializedEjRPh called");
    return NULL;
}

void* _ZN3WTF10StringImpl19createUninitializedEjRPt(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl19createUninitializedEjRPt called");
    return NULL;
}

void* _ZN3WTF10StringImpl20create8BitIfPossibleEPKt(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl20create8BitIfPossibleEPKt called");
    return NULL;
}

void* _ZN3WTF10StringImpl20create8BitIfPossibleEPKtj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl20create8BitIfPossibleEPKtj called");
    return NULL;
}

void* _ZN3WTF10StringImpl20createWithoutCopyingEPKhj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl20createWithoutCopyingEPKhj called");
    return NULL;
}

void* _ZN3WTF10StringImpl20createWithoutCopyingEPKtj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl20createWithoutCopyingEPKtj called");
    return NULL;
}

void* _ZN3WTF10StringImpl22containsOnlyWhitespaceEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl22containsOnlyWhitespaceEv called");
    return NULL;
}

void* _ZN3WTF10StringImpl23convertToASCIILowercaseEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl23convertToASCIILowercaseEv called");
    return NULL;
}

void* _ZN3WTF10StringImpl23convertToASCIIUppercaseEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl23convertToASCIIUppercaseEv called");
    return NULL;
}

void* _ZN3WTF10StringImpl23defaultWritingDirectionEPb(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl23defaultWritingDirectionEPb called");
    return NULL;
}

void* _ZN3WTF10StringImpl23reverseFindIgnoringCaseEPS0_j(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl23reverseFindIgnoringCaseEPS0_j called");
    return NULL;
}

void* _ZN3WTF10StringImpl28convertToLowercaseWithLocaleERKNS_12AtomicStringE(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl28convertToLowercaseWithLocaleERKNS_12AtomicStringE called");
    return NULL;
}

void* _ZN3WTF10StringImpl28convertToUppercaseWithLocaleERKNS_12AtomicStringE(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl28convertToUppercaseWithLocaleERKNS_12AtomicStringE called");
    return NULL;
}

void* _ZN3WTF10StringImpl31convertToLowercaseWithoutLocaleEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl31convertToLowercaseWithoutLocaleEv called");
    return NULL;
}

void* _ZN3WTF10StringImpl31convertToUppercaseWithoutLocaleEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl31convertToUppercaseWithoutLocaleEv called");
    return NULL;
}

void* _ZN3WTF10StringImpl4findEPFbtEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl4findEPFbtEj called");
    return NULL;
}

void* _ZN3WTF10StringImpl4findEPS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl4findEPS0_ called");
    return NULL;
}

void* _ZN3WTF10StringImpl4findEPS0_j(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl4findEPS0_j called");
    return NULL;
}

void* _ZN3WTF10StringImpl57convertToLowercaseWithoutLocaleStartingAtFailingIndex8BitEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl57convertToLowercaseWithoutLocaleStartingAtFailingIndex8BitEj called");
    return NULL;
}

void* _ZN3WTF10StringImpl5adoptEONS_12StringBufferIhEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl5adoptEONS_12StringBufferIhEE called");
    return NULL;
}

void* _ZN3WTF10StringImpl5adoptEONS_12StringBufferItEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl5adoptEONS_12StringBufferItEE called");
    return NULL;
}

void* _ZN3WTF10StringImpl5toIntEPb(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl5toIntEPb called");
    return NULL;
}

void* _ZN3WTF10StringImpl6createEPKh(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl6createEPKh called");
    return NULL;
}

void* _ZN3WTF10StringImpl6createEPKhj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl6createEPKhj called");
    return NULL;
}

void* _ZN3WTF10StringImpl6createEPKtj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl6createEPKtj called");
    return NULL;
}

void* _ZN3WTF10StringImpl7destroyEPS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl7destroyEPS0_ called");
    return NULL;
}

void* _ZN3WTF10StringImpl7replaceEPS0_S1_(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl7replaceEPS0_S1_ called");
    return NULL;
}

void* _ZN3WTF10StringImpl7replaceEjjPS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl7replaceEjjPS0_ called");
    return NULL;
}

void* _ZN3WTF10StringImpl7replaceEtPKhj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl7replaceEtPKhj called");
    return NULL;
}

void* _ZN3WTF10StringImpl7replaceEtPS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl7replaceEtPS0_ called");
    return NULL;
}

void* _ZN3WTF10StringImpl7replaceEtt(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl7replaceEtt called");
    return NULL;
}

void* _ZN3WTF10StringImpl8endsWithEPS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl8endsWithEPS0_ called");
    return NULL;
}

void* _ZN3WTF10StringImpl8endsWithEPS0_b(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl8endsWithEPS0_b called");
    return NULL;
}

void* _ZN3WTF10StringImpl8endsWithERS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl8endsWithERS0_ called");
    return NULL;
}

void* _ZN3WTF10StringImpl8utf8ImplEPKtjRPcmNS_14ConversionModeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl8utf8ImplEPKtjRPcmNS_14ConversionModeE called");
    return NULL;
}

void* _ZN3WTF10StringImpl9substringEjj(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImpl9substringEjj called");
    return NULL;
}

void* _ZN3WTF10StringImplcvP8NSStringEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringImplcvP8NSStringEv called");
    return NULL;
}

void* _ZN3WTF10StringView16GraphemeClusters8IteratorC1EOS2_(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringView16GraphemeClusters8IteratorC1EOS2_ called");
    return NULL;
}

void* _ZN3WTF10StringView16GraphemeClusters8IteratorC1ERKS0_j(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringView16GraphemeClusters8IteratorC1ERKS0_j called");
    return NULL;
}

void* _ZN3WTF10StringView16GraphemeClusters8IteratorC2EOS2_(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringView16GraphemeClusters8IteratorC2EOS2_ called");
    return NULL;
}

void* _ZN3WTF10StringView16GraphemeClusters8IteratorC2ERKS0_j(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringView16GraphemeClusters8IteratorC2ERKS0_j called");
    return NULL;
}

void* _ZN3WTF10StringView16GraphemeClusters8IteratorD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringView16GraphemeClusters8IteratorD1Ev called");
    return NULL;
}

void* _ZN3WTF10StringView16GraphemeClusters8IteratorD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringView16GraphemeClusters8IteratorD2Ev called");
    return NULL;
}

void* _ZN3WTF10StringView16GraphemeClusters8IteratorppEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringView16GraphemeClusters8IteratorppEv called");
    return NULL;
}

void* _ZN3WTF10StringView5splitEt(void)
{
    if (verbose) puts("STUB: _ZN3WTF10StringView5splitEt called");
    return NULL;
}

void* _ZN3WTF10SymbolImpl16createNullSymbolEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF10SymbolImpl16createNullSymbolEv called");
    return NULL;
}

void* _ZN3WTF10SymbolImpl17nextHashForSymbolEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF10SymbolImpl17nextHashForSymbolEv called");
    return NULL;
}

void* _ZN3WTF10SymbolImpl6createERNS_10StringImplE(void)
{
    if (verbose) puts("STUB: _ZN3WTF10SymbolImpl6createERNS_10StringImplE called");
    return NULL;
}

void* _ZN3WTF10fastCallocEmm(void)
{
    if (verbose) puts("STUB: _ZN3WTF10fastCallocEmm called");
    return NULL;
}

void* _ZN3WTF10fastMallocEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF10fastMallocEm called");
    return NULL;
}

void* _ZN3WTF10fastStrDupEPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF10fastStrDupEPKc called");
    return NULL;
}

void* _ZN3WTF10hasElapsedERKNS_24TimeWithDynamicClockTypeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF10hasElapsedERKNS_24TimeWithDynamicClockTypeE called");
    return NULL;
}

void* _ZN3WTF10isLeapYearEi(void)
{
    if (verbose) puts("STUB: _ZN3WTF10isLeapYearEi called");
    return NULL;
}

void* _ZN3WTF11CStringHash5equalERKNS_7CStringES3_(void)
{
    if (verbose) puts("STUB: _ZN3WTF11CStringHash5equalERKNS_7CStringES3_ called");
    return NULL;
}

void* _ZN3WTF11OSAllocator16reserveAndCommitEmNS0_5UsageEbbb(void)
{
    if (verbose) puts("STUB: _ZN3WTF11OSAllocator16reserveAndCommitEmNS0_5UsageEbbb called");
    return NULL;
}

void* _ZN3WTF11OSAllocator18releaseDecommittedEPvm(void)
{
    if (verbose) puts("STUB: _ZN3WTF11OSAllocator18releaseDecommittedEPvm called");
    return NULL;
}

void* _ZN3WTF11OSAllocator18reserveUncommittedEmNS0_5UsageEbbb(void)
{
    if (verbose) puts("STUB: _ZN3WTF11OSAllocator18reserveUncommittedEmNS0_5UsageEbbb called");
    return NULL;
}

void* _ZN3WTF11OSAllocator23hintMemoryNotNeededSoonEPvm(void)
{
    if (verbose) puts("STUB: _ZN3WTF11OSAllocator23hintMemoryNotNeededSoonEPvm called");
    return NULL;
}

void* _ZN3WTF11OSAllocator6commitEPvmbb(void)
{
    if (verbose) puts("STUB: _ZN3WTF11OSAllocator6commitEPvmbb called");
    return NULL;
}

void* _ZN3WTF11OSAllocator8decommitEPvm(void)
{
    if (verbose) puts("STUB: _ZN3WTF11OSAllocator8decommitEPvm called");
    return NULL;
}

void* _ZN3WTF11PrintStream20printfVariableFormatEPKcz(void)
{
    if (verbose) puts("STUB: _ZN3WTF11PrintStream20printfVariableFormatEPKcz called");
    return NULL;
}

void* _ZN3WTF11PrintStream6printfEPKcz(void)
{
    if (verbose) puts("STUB: _ZN3WTF11PrintStream6printfEPKcz called");
    return NULL;
}

void* _ZN3WTF11StackBounds10initializeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF11StackBounds10initializeEv called");
    return NULL;
}

void* _ZN3WTF11currentTimeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF11currentTimeEv called");
    return NULL;
}

void* _ZN3WTF11dtoaRoundDPEPcdiRbRiRj(void)
{
    if (verbose) puts("STUB: _ZN3WTF11dtoaRoundDPEPcdiRbRiRj called");
    return NULL;
}

void* _ZN3WTF11dtoaRoundSFEPcdiRbRiRj(void)
{
    if (verbose) puts("STUB: _ZN3WTF11dtoaRoundSFEPcdiRbRiRj called");
    return NULL;
}

void* _ZN3WTF11emptyStringEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF11emptyStringEv called");
    return NULL;
}

void* _ZN3WTF11fastReallocEPvm(void)
{
    if (verbose) puts("STUB: _ZN3WTF11fastReallocEPvm called");
    return NULL;
}

void* _ZN3WTF11isCJKLocaleERKNS_12AtomicStringE(void)
{
    if (verbose) puts("STUB: _ZN3WTF11isCJKLocaleERKNS_12AtomicStringE called");
    return NULL;
}

void* _ZN3WTF11msToMinutesEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF11msToMinutesEd called");
    return NULL;
}

void* _ZN3WTF12AtomicString16fromUTF8InternalEPKcS2_(void)
{
    if (verbose) puts("STUB: _ZN3WTF12AtomicString16fromUTF8InternalEPKcS2_ called");
    return NULL;
}

void* _ZN3WTF12AtomicString4initEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF12AtomicString4initEv called");
    return NULL;
}

void* _ZN3WTF12AtomicString6numberEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF12AtomicString6numberEd called");
    return NULL;
}

void* _ZN3WTF12AtomicString6numberEi(void)
{
    if (verbose) puts("STUB: _ZN3WTF12AtomicString6numberEi called");
    return NULL;
}

void* _ZN3WTF12AtomicString6numberEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF12AtomicString6numberEj called");
    return NULL;
}

void* _ZN3WTF12AtomicString6numberEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF12AtomicString6numberEm called");
    return NULL;
}

void* _ZN3WTF12AtomicString6numberEy(void)
{
    if (verbose) puts("STUB: _ZN3WTF12AtomicString6numberEy called");
    return NULL;
}

void* _ZN3WTF12SchedulePairC1EP9NSRunLoopPK10__CFString(void)
{
    if (verbose) puts("STUB: _ZN3WTF12SchedulePairC1EP9NSRunLoopPK10__CFString called");
    return NULL;
}

void* _ZN3WTF12SchedulePairC2EP9NSRunLoopPK10__CFString(void)
{
    if (verbose) puts("STUB: _ZN3WTF12SchedulePairC2EP9NSRunLoopPK10__CFString called");
    return NULL;
}

void* _ZN3WTF12WordLockBase10unlockSlowEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF12WordLockBase10unlockSlowEv called");
    return NULL;
}

void* _ZN3WTF12WordLockBase8lockSlowEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF12WordLockBase8lockSlowEv called");
    return NULL;
}

void* _ZN3WTF12base64DecodeEPKcjNS_33SignedOrUnsignedCharVectorAdapterEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF12base64DecodeEPKcjNS_33SignedOrUnsignedCharVectorAdapterEj called");
    return NULL;
}

void* _ZN3WTF12base64DecodeERKNS_6StringENS_33SignedOrUnsignedCharVectorAdapterEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF12base64DecodeERKNS_6StringENS_33SignedOrUnsignedCharVectorAdapterEj called");
    return NULL;
}

void* _ZN3WTF12base64DecodeERKNS_6VectorIcLm0ENS_15CrashOnOverflowELm16EEENS_33SignedOrUnsignedCharVectorAdapterEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF12base64DecodeERKNS_6VectorIcLm0ENS_15CrashOnOverflowELm16EEENS_33SignedOrUnsignedCharVectorAdapterEj called");
    return NULL;
}

void* _ZN3WTF12base64EncodeEPKvjNS_18Base64EncodePolicyE(void)
{
    if (verbose) puts("STUB: _ZN3WTF12base64EncodeEPKvjNS_18Base64EncodePolicyE called");
    return NULL;
}

void* _ZN3WTF12base64EncodeEPKvjRNS_6VectorIcLm0ENS_15CrashOnOverflowELm16EEENS_18Base64EncodePolicyE(void)
{
    if (verbose) puts("STUB: _ZN3WTF12base64EncodeEPKvjRNS_6VectorIcLm0ENS_15CrashOnOverflowELm16EEENS_18Base64EncodePolicyE called");
    return NULL;
}

void* _ZN3WTF12createThreadEPFvPvES0_PKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF12createThreadEPFvPvES0_PKc called");
    return NULL;
}

void* _ZN3WTF12createThreadEPKcNSt3__18functionIFvvEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF12createThreadEPKcNSt3__18functionIFvvEEE called");
    return NULL;
}

void* _ZN3WTF12detachThreadEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF12detachThreadEj called");
    return NULL;
}

void* _ZN3WTF12isMainThreadEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF12isMainThreadEv called");
    return NULL;
}

void* _ZN3WTF12randomNumberEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF12randomNumberEv called");
    return NULL;
}

void* _ZN3WTF13FastBitVector10clearRangeEmm(void)
{
    if (verbose) puts("STUB: _ZN3WTF13FastBitVector10clearRangeEmm called");
    return NULL;
}

void* _ZN3WTF13MetaAllocator17addFreshFreeSpaceEPvm(void)
{
    if (verbose) puts("STUB: _ZN3WTF13MetaAllocator17addFreshFreeSpaceEPvm called");
    return NULL;
}

void* _ZN3WTF13MetaAllocator17currentStatisticsEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF13MetaAllocator17currentStatisticsEv called");
    return NULL;
}

void* _ZN3WTF13MetaAllocator17freeFreeSpaceNodeEPNS0_13FreeSpaceNodeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13MetaAllocator17freeFreeSpaceNodeEPNS0_13FreeSpaceNodeE called");
    return NULL;
}

void* _ZN3WTF13MetaAllocator18debugFreeSpaceSizeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF13MetaAllocator18debugFreeSpaceSizeEv called");
    return NULL;
}

void* _ZN3WTF13MetaAllocator19isInAllocatedMemoryERKNS_6LockerINS_8LockBaseEEEPv(void)
{
    if (verbose) puts("STUB: _ZN3WTF13MetaAllocator19isInAllocatedMemoryERKNS_6LockerINS_8LockBaseEEEPv called");
    return NULL;
}

void* _ZN3WTF13MetaAllocator8allocateEmPv(void)
{
    if (verbose) puts("STUB: _ZN3WTF13MetaAllocator8allocateEmPv called");
    return NULL;
}

void* _ZN3WTF13MetaAllocatorC2Emm(void)
{
    if (verbose) puts("STUB: _ZN3WTF13MetaAllocatorC2Emm called");
    return NULL;
}

void* _ZN3WTF13MetaAllocatorD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF13MetaAllocatorD0Ev called");
    return NULL;
}

void* _ZN3WTF13MetaAllocatorD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF13MetaAllocatorD1Ev called");
    return NULL;
}

void* _ZN3WTF13MetaAllocatorD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF13MetaAllocatorD2Ev called");
    return NULL;
}

void* _ZN3WTF13MonotonicTime3nowEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF13MonotonicTime3nowEv called");
    return NULL;
}

void* _ZN3WTF13StringBuilder11shrinkToFitEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder11shrinkToFitEv called");
    return NULL;
}

void* _ZN3WTF13StringBuilder12appendNumberEdjNS_29TrailingZerosTruncatingPolicyE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder12appendNumberEdjNS_29TrailingZerosTruncatingPolicyE called");
    return NULL;
}

void* _ZN3WTF13StringBuilder12appendNumberEi(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder12appendNumberEi called");
    return NULL;
}

void* _ZN3WTF13StringBuilder12appendNumberEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder12appendNumberEj called");
    return NULL;
}

void* _ZN3WTF13StringBuilder12appendNumberEl(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder12appendNumberEl called");
    return NULL;
}

void* _ZN3WTF13StringBuilder12appendNumberEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder12appendNumberEm called");
    return NULL;
}

void* _ZN3WTF13StringBuilder12appendNumberEx(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder12appendNumberEx called");
    return NULL;
}

void* _ZN3WTF13StringBuilder12appendNumberEy(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder12appendNumberEy called");
    return NULL;
}

void* _ZN3WTF13StringBuilder15reserveCapacityEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder15reserveCapacityEj called");
    return NULL;
}

void* _ZN3WTF13StringBuilder22appendECMAScriptNumberEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder22appendECMAScriptNumberEd called");
    return NULL;
}

void* _ZN3WTF13StringBuilder22appendFixedWidthNumberEdj(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder22appendFixedWidthNumberEdj called");
    return NULL;
}

void* _ZN3WTF13StringBuilder22appendQuotedJSONStringERKNS_6StringE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder22appendQuotedJSONStringERKNS_6StringE called");
    return NULL;
}

void* _ZN3WTF13StringBuilder6appendEPK10__CFString(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder6appendEPK10__CFString called");
    return NULL;
}

void* _ZN3WTF13StringBuilder6appendEPKhj(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder6appendEPKhj called");
    return NULL;
}

void* _ZN3WTF13StringBuilder6appendEPKtj(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder6appendEPKtj called");
    return NULL;
}

void* _ZN3WTF13StringBuilder6resizeEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF13StringBuilder6resizeEj called");
    return NULL;
}

void* _ZN3WTF13WTFThreadData37createAndRegisterForGetspecificDirectEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF13WTFThreadData37createAndRegisterForGetspecificDirectEv called");
    return NULL;
}

void* _ZN3WTF13WTFThreadDataC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF13WTFThreadDataC1Ev called");
    return NULL;
}

void* _ZN3WTF13WTFThreadDataC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF13WTFThreadDataC2Ev called");
    return NULL;
}

void* _ZN3WTF13WTFThreadDataD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF13WTFThreadDataD1Ev called");
    return NULL;
}

void* _ZN3WTF13WTFThreadDataD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF13WTFThreadDataD2Ev called");
    return NULL;
}

void* _ZN3WTF13currentThreadEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF13currentThreadEv called");
    return NULL;
}

void* _ZN3WTF13dumpCharacterERNS_11PrintStreamEc(void)
{
    if (verbose) puts("STUB: _ZN3WTF13dumpCharacterERNS_11PrintStreamEc called");
    return NULL;
}

void* _ZN3WTF13mayBeGCThreadEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF13mayBeGCThreadEv called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC14TypedArrayModeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC14TypedArrayModeE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B33Air3Arg10SignednessE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B33Air3Arg10SignednessE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B33Air3Arg4KindE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B33Air3Arg4KindE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B33Air3Arg4RoleE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B33Air3Arg4RoleE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B33Air3Arg4TypeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B33Air3Arg4TypeE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B33Air3Arg5WidthE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B33Air3Arg5WidthE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B33Air6OpcodeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B33Air6OpcodeE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B36OpcodeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEN3JSC2B36OpcodeE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamENS_10RawPointerE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamENS_10RawPointerE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamENS_9ClockTypeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamENS_9ClockTypeE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEPKNS_10StringImplE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEPKNS_10StringImplE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEPKc called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamERKNS_10StringViewE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamERKNS_10StringViewE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamERKNS_6StringE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamERKNS_6StringE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamERKNS_7CStringE(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamERKNS_7CStringE called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEa(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEa called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEb(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEb called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEd called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEf(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEf called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEh(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEh called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEi(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEi called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEj called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEl(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEl called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEm called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEs(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEs called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEt(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEt called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEx(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEx called");
    return NULL;
}

void* _ZN3WTF13printInternalERNS_11PrintStreamEy(void)
{
    if (verbose) puts("STUB: _ZN3WTF13printInternalERNS_11PrintStreamEy called");
    return NULL;
}

void* _ZN3WTF13tryFastCallocEmm(void)
{
    if (verbose) puts("STUB: _ZN3WTF13tryFastCallocEmm called");
    return NULL;
}

void* _ZN3WTF13tryFastMallocEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF13tryFastMallocEm called");
    return NULL;
}

void* _ZN3WTF14SymbolRegistry12keyForSymbolERNS_10SymbolImplE(void)
{
    if (verbose) puts("STUB: _ZN3WTF14SymbolRegistry12keyForSymbolERNS_10SymbolImplE called");
    return NULL;
}

void* _ZN3WTF14SymbolRegistry12symbolForKeyERKNS_6StringE(void)
{
    if (verbose) puts("STUB: _ZN3WTF14SymbolRegistry12symbolForKeyERKNS_6StringE called");
    return NULL;
}

void* _ZN3WTF14SymbolRegistryD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF14SymbolRegistryD1Ev called");
    return NULL;
}

void* _ZN3WTF14SymbolRegistryD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF14SymbolRegistryD2Ev called");
    return NULL;
}

void* _ZN3WTF14createIteratorENS_10StringViewE(void)
{
    if (verbose) puts("STUB: _ZN3WTF14createIteratorENS_10StringViewE called");
    return NULL;
}

void* _ZN3WTF14currentCPUTimeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF14currentCPUTimeEv called");
    return NULL;
}

void* _ZN3WTF14dataLogFStringEPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF14dataLogFStringEPKc called");
    return NULL;
}

void* _ZN3WTF14fastMallocSizeEPKv(void)
{
    if (verbose) puts("STUB: _ZN3WTF14fastMallocSizeEPKv called");
    return NULL;
}

void* _ZN3WTF14numberToStringEdPc(void)
{
    if (verbose) puts("STUB: _ZN3WTF14numberToStringEdPc called");
    return NULL;
}

void* _ZN3WTF15AutodrainedPoolC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutodrainedPoolC1Ev called");
    return NULL;
}

void* _ZN3WTF15AutodrainedPoolC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutodrainedPoolC2Ev called");
    return NULL;
}

void* _ZN3WTF15AutodrainedPoolD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutodrainedPoolD1Ev called");
    return NULL;
}

void* _ZN3WTF15AutodrainedPoolD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutodrainedPoolD2Ev called");
    return NULL;
}

void* _ZN3WTF15AutomaticThread14threadDidStartEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutomaticThread14threadDidStartEv called");
    return NULL;
}

void* _ZN3WTF15AutomaticThread16threadIsStoppingERKNS_6LockerINS_8LockBaseEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutomaticThread16threadIsStoppingERKNS_6LockerINS_8LockBaseEEE called");
    return NULL;
}

void* _ZN3WTF15AutomaticThread4joinEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutomaticThread4joinEv called");
    return NULL;
}

void* _ZN3WTF15AutomaticThread5startERKNS_6LockerINS_8LockBaseEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutomaticThread5startERKNS_6LockerINS_8LockBaseEEE called");
    return NULL;
}

void* _ZN3WTF15AutomaticThread6notifyERKNS_6LockerINS_8LockBaseEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutomaticThread6notifyERKNS_6LockerINS_8LockBaseEEE called");
    return NULL;
}

void* _ZN3WTF15AutomaticThread7tryStopERKNS_6LockerINS_8LockBaseEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutomaticThread7tryStopERKNS_6LockerINS_8LockBaseEEE called");
    return NULL;
}

void* _ZN3WTF15AutomaticThread9isWaitingERKNS_6LockerINS_8LockBaseEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutomaticThread9isWaitingERKNS_6LockerINS_8LockBaseEEE called");
    return NULL;
}

void* _ZN3WTF15AutomaticThreadC2ERKNS_6LockerINS_8LockBaseEEENS_3BoxINS_4LockEEENS_6RefPtrINS_24AutomaticThreadConditionEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutomaticThreadC2ERKNS_6LockerINS_8LockBaseEEENS_3BoxINS_4LockEEENS_6RefPtrINS_24AutomaticThreadConditionEEE called");
    return NULL;
}

void* _ZN3WTF15AutomaticThreadD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutomaticThreadD0Ev called");
    return NULL;
}

void* _ZN3WTF15AutomaticThreadD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutomaticThreadD1Ev called");
    return NULL;
}

void* _ZN3WTF15AutomaticThreadD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15AutomaticThreadD2Ev called");
    return NULL;
}

void* _ZN3WTF15BinarySemaphore4waitENS_24TimeWithDynamicClockTypeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF15BinarySemaphore4waitENS_24TimeWithDynamicClockTypeE called");
    return NULL;
}

void* _ZN3WTF15BinarySemaphore6signalEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF15BinarySemaphore6signalEv called");
    return NULL;
}

void* _ZN3WTF15BinarySemaphoreC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15BinarySemaphoreC1Ev called");
    return NULL;
}

void* _ZN3WTF15BinarySemaphoreC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15BinarySemaphoreC2Ev called");
    return NULL;
}

void* _ZN3WTF15BinarySemaphoreD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15BinarySemaphoreD1Ev called");
    return NULL;
}

void* _ZN3WTF15BinarySemaphoreD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15BinarySemaphoreD2Ev called");
    return NULL;
}

void* _ZN3WTF15FilePrintStream4openEPKcS2_(void)
{
    if (verbose) puts("STUB: _ZN3WTF15FilePrintStream4openEPKcS2_ called");
    return NULL;
}

void* _ZN3WTF15ThreadCondition4waitERNS_5MutexE(void)
{
    if (verbose) puts("STUB: _ZN3WTF15ThreadCondition4waitERNS_5MutexE called");
    return NULL;
}

void* _ZN3WTF15ThreadCondition6signalEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF15ThreadCondition6signalEv called");
    return NULL;
}

void* _ZN3WTF15ThreadCondition9broadcastEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF15ThreadCondition9broadcastEv called");
    return NULL;
}

void* _ZN3WTF15ThreadCondition9timedWaitERNS_5MutexEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF15ThreadCondition9timedWaitERNS_5MutexEd called");
    return NULL;
}

void* _ZN3WTF15ThreadConditionC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15ThreadConditionC1Ev called");
    return NULL;
}

void* _ZN3WTF15ThreadConditionC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15ThreadConditionC2Ev called");
    return NULL;
}

void* _ZN3WTF15ThreadConditionD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15ThreadConditionD1Ev called");
    return NULL;
}

void* _ZN3WTF15ThreadConditionD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF15ThreadConditionD2Ev called");
    return NULL;
}

void* _ZN3WTF15base64URLDecodeEPKcjNS_33SignedOrUnsignedCharVectorAdapterE(void)
{
    if (verbose) puts("STUB: _ZN3WTF15base64URLDecodeEPKcjNS_33SignedOrUnsignedCharVectorAdapterE called");
    return NULL;
}

void* _ZN3WTF15base64URLDecodeERKNS_6StringENS_33SignedOrUnsignedCharVectorAdapterE(void)
{
    if (verbose) puts("STUB: _ZN3WTF15base64URLDecodeERKNS_6StringENS_33SignedOrUnsignedCharVectorAdapterE called");
    return NULL;
}

void* _ZN3WTF15base64URLDecodeERKNS_6VectorIcLm0ENS_15CrashOnOverflowELm16EEENS_33SignedOrUnsignedCharVectorAdapterE(void)
{
    if (verbose) puts("STUB: _ZN3WTF15base64URLDecodeERKNS_6VectorIcLm0ENS_15CrashOnOverflowELm16EEENS_33SignedOrUnsignedCharVectorAdapterE called");
    return NULL;
}

void* _ZN3WTF15base64URLEncodeEPKvj(void)
{
    if (verbose) puts("STUB: _ZN3WTF15base64URLEncodeEPKvj called");
    return NULL;
}

void* _ZN3WTF15base64URLEncodeEPKvjRNS_6VectorIcLm0ENS_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF15base64URLEncodeEPKvjRNS_6VectorIcLm0ENS_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN3WTF15charactersToIntEPKhmPb(void)
{
    if (verbose) puts("STUB: _ZN3WTF15charactersToIntEPKhmPb called");
    return NULL;
}

void* _ZN3WTF15charactersToIntEPKtmPb(void)
{
    if (verbose) puts("STUB: _ZN3WTF15charactersToIntEPKtmPb called");
    return NULL;
}

void* _ZN3WTF15fastAlignedFreeEPv(void)
{
    if (verbose) puts("STUB: _ZN3WTF15fastAlignedFreeEPv called");
    return NULL;
}

void* _ZN3WTF15isWordTextBreakEP14UBreakIterator(void)
{
    if (verbose) puts("STUB: _ZN3WTF15isWordTextBreakEP14UBreakIterator called");
    return NULL;
}

void* _ZN3WTF15memoryFootprintEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF15memoryFootprintEv called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl10addLiteralEPKcj(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl10addLiteralEPKcj called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl11addSlowCaseERNS_10StringImplE(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl11addSlowCaseERNS_10StringImplE called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl11addSlowCaseERNS_17AtomicStringTableERNS_10StringImplE(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl11addSlowCaseERNS_17AtomicStringTableERNS_10StringImplE called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl14lookUpInternalEPKhj(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl14lookUpInternalEPKhj called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl14lookUpInternalEPKtj(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl14lookUpInternalEPKtj called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl14lookUpSlowCaseERNS_10StringImplE(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl14lookUpSlowCaseERNS_10StringImplE called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl3addEPK10__CFString(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl3addEPK10__CFString called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl3addEPKh(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl3addEPKh called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl3addEPKhj(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl3addEPKhj called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl3addEPKt(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl3addEPKt called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl3addEPKtj(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl3addEPKtj called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl3addEPKtjj(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl3addEPKtjj called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl3addEPNS_10StringImplEjj(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl3addEPNS_10StringImplEjj called");
    return NULL;
}

void* _ZN3WTF16AtomicStringImpl7addUTF8EPKcS2_(void)
{
    if (verbose) puts("STUB: _ZN3WTF16AtomicStringImpl7addUTF8EPKcS2_ called");
    return NULL;
}

void* _ZN3WTF16RunLoopTimerBase4stopEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF16RunLoopTimerBase4stopEv called");
    return NULL;
}

void* _ZN3WTF16RunLoopTimerBase5startEdd(void)
{
    if (verbose) puts("STUB: _ZN3WTF16RunLoopTimerBase5startEdd called");
    return NULL;
}

void* _ZN3WTF16RunLoopTimerBase8scheduleEPKNS_12SchedulePairE(void)
{
    if (verbose) puts("STUB: _ZN3WTF16RunLoopTimerBase8scheduleEPKNS_12SchedulePairE called");
    return NULL;
}

void* _ZN3WTF16RunLoopTimerBase8scheduleERKNS_7HashSetINS_6RefPtrINS_12SchedulePairEEENS_16SchedulePairHashENS_10HashTraitsIS4_EEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF16RunLoopTimerBase8scheduleERKNS_7HashSetINS_6RefPtrINS_12SchedulePairEEENS_16SchedulePairHashENS_10HashTraitsIS4_EEEE called");
    return NULL;
}

void* _ZN3WTF16RunLoopTimerBaseD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF16RunLoopTimerBaseD0Ev called");
    return NULL;
}

void* _ZN3WTF16RunLoopTimerBaseD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF16RunLoopTimerBaseD1Ev called");
    return NULL;
}

void* _ZN3WTF16RunLoopTimerBaseD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF16RunLoopTimerBaseD2Ev called");
    return NULL;
}

void* _ZN3WTF16adjustedQOSClassE11qos_class_t(void)
{
    if (verbose) puts("STUB: _ZN3WTF16adjustedQOSClassE11qos_class_t called");
    return NULL;
}

void* _ZN3WTF16callOnMainThreadEONS_8FunctionIFvvEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF16callOnMainThreadEONS_8FunctionIFvvEEE called");
    return NULL;
}

void* _ZN3WTF16codePointCompareERKNS_6StringES2_(void)
{
    if (verbose) puts("STUB: _ZN3WTF16codePointCompareERKNS_6StringES2_ called");
    return NULL;
}

void* _ZN3WTF16fastZeroedMallocEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF16fastZeroedMallocEm called");
    return NULL;
}

void* _ZN3WTF16registerGCThreadENS_12GCThreadTypeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF16registerGCThreadENS_12GCThreadTypeE called");
    return NULL;
}

void* _ZN3WTF17AtomicStringTableD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF17AtomicStringTableD1Ev called");
    return NULL;
}

void* _ZN3WTF17AtomicStringTableD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF17AtomicStringTableD2Ev called");
    return NULL;
}

void* _ZN3WTF17GregorianDateTime21setToCurrentLocalTimeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF17GregorianDateTime21setToCurrentLocalTimeEv called");
    return NULL;
}

void* _ZN3WTF17StringPrintStream26toStringWithLatin1FallbackEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF17StringPrintStream26toStringWithLatin1FallbackEv called");
    return NULL;
}

void* _ZN3WTF17StringPrintStream5resetEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF17StringPrintStream5resetEv called");
    return NULL;
}

void* _ZN3WTF17StringPrintStream7vprintfEPKcP13__va_list_tag(void)
{
    if (verbose) puts("STUB: _ZN3WTF17StringPrintStream7vprintfEPKcP13__va_list_tag called");
    return NULL;
}

void* _ZN3WTF17StringPrintStream8toStringEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF17StringPrintStream8toStringEv called");
    return NULL;
}

void* _ZN3WTF17StringPrintStream9toCStringEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF17StringPrintStream9toCStringEv called");
    return NULL;
}

void* _ZN3WTF17StringPrintStreamC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF17StringPrintStreamC1Ev called");
    return NULL;
}

void* _ZN3WTF17StringPrintStreamC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF17StringPrintStreamC2Ev called");
    return NULL;
}

void* _ZN3WTF17StringPrintStreamD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF17StringPrintStreamD0Ev called");
    return NULL;
}

void* _ZN3WTF17StringPrintStreamD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF17StringPrintStreamD1Ev called");
    return NULL;
}

void* _ZN3WTF17StringPrintStreamD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF17StringPrintStreamD2Ev called");
    return NULL;
}

void* _ZN3WTF17charactersToFloatEPKhmPb(void)
{
    if (verbose) puts("STUB: _ZN3WTF17charactersToFloatEPKhmPb called");
    return NULL;
}

void* _ZN3WTF17charactersToFloatEPKhmRm(void)
{
    if (verbose) puts("STUB: _ZN3WTF17charactersToFloatEPKhmRm called");
    return NULL;
}

void* _ZN3WTF17charactersToFloatEPKtmPb(void)
{
    if (verbose) puts("STUB: _ZN3WTF17charactersToFloatEPKtmPb called");
    return NULL;
}

void* _ZN3WTF17charactersToFloatEPKtmRm(void)
{
    if (verbose) puts("STUB: _ZN3WTF17charactersToFloatEPKtmRm called");
    return NULL;
}

void* _ZN3WTF17double_conversion10initializeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF17double_conversion10initializeEv called");
    return NULL;
}

void* _ZN3WTF17double_conversion23DoubleToStringConverter19EcmaScriptConverterEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF17double_conversion23DoubleToStringConverter19EcmaScriptConverterEv called");
    return NULL;
}

void* _ZN3WTF17double_conversion23StringToDoubleConverter14StringToDoubleEPKcmPm(void)
{
    if (verbose) puts("STUB: _ZN3WTF17double_conversion23StringToDoubleConverter14StringToDoubleEPKcmPm called");
    return NULL;
}

void* _ZN3WTF17fastAlignedMallocEmm(void)
{
    if (verbose) puts("STUB: _ZN3WTF17fastAlignedMallocEmm called");
    return NULL;
}

void* _ZN3WTF17wordBreakIteratorENS_10StringViewE(void)
{
    if (verbose) puts("STUB: _ZN3WTF17wordBreakIteratorENS_10StringViewE called");
    return NULL;
}

void* _ZN3WTF18FunctionDispatcherC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF18FunctionDispatcherC2Ev called");
    return NULL;
}

void* _ZN3WTF18FunctionDispatcherD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF18FunctionDispatcherD0Ev called");
    return NULL;
}

void* _ZN3WTF18FunctionDispatcherD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF18FunctionDispatcherD1Ev called");
    return NULL;
}

void* _ZN3WTF18FunctionDispatcherD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF18FunctionDispatcherD2Ev called");
    return NULL;
}

void* _ZN3WTF18ParallelHelperPool13doSomeHelpingEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF18ParallelHelperPool13doSomeHelpingEv called");
    return NULL;
}

void* _ZN3WTF18ParallelHelperPool13ensureThreadsEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF18ParallelHelperPool13ensureThreadsEj called");
    return NULL;
}

void* _ZN3WTF18ParallelHelperPoolC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF18ParallelHelperPoolC1Ev called");
    return NULL;
}

void* _ZN3WTF18ParallelHelperPoolC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF18ParallelHelperPoolC2Ev called");
    return NULL;
}

void* _ZN3WTF18ParallelHelperPoolD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF18ParallelHelperPoolD1Ev called");
    return NULL;
}

void* _ZN3WTF18ParallelHelperPoolD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF18ParallelHelperPoolD2Ev called");
    return NULL;
}

void* _ZN3WTF18charactersToDoubleEPKhmPb(void)
{
    if (verbose) puts("STUB: _ZN3WTF18charactersToDoubleEPKhmPb called");
    return NULL;
}

void* _ZN3WTF18charactersToDoubleEPKtmPb(void)
{
    if (verbose) puts("STUB: _ZN3WTF18charactersToDoubleEPKtmPb called");
    return NULL;
}

void* _ZN3WTF18charactersToUInt64EPKtmPb(void)
{
    if (verbose) puts("STUB: _ZN3WTF18charactersToUInt64EPKtmPb called");
    return NULL;
}

void* _ZN3WTF18constantTimeMemcmpEPKvS1_m(void)
{
    if (verbose) puts("STUB: _ZN3WTF18constantTimeMemcmpEPKvS1_m called");
    return NULL;
}

void* _ZN3WTF18dateToDaysFrom1970Eiii(void)
{
    if (verbose) puts("STUB: _ZN3WTF18dateToDaysFrom1970Eiii called");
    return NULL;
}

void* _ZN3WTF18fastMallocGoodSizeEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF18fastMallocGoodSizeEm called");
    return NULL;
}

void* _ZN3WTF18monthFromDayInYearEib(void)
{
    if (verbose) puts("STUB: _ZN3WTF18monthFromDayInYearEib called");
    return NULL;
}

void* _ZN3WTF19MetaAllocatorHandle6shrinkEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF19MetaAllocatorHandle6shrinkEm called");
    return NULL;
}

void* _ZN3WTF19MetaAllocatorHandleD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF19MetaAllocatorHandleD1Ev called");
    return NULL;
}

void* _ZN3WTF19MetaAllocatorHandleD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF19MetaAllocatorHandleD2Ev called");
    return NULL;
}

void* _ZN3WTF19initializeGCThreadsEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF19initializeGCThreadsEv called");
    return NULL;
}

void* _ZN3WTF19initializeThreadingEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF19initializeThreadingEv called");
    return NULL;
}

void* _ZN3WTF19isCompilationThreadEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF19isCompilationThreadEv called");
    return NULL;
}

void* _ZN3WTF19isFastMallocEnabledEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF19isFastMallocEnabledEv called");
    return NULL;
}

void* _ZN3WTF19numGraphemeClustersENS_10StringViewE(void)
{
    if (verbose) puts("STUB: _ZN3WTF19numGraphemeClustersENS_10StringViewE called");
    return NULL;
}

void* _ZN3WTF20ParallelHelperClient13doSomeHelpingEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF20ParallelHelperClient13doSomeHelpingEv called");
    return NULL;
}

void* _ZN3WTF20ParallelHelperClient17runTaskInParallelENS_6RefPtrINS_10SharedTaskIFvvEEEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF20ParallelHelperClient17runTaskInParallelENS_6RefPtrINS_10SharedTaskIFvvEEEEE called");
    return NULL;
}

void* _ZN3WTF20ParallelHelperClient6finishEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF20ParallelHelperClient6finishEv called");
    return NULL;
}

void* _ZN3WTF20ParallelHelperClient7setTaskENS_6RefPtrINS_10SharedTaskIFvvEEEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF20ParallelHelperClient7setTaskENS_6RefPtrINS_10SharedTaskIFvvEEEEE called");
    return NULL;
}

void* _ZN3WTF20ParallelHelperClientC1ENS_6RefPtrINS_18ParallelHelperPoolEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF20ParallelHelperClientC1ENS_6RefPtrINS_18ParallelHelperPoolEEE called");
    return NULL;
}

void* _ZN3WTF20ParallelHelperClientC2ENS_6RefPtrINS_18ParallelHelperPoolEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF20ParallelHelperClientC2ENS_6RefPtrINS_18ParallelHelperPoolEEE called");
    return NULL;
}

void* _ZN3WTF20ParallelHelperClientD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF20ParallelHelperClientD1Ev called");
    return NULL;
}

void* _ZN3WTF20ParallelHelperClientD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF20ParallelHelperClientD2Ev called");
    return NULL;
}

void* _ZN3WTF20changeThreadPriorityEji(void)
{
    if (verbose) puts("STUB: _ZN3WTF20changeThreadPriorityEji called");
    return NULL;
}

void* _ZN3WTF20equalIgnoringNullityEPKtmPNS_10StringImplE(void)
{
    if (verbose) puts("STUB: _ZN3WTF20equalIgnoringNullityEPKtmPNS_10StringImplE called");
    return NULL;
}

void* _ZN3WTF20equalIgnoringNullityEPNS_10StringImplES1_(void)
{
    if (verbose) puts("STUB: _ZN3WTF20equalIgnoringNullityEPNS_10StringImplES1_ called");
    return NULL;
}

void* _ZN3WTF20fastMallocStatisticsEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF20fastMallocStatisticsEv called");
    return NULL;
}

void* _ZN3WTF20initializeMainThreadEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF20initializeMainThreadEv called");
    return NULL;
}

void* _ZN3WTF20resetAccumulatedLogsEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF20resetAccumulatedLogsEv called");
    return NULL;
}

void* _ZN3WTF20setGlobalMaxQOSClassE11qos_class_t(void)
{
    if (verbose) puts("STUB: _ZN3WTF20setGlobalMaxQOSClassE11qos_class_t called");
    return NULL;
}

void* _ZN3WTF20tryFastAlignedMallocEmm(void)
{
    if (verbose) puts("STUB: _ZN3WTF20tryFastAlignedMallocEmm called");
    return NULL;
}

void* _ZN3WTF21RefCountedLeakCounter16suppressMessagesEPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF21RefCountedLeakCounter16suppressMessagesEPKc called");
    return NULL;
}

void* _ZN3WTF21RefCountedLeakCounter24cancelMessageSuppressionEPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF21RefCountedLeakCounter24cancelMessageSuppressionEPKc called");
    return NULL;
}

void* _ZN3WTF21RefCountedLeakCounter9decrementEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF21RefCountedLeakCounter9decrementEv called");
    return NULL;
}

void* _ZN3WTF21RefCountedLeakCounter9incrementEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF21RefCountedLeakCounter9incrementEv called");
    return NULL;
}

void* _ZN3WTF21RefCountedLeakCounterC1EPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF21RefCountedLeakCounterC1EPKc called");
    return NULL;
}

void* _ZN3WTF21RefCountedLeakCounterC2EPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF21RefCountedLeakCounterC2EPKc called");
    return NULL;
}

void* _ZN3WTF21RefCountedLeakCounterD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF21RefCountedLeakCounterD1Ev called");
    return NULL;
}

void* _ZN3WTF21RefCountedLeakCounterD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF21RefCountedLeakCounterD2Ev called");
    return NULL;
}

void* _ZN3WTF21charactersToIntStrictEPKhmPbi(void)
{
    if (verbose) puts("STUB: _ZN3WTF21charactersToIntStrictEPKhmPbi called");
    return NULL;
}

void* _ZN3WTF21charactersToIntStrictEPKtmPbi(void)
{
    if (verbose) puts("STUB: _ZN3WTF21charactersToIntStrictEPKtmPbi called");
    return NULL;
}

void* _ZN3WTF21currentSearchLocaleIDEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF21currentSearchLocaleIDEv called");
    return NULL;
}

void* _ZN3WTF21sentenceBreakIteratorENS_10StringViewE(void)
{
    if (verbose) puts("STUB: _ZN3WTF21sentenceBreakIteratorENS_10StringViewE called");
    return NULL;
}

void* _ZN3WTF22FastBitVectorWordOwner10resizeSlowEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF22FastBitVectorWordOwner10resizeSlowEm called");
    return NULL;
}

void* _ZN3WTF22FastBitVectorWordOwner13setEqualsSlowERKS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF22FastBitVectorWordOwner13setEqualsSlowERKS0_ called");
    return NULL;
}

void* _ZN3WTF22charactersToUIntStrictEPKhmPbi(void)
{
    if (verbose) puts("STUB: _ZN3WTF22charactersToUIntStrictEPKhmPbi called");
    return NULL;
}

void* _ZN3WTF22charactersToUIntStrictEPKtmPbi(void)
{
    if (verbose) puts("STUB: _ZN3WTF22charactersToUIntStrictEPKtmPbi called");
    return NULL;
}

void* _ZN3WTF22cursorMovementIteratorENS_10StringViewE(void)
{
    if (verbose) puts("STUB: _ZN3WTF22cursorMovementIteratorENS_10StringViewE called");
    return NULL;
}

void* _ZN3WTF22equalIgnoringASCIICaseEPKNS_10StringImplES2_(void)
{
    if (verbose) puts("STUB: _ZN3WTF22equalIgnoringASCIICaseEPKNS_10StringImplES2_ called");
    return NULL;
}

void* _ZN3WTF22isMainThreadOrGCThreadEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF22isMainThreadOrGCThreadEv called");
    return NULL;
}

void* _ZN3WTF22numberOfProcessorCoresEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF22numberOfProcessorCoresEv called");
    return NULL;
}

void* _ZN3WTF23dayInMonthFromDayInYearEib(void)
{
    if (verbose) puts("STUB: _ZN3WTF23dayInMonthFromDayInYearEib called");
    return NULL;
}

void* _ZN3WTF23waitForThreadCompletionEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF23waitForThreadCompletionEj called");
    return NULL;
}

void* _ZN3WTF24AutomaticThreadCondition4waitERNS_4LockE(void)
{
    if (verbose) puts("STUB: _ZN3WTF24AutomaticThreadCondition4waitERNS_4LockE called");
    return NULL;
}

void* _ZN3WTF24AutomaticThreadCondition6createEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF24AutomaticThreadCondition6createEv called");
    return NULL;
}

void* _ZN3WTF24AutomaticThreadCondition9notifyAllERKNS_6LockerINS_8LockBaseEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF24AutomaticThreadCondition9notifyAllERKNS_6LockerINS_8LockBaseEEE called");
    return NULL;
}

void* _ZN3WTF24AutomaticThreadCondition9notifyOneERKNS_6LockerINS_8LockBaseEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF24AutomaticThreadCondition9notifyOneERKNS_6LockerINS_8LockBaseEEE called");
    return NULL;
}

void* _ZN3WTF24AutomaticThreadConditionC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF24AutomaticThreadConditionC1Ev called");
    return NULL;
}

void* _ZN3WTF24AutomaticThreadConditionC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF24AutomaticThreadConditionC2Ev called");
    return NULL;
}

void* _ZN3WTF24AutomaticThreadConditionD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF24AutomaticThreadConditionD1Ev called");
    return NULL;
}

void* _ZN3WTF24AutomaticThreadConditionD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF24AutomaticThreadConditionD2Ev called");
    return NULL;
}

void* _ZN3WTF24TimeWithDynamicClockType3nowENS_9ClockTypeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF24TimeWithDynamicClockType3nowENS_9ClockTypeE called");
    return NULL;
}

void* _ZN3WTF24acquireLineBreakIteratorENS_10StringViewERKNS_12AtomicStringEPKtjNS_21LineBreakIteratorModeEb(void)
{
    if (verbose) puts("STUB: _ZN3WTF24acquireLineBreakIteratorENS_10StringViewERKNS_12AtomicStringEPKtjNS_21LineBreakIteratorModeEb called");
    return NULL;
}

void* _ZN3WTF24calculateLocalTimeOffsetEdNS_8TimeTypeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF24calculateLocalTimeOffsetEdNS_8TimeTypeE called");
    return NULL;
}

void* _ZN3WTF24currentTextBreakLocaleIDEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF24currentTextBreakLocaleIDEv called");
    return NULL;
}

void* _ZN3WTF24numberToFixedWidthStringEdjPc(void)
{
    if (verbose) puts("STUB: _ZN3WTF24numberToFixedWidthStringEdjPc called");
    return NULL;
}

void* _ZN3WTF24releaseLineBreakIteratorEP14UBreakIterator(void)
{
    if (verbose) puts("STUB: _ZN3WTF24releaseLineBreakIteratorEP14UBreakIterator called");
    return NULL;
}

void* _ZN3WTF26getAndResetAccumulatedLogsEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF26getAndResetAccumulatedLogsEv called");
    return NULL;
}

void* _ZN3WTF27exchangeIsCompilationThreadEb(void)
{
    if (verbose) puts("STUB: _ZN3WTF27exchangeIsCompilationThreadEb called");
    return NULL;
}

void* _ZN3WTF27monotonicallyIncreasingTimeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF27monotonicallyIncreasingTimeEv called");
    return NULL;
}

void* _ZN3WTF27releaseFastMallocFreeMemoryEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF27releaseFastMallocFreeMemoryEv called");
    return NULL;
}

void* _ZN3WTF28numberToFixedPrecisionStringEdjPcb(void)
{
    if (verbose) puts("STUB: _ZN3WTF28numberToFixedPrecisionStringEdjPcb called");
    return NULL;
}

void* _ZN3WTF28setMainThreadCallbacksPausedEb(void)
{
    if (verbose) puts("STUB: _ZN3WTF28setMainThreadCallbacksPausedEb called");
    return NULL;
}

void* _ZN3WTF29cryptographicallyRandomNumberEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF29cryptographicallyRandomNumberEv called");
    return NULL;
}

void* _ZN3WTF29cryptographicallyRandomValuesEPvm(void)
{
    if (verbose) puts("STUB: _ZN3WTF29cryptographicallyRandomValuesEPvm called");
    return NULL;
}

void* _ZN3WTF29equalIgnoringASCIICaseNonNullEPKNS_10StringImplES2_(void)
{
    if (verbose) puts("STUB: _ZN3WTF29equalIgnoringASCIICaseNonNullEPKNS_10StringImplES2_ called");
    return NULL;
}

void* _ZN3WTF30platformUserPreferredLanguagesEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF30platformUserPreferredLanguagesEv called");
    return NULL;
}

void* _ZN3WTF31NonSharedCharacterBreakIteratorC1ENS_10StringViewE(void)
{
    if (verbose) puts("STUB: _ZN3WTF31NonSharedCharacterBreakIteratorC1ENS_10StringViewE called");
    return NULL;
}

void* _ZN3WTF31NonSharedCharacterBreakIteratorC2ENS_10StringViewE(void)
{
    if (verbose) puts("STUB: _ZN3WTF31NonSharedCharacterBreakIteratorC2ENS_10StringViewE called");
    return NULL;
}

void* _ZN3WTF31NonSharedCharacterBreakIteratorD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF31NonSharedCharacterBreakIteratorD1Ev called");
    return NULL;
}

void* _ZN3WTF31NonSharedCharacterBreakIteratorD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF31NonSharedCharacterBreakIteratorD2Ev called");
    return NULL;
}

void* _ZN3WTF31integerToSixCharacterHashStringEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF31integerToSixCharacterHashStringEj called");
    return NULL;
}

void* _ZN3WTF31numCharactersInGraphemeClustersENS_10StringViewEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF31numCharactersInGraphemeClustersENS_10StringViewEj called");
    return NULL;
}

void* _ZN3WTF31setCurrentThreadIsUserInitiatedEi(void)
{
    if (verbose) puts("STUB: _ZN3WTF31setCurrentThreadIsUserInitiatedEi called");
    return NULL;
}

void* _ZN3WTF31sixCharacterHashStringToIntegerEPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF31sixCharacterHashStringToIntegerEPKc called");
    return NULL;
}

void* _ZN3WTF33canAccessThreadLocalDataForThreadEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF33canAccessThreadLocalDataForThreadEj called");
    return NULL;
}

void* _ZN3WTF33setCurrentThreadIsUserInteractiveEi(void)
{
    if (verbose) puts("STUB: _ZN3WTF33setCurrentThreadIsUserInteractiveEi called");
    return NULL;
}

void* _ZN3WTF37parseDateFromNullTerminatedCharactersEPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF37parseDateFromNullTerminatedCharactersEPKc called");
    return NULL;
}

void* _ZN3WTF37parseDateFromNullTerminatedCharactersEPKcRbRi(void)
{
    if (verbose) puts("STUB: _ZN3WTF37parseDateFromNullTerminatedCharactersEPKcRbRi called");
    return NULL;
}

void* _ZN3WTF39initializeMainThreadToProcessMainThreadEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF39initializeMainThreadToProcessMainThreadEv called");
    return NULL;
}

void* _ZN3WTF3MD58addBytesEPKhm(void)
{
    if (verbose) puts("STUB: _ZN3WTF3MD58addBytesEPKhm called");
    return NULL;
}

void* _ZN3WTF3MD58checksumERNSt3__15arrayIhLm16EEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF3MD58checksumERNSt3__15arrayIhLm16EEE called");
    return NULL;
}

void* _ZN3WTF3MD5C1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF3MD5C1Ev called");
    return NULL;
}

void* _ZN3WTF3MD5C2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF3MD5C2Ev called");
    return NULL;
}

void* _ZN3WTF3absERKNS_9MediaTimeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF3absERKNS_9MediaTimeE called");
    return NULL;
}

void* _ZN3WTF40parseES5DateFromNullTerminatedCharactersEPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF40parseES5DateFromNullTerminatedCharactersEPKc called");
    return NULL;
}

void* _ZN3WTF40releaseFastMallocFreeMemoryForThisThreadEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF40releaseFastMallocFreeMemoryForThisThreadEv called");
    return NULL;
}

void* _ZN3WTF42callOnWebThreadOrDispatchAsyncOnMainThreadEU13block_pointerFvvE(void)
{
    if (verbose) puts("STUB: _ZN3WTF42callOnWebThreadOrDispatchAsyncOnMainThreadEU13block_pointerFvvE called");
    return NULL;
}

void* _ZN3WTF48setPlatformUserPreferredLanguagesChangedCallbackEPFvvE(void)
{
    if (verbose) puts("STUB: _ZN3WTF48setPlatformUserPreferredLanguagesChangedCallbackEPFvvE called");
    return NULL;
}

void* _ZN3WTF4SHA111computeHashERNSt3__15arrayIhLm20EEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF4SHA111computeHashERNSt3__15arrayIhLm20EEE called");
    return NULL;
}

void* _ZN3WTF4SHA116computeHexDigestEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF4SHA116computeHexDigestEv called");
    return NULL;
}

void* _ZN3WTF4SHA18addBytesEPKhm(void)
{
    if (verbose) puts("STUB: _ZN3WTF4SHA18addBytesEPKhm called");
    return NULL;
}

void* _ZN3WTF4SHA19hexDigestERKNSt3__15arrayIhLm20EEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF4SHA19hexDigestERKNSt3__15arrayIhLm20EEE called");
    return NULL;
}

void* _ZN3WTF4SHA1C1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF4SHA1C1Ev called");
    return NULL;
}

void* _ZN3WTF4SHA1C2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF4SHA1C2Ev called");
    return NULL;
}

void* _ZN3WTF4dtoaEPcdRbRiRj(void)
{
    if (verbose) puts("STUB: _ZN3WTF4dtoaEPcdRbRiRj called");
    return NULL;
}

void* _ZN3WTF5Mutex4lockEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF5Mutex4lockEv called");
    return NULL;
}

void* _ZN3WTF5Mutex6unlockEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF5Mutex6unlockEv called");
    return NULL;
}

void* _ZN3WTF5Mutex7tryLockEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF5Mutex7tryLockEv called");
    return NULL;
}

void* _ZN3WTF5MutexC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF5MutexC1Ev called");
    return NULL;
}

void* _ZN3WTF5MutexC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF5MutexC2Ev called");
    return NULL;
}

void* _ZN3WTF5MutexD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF5MutexD1Ev called");
    return NULL;
}

void* _ZN3WTF5MutexD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF5MutexD2Ev called");
    return NULL;
}

void* _ZN3WTF5equalEPKNS_10StringImplEPKh(void)
{
    if (verbose) puts("STUB: _ZN3WTF5equalEPKNS_10StringImplEPKh called");
    return NULL;
}

void* _ZN3WTF5equalEPKNS_10StringImplEPKhj(void)
{
    if (verbose) puts("STUB: _ZN3WTF5equalEPKNS_10StringImplEPKhj called");
    return NULL;
}

void* _ZN3WTF5equalEPKNS_10StringImplEPKtj(void)
{
    if (verbose) puts("STUB: _ZN3WTF5equalEPKNS_10StringImplEPKtj called");
    return NULL;
}

void* _ZN3WTF5equalEPKNS_10StringImplES2_(void)
{
    if (verbose) puts("STUB: _ZN3WTF5equalEPKNS_10StringImplES2_ called");
    return NULL;
}

void* _ZN3WTF5equalERKNS_10StringImplES2_(void)
{
    if (verbose) puts("STUB: _ZN3WTF5equalERKNS_10StringImplES2_ called");
    return NULL;
}

void* _ZN3WTF5sleepENS_7SecondsE(void)
{
    if (verbose) puts("STUB: _ZN3WTF5sleepENS_7SecondsE called");
    return NULL;
}

void* _ZN3WTF5sleepERKNS_24TimeWithDynamicClockTypeE(void)
{
    if (verbose) puts("STUB: _ZN3WTF5sleepERKNS_24TimeWithDynamicClockTypeE called");
    return NULL;
}

void* _ZN3WTF5sleepEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF5sleepEd called");
    return NULL;
}

void* _ZN3WTF6String23make16BitFrom8BitSourceEPKhm(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String23make16BitFrom8BitSourceEPKhm called");
    return NULL;
}

void* _ZN3WTF6String23make8BitFrom16BitSourceEPKtm(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String23make8BitFrom16BitSourceEPKtm called");
    return NULL;
}

void* _ZN3WTF6String24numberToStringECMAScriptEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String24numberToStringECMAScriptEd called");
    return NULL;
}

void* _ZN3WTF6String24numberToStringFixedWidthEdj(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String24numberToStringFixedWidthEdj called");
    return NULL;
}

void* _ZN3WTF6String26fromUTF8WithLatin1FallbackEPKhm(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String26fromUTF8WithLatin1FallbackEPKhm called");
    return NULL;
}

void* _ZN3WTF6String6appendEPKhj(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6appendEPKhj called");
    return NULL;
}

void* _ZN3WTF6String6appendEPKtj(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6appendEPKtj called");
    return NULL;
}

void* _ZN3WTF6String6appendERKS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6appendERKS0_ called");
    return NULL;
}

void* _ZN3WTF6String6appendEh(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6appendEh called");
    return NULL;
}

void* _ZN3WTF6String6appendEt(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6appendEt called");
    return NULL;
}

void* _ZN3WTF6String6formatEPKcz(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6formatEPKcz called");
    return NULL;
}

void* _ZN3WTF6String6insertERKS0_j(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6insertERKS0_j called");
    return NULL;
}

void* _ZN3WTF6String6numberEdjNS_29TrailingZerosTruncatingPolicyE(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6numberEdjNS_29TrailingZerosTruncatingPolicyE called");
    return NULL;
}

void* _ZN3WTF6String6numberEi(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6numberEi called");
    return NULL;
}

void* _ZN3WTF6String6numberEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6numberEj called");
    return NULL;
}

void* _ZN3WTF6String6numberEl(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6numberEl called");
    return NULL;
}

void* _ZN3WTF6String6numberEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6numberEm called");
    return NULL;
}

void* _ZN3WTF6String6numberEx(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6numberEx called");
    return NULL;
}

void* _ZN3WTF6String6numberEy(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6numberEy called");
    return NULL;
}

void* _ZN3WTF6String6removeEji(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String6removeEji called");
    return NULL;
}

void* _ZN3WTF6String8fromUTF8EPKh(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String8fromUTF8EPKh called");
    return NULL;
}

void* _ZN3WTF6String8fromUTF8EPKhm(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String8fromUTF8EPKhm called");
    return NULL;
}

void* _ZN3WTF6String8fromUTF8ERKNS_7CStringE(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String8fromUTF8ERKNS_7CStringE called");
    return NULL;
}

void* _ZN3WTF6String8truncateEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF6String8truncateEj called");
    return NULL;
}

void* _ZN3WTF6StringC1ENS_12ASCIILiteralE(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC1ENS_12ASCIILiteralE called");
    return NULL;
}

void* _ZN3WTF6StringC1EP8NSString(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC1EP8NSString called");
    return NULL;
}

void* _ZN3WTF6StringC1EPK10__CFString(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC1EPK10__CFString called");
    return NULL;
}

void* _ZN3WTF6StringC1EPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC1EPKc called");
    return NULL;
}

void* _ZN3WTF6StringC1EPKcj(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC1EPKcj called");
    return NULL;
}

void* _ZN3WTF6StringC1EPKh(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC1EPKh called");
    return NULL;
}

void* _ZN3WTF6StringC1EPKhj(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC1EPKhj called");
    return NULL;
}

void* _ZN3WTF6StringC1EPKt(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC1EPKt called");
    return NULL;
}

void* _ZN3WTF6StringC1EPKtj(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC1EPKtj called");
    return NULL;
}

void* _ZN3WTF6StringC2ENS_12ASCIILiteralE(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC2ENS_12ASCIILiteralE called");
    return NULL;
}

void* _ZN3WTF6StringC2EP8NSString(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC2EP8NSString called");
    return NULL;
}

void* _ZN3WTF6StringC2EPK10__CFString(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC2EPK10__CFString called");
    return NULL;
}

void* _ZN3WTF6StringC2EPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC2EPKc called");
    return NULL;
}

void* _ZN3WTF6StringC2EPKcj(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC2EPKcj called");
    return NULL;
}

void* _ZN3WTF6StringC2EPKh(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC2EPKh called");
    return NULL;
}

void* _ZN3WTF6StringC2EPKhj(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC2EPKhj called");
    return NULL;
}

void* _ZN3WTF6StringC2EPKt(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC2EPKt called");
    return NULL;
}

void* _ZN3WTF6StringC2EPKtj(void)
{
    if (verbose) puts("STUB: _ZN3WTF6StringC2EPKtj called");
    return NULL;
}

void* _ZN3WTF7CString11mutableDataEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF7CString11mutableDataEv called");
    return NULL;
}

void* _ZN3WTF7CString16newUninitializedEmRPc(void)
{
    if (verbose) puts("STUB: _ZN3WTF7CString16newUninitializedEmRPc called");
    return NULL;
}

void* _ZN3WTF7CStringC1EPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF7CStringC1EPKc called");
    return NULL;
}

void* _ZN3WTF7CStringC1EPKcm(void)
{
    if (verbose) puts("STUB: _ZN3WTF7CStringC1EPKcm called");
    return NULL;
}

void* _ZN3WTF7CStringC2EPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF7CStringC2EPKc called");
    return NULL;
}

void* _ZN3WTF7CStringC2EPKcm(void)
{
    if (verbose) puts("STUB: _ZN3WTF7CStringC2EPKcm called");
    return NULL;
}

void* _ZN3WTF7RunLoop14runForDurationEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop14runForDurationEd called");
    return NULL;
}

void* _ZN3WTF7RunLoop21initializeMainRunLoopEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop21initializeMainRunLoopEv called");
    return NULL;
}

void* _ZN3WTF7RunLoop3runEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop3runEv called");
    return NULL;
}

void* _ZN3WTF7RunLoop4mainEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop4mainEv called");
    return NULL;
}

void* _ZN3WTF7RunLoop4stopEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop4stopEv called");
    return NULL;
}

void* _ZN3WTF7RunLoop6isMainEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop6isMainEv called");
    return NULL;
}

void* _ZN3WTF7RunLoop6wakeUpEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop6wakeUpEv called");
    return NULL;
}

void* _ZN3WTF7RunLoop7currentEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop7currentEv called");
    return NULL;
}

void* _ZN3WTF7RunLoop9TimerBase4stopEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop9TimerBase4stopEv called");
    return NULL;
}

void* _ZN3WTF7RunLoop9TimerBase5startEdb(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop9TimerBase5startEdb called");
    return NULL;
}

void* _ZN3WTF7RunLoop9TimerBaseC2ERS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop9TimerBaseC2ERS0_ called");
    return NULL;
}

void* _ZN3WTF7RunLoop9TimerBaseD0Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop9TimerBaseD0Ev called");
    return NULL;
}

void* _ZN3WTF7RunLoop9TimerBaseD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop9TimerBaseD1Ev called");
    return NULL;
}

void* _ZN3WTF7RunLoop9TimerBaseD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF7RunLoop9TimerBaseD2Ev called");
    return NULL;
}

void* _ZN3WTF7Unicode18UTF8SequenceLengthEc(void)
{
    if (verbose) puts("STUB: _ZN3WTF7Unicode18UTF8SequenceLengthEc called");
    return NULL;
}

void* _ZN3WTF7Unicode18convertUTF16ToUTF8EPPKtS2_PPcS4_b(void)
{
    if (verbose) puts("STUB: _ZN3WTF7Unicode18convertUTF16ToUTF8EPPKtS2_PPcS4_b called");
    return NULL;
}

void* _ZN3WTF7Unicode18convertUTF8ToUTF16EPPKcS2_PPtS4_Pbb(void)
{
    if (verbose) puts("STUB: _ZN3WTF7Unicode18convertUTF8ToUTF16EPPKcS2_PPtS4_Pbb called");
    return NULL;
}

void* _ZN3WTF7Unicode18decodeUTF8SequenceEPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTF7Unicode18decodeUTF8SequenceEPKc called");
    return NULL;
}

void* _ZN3WTF7Unicode19convertLatin1ToUTF8EPPKhS2_PPcS4_(void)
{
    if (verbose) puts("STUB: _ZN3WTF7Unicode19convertLatin1ToUTF8EPPKhS2_PPcS4_ called");
    return NULL;
}

void* _ZN3WTF7Unicode51calculateStringHashAndLengthFromUTF8MaskingTop8BitsEPKcS2_RjS3_(void)
{
    if (verbose) puts("STUB: _ZN3WTF7Unicode51calculateStringHashAndLengthFromUTF8MaskingTop8BitsEPKcS2_RjS3_ called");
    return NULL;
}

void* _ZN3WTF7ramSizeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF7ramSizeEv called");
    return NULL;
}

void* _ZN3WTF8CollatorC1EPKcb(void)
{
    if (verbose) puts("STUB: _ZN3WTF8CollatorC1EPKcb called");
    return NULL;
}

void* _ZN3WTF8CollatorC2EPKcb(void)
{
    if (verbose) puts("STUB: _ZN3WTF8CollatorC2EPKcb called");
    return NULL;
}

void* _ZN3WTF8CollatorD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF8CollatorD1Ev called");
    return NULL;
}

void* _ZN3WTF8CollatorD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF8CollatorD2Ev called");
    return NULL;
}

void* _ZN3WTF8Internal25parseDoubleFromLongStringEPKtmRm(void)
{
    if (verbose) puts("STUB: _ZN3WTF8Internal25parseDoubleFromLongStringEPKtmRm called");
    return NULL;
}

void* _ZN3WTF8LockBase10unlockSlowEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF8LockBase10unlockSlowEv called");
    return NULL;
}

void* _ZN3WTF8LockBase13safepointSlowEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF8LockBase13safepointSlowEv called");
    return NULL;
}

void* _ZN3WTF8LockBase16unlockFairlySlowEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF8LockBase16unlockFairlySlowEv called");
    return NULL;
}

void* _ZN3WTF8LockBase8lockSlowEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF8LockBase8lockSlowEv called");
    return NULL;
}

void* _ZN3WTF8WallTime3nowEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF8WallTime3nowEv called");
    return NULL;
}

void* _ZN3WTF8dataFileEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF8dataFileEv called");
    return NULL;
}

void* _ZN3WTF8dataLogFEPKcz(void)
{
    if (verbose) puts("STUB: _ZN3WTF8dataLogFEPKcz called");
    return NULL;
}

void* _ZN3WTF8fastFreeEPv(void)
{
    if (verbose) puts("STUB: _ZN3WTF8fastFreeEPv called");
    return NULL;
}

void* _ZN3WTF8msToDaysEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF8msToDaysEd called");
    return NULL;
}

void* _ZN3WTF8msToYearEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF8msToYearEd called");
    return NULL;
}

void* _ZN3WTF8pageMaskEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF8pageMaskEv called");
    return NULL;
}

void* _ZN3WTF8pageSizeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF8pageSizeEv called");
    return NULL;
}

void* _ZN3WTF8timeClipEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF8timeClipEd called");
    return NULL;
}

void* _ZN3WTF9BitVector10filterSlowERKS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF9BitVector10filterSlowERKS0_ called");
    return NULL;
}

void* _ZN3WTF9BitVector11excludeSlowERKS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF9BitVector11excludeSlowERKS0_ called");
    return NULL;
}

void* _ZN3WTF9BitVector13OutOfLineBits6createEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF9BitVector13OutOfLineBits6createEm called");
    return NULL;
}

void* _ZN3WTF9BitVector13OutOfLineBits7destroyEPS1_(void)
{
    if (verbose) puts("STUB: _ZN3WTF9BitVector13OutOfLineBits7destroyEPS1_ called");
    return NULL;
}

void* _ZN3WTF9BitVector15resizeOutOfLineEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF9BitVector15resizeOutOfLineEm called");
    return NULL;
}

void* _ZN3WTF9BitVector6resizeEm(void)
{
    if (verbose) puts("STUB: _ZN3WTF9BitVector6resizeEm called");
    return NULL;
}

void* _ZN3WTF9BitVector7setSlowERKS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF9BitVector7setSlowERKS0_ called");
    return NULL;
}

void* _ZN3WTF9BitVector8clearAllEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF9BitVector8clearAllEv called");
    return NULL;
}

void* _ZN3WTF9BitVector9mergeSlowERKS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF9BitVector9mergeSlowERKS0_ called");
    return NULL;
}

void* _ZN3WTF9MediaTime11invalidTimeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTime11invalidTimeEv called");
    return NULL;
}

void* _ZN3WTF9MediaTime12setTimeScaleEj(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTime12setTimeScaleEj called");
    return NULL;
}

void* _ZN3WTF9MediaTime14indefiniteTimeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTime14indefiniteTimeEv called");
    return NULL;
}

void* _ZN3WTF9MediaTime15createWithFloatEf(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTime15createWithFloatEf called");
    return NULL;
}

void* _ZN3WTF9MediaTime15createWithFloatEfj(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTime15createWithFloatEfj called");
    return NULL;
}

void* _ZN3WTF9MediaTime16createWithDoubleEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTime16createWithDoubleEd called");
    return NULL;
}

void* _ZN3WTF9MediaTime16createWithDoubleEdj(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTime16createWithDoubleEdj called");
    return NULL;
}

void* _ZN3WTF9MediaTime20negativeInfiniteTimeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTime20negativeInfiniteTimeEv called");
    return NULL;
}

void* _ZN3WTF9MediaTime20positiveInfiniteTimeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTime20positiveInfiniteTimeEv called");
    return NULL;
}

void* _ZN3WTF9MediaTime8zeroTimeEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTime8zeroTimeEv called");
    return NULL;
}

void* _ZN3WTF9MediaTimeC1ERKS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTimeC1ERKS0_ called");
    return NULL;
}

void* _ZN3WTF9MediaTimeC1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTimeC1Ev called");
    return NULL;
}

void* _ZN3WTF9MediaTimeC1Exjh(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTimeC1Exjh called");
    return NULL;
}

void* _ZN3WTF9MediaTimeC2ERKS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTimeC2ERKS0_ called");
    return NULL;
}

void* _ZN3WTF9MediaTimeC2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTimeC2Ev called");
    return NULL;
}

void* _ZN3WTF9MediaTimeC2Exjh(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTimeC2Exjh called");
    return NULL;
}

void* _ZN3WTF9MediaTimeD1Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTimeD1Ev called");
    return NULL;
}

void* _ZN3WTF9MediaTimeD2Ev(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTimeD2Ev called");
    return NULL;
}

void* _ZN3WTF9MediaTimeaSERKS0_(void)
{
    if (verbose) puts("STUB: _ZN3WTF9MediaTimeaSERKS0_ called");
    return NULL;
}

void* _ZN3WTF9SplitTest19initializeSingletonEyy(void)
{
    if (verbose) puts("STUB: _ZN3WTF9SplitTest19initializeSingletonEyy called");
    return NULL;
}

void* _ZN3WTF9SplitTest23enableBooleanExperimentEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF9SplitTest23enableBooleanExperimentEv called");
    return NULL;
}

void* _ZN3WTF9SplitTest9singletonEv(void)
{
    if (verbose) puts("STUB: _ZN3WTF9SplitTest9singletonEv called");
    return NULL;
}

void* _ZN3WTF9WorkQueue13dispatchAfterENSt3__16chrono8durationIxNS1_5ratioILl1ELl1000000000EEEEEONS_8FunctionIFvvEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF9WorkQueue13dispatchAfterENSt3__16chrono8durationIxNS1_5ratioILl1ELl1000000000EEEEEONS_8FunctionIFvvEEE called");
    return NULL;
}

void* _ZN3WTF9WorkQueue15concurrentApplyEmRKNSt3__18functionIFvmEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF9WorkQueue15concurrentApplyEmRKNSt3__18functionIFvmEEE called");
    return NULL;
}

void* _ZN3WTF9WorkQueue6createEPKcNS0_4TypeENS0_3QOSE(void)
{
    if (verbose) puts("STUB: _ZN3WTF9WorkQueue6createEPKcNS0_4TypeENS0_3QOSE called");
    return NULL;
}

void* _ZN3WTF9WorkQueue8dispatchEONS_8FunctionIFvvEEE(void)
{
    if (verbose) puts("STUB: _ZN3WTF9WorkQueue8dispatchEONS_8FunctionIFvvEEE called");
    return NULL;
}

void* _ZN3WTF9dataLogFVEPKcP13__va_list_tag(void)
{
    if (verbose) puts("STUB: _ZN3WTF9dataLogFVEPKcP13__va_list_tag called");
    return NULL;
}

void* _ZN3WTF9dayInYearEdi(void)
{
    if (verbose) puts("STUB: _ZN3WTF9dayInYearEdi called");
    return NULL;
}

void* _ZN3WTF9dayInYearEiii(void)
{
    if (verbose) puts("STUB: _ZN3WTF9dayInYearEiii called");
    return NULL;
}

void* _ZN3WTF9msToHoursEd(void)
{
    if (verbose) puts("STUB: _ZN3WTF9msToHoursEd called");
    return NULL;
}

void* _ZN3WTFeqERKNS_7CStringEPKc(void)
{
    if (verbose) puts("STUB: _ZN3WTFeqERKNS_7CStringEPKc called");
    return NULL;
}

void* _ZN3WTFeqERKNS_7CStringES2_(void)
{
    if (verbose) puts("STUB: _ZN3WTFeqERKNS_7CStringES2_ called");
    return NULL;
}

void* _ZN3WTFltERKNS_7CStringES2_(void)
{
    if (verbose) puts("STUB: _ZN3WTFltERKNS_7CStringES2_ called");
    return NULL;
}

void* _ZN9Inspector13AgentRegistry13discardValuesEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector13AgentRegistry13discardValuesEv called");
    return NULL;
}

void* _ZN9Inspector13AgentRegistry16appendExtraAgentENSt3__110unique_ptrINS_18InspectorAgentBaseENS1_14default_deleteIS3_EEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector13AgentRegistry16appendExtraAgentENSt3__110unique_ptrINS_18InspectorAgentBaseENS1_14default_deleteIS3_EEEE called");
    return NULL;
}

void* _ZN9Inspector13AgentRegistry27didCreateFrontendAndBackendEPNS_14FrontendRouterEPNS_17BackendDispatcherE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector13AgentRegistry27didCreateFrontendAndBackendEPNS_14FrontendRouterEPNS_17BackendDispatcherE called");
    return NULL;
}

void* _ZN9Inspector13AgentRegistry29willDestroyFrontendAndBackendENS_16DisconnectReasonE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector13AgentRegistry29willDestroyFrontendAndBackendENS_16DisconnectReasonE called");
    return NULL;
}

void* _ZN9Inspector13AgentRegistry6appendENSt3__110unique_ptrINS_18InspectorAgentBaseENS1_14default_deleteIS3_EEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector13AgentRegistry6appendENSt3__110unique_ptrINS_18InspectorAgentBaseENS1_14default_deleteIS3_EEEE called");
    return NULL;
}

void* _ZN9Inspector13AgentRegistryC1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector13AgentRegistryC1Ev called");
    return NULL;
}

void* _ZN9Inspector13AgentRegistryC2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector13AgentRegistryC2Ev called");
    return NULL;
}

void* _ZN9Inspector13AgentRegistryD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector13AgentRegistryD1Ev called");
    return NULL;
}

void* _ZN9Inspector13AgentRegistryD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector13AgentRegistryD2Ev called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessage13addToFrontendERNS_25ConsoleFrontendDispatcherERNS_21InjectedScriptManagerEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessage13addToFrontendERNS_25ConsoleFrontendDispatcherERNS_21InjectedScriptManagerEb called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessage20autogenerateMetadataEPN3JSC9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessage20autogenerateMetadataEPN3JSC9ExecStateE called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessage26updateRepeatCountInConsoleERNS_25ConsoleFrontendDispatcherE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessage26updateRepeatCountInConsoleERNS_25ConsoleFrontendDispatcherE called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessage5clearEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessage5clearEv called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessageC1EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringENS5_10PassRefPtrINS_15ScriptArgumentsEEEPNS1_9ExecStateEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessageC1EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringENS5_10PassRefPtrINS_15ScriptArgumentsEEEPNS1_9ExecStateEm called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessageC1EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringENS5_10PassRefPtrINS_15ScriptCallStackEEEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessageC1EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringENS5_10PassRefPtrINS_15ScriptCallStackEEEm called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessageC1EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringES8_jjPNS1_9ExecStateEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessageC1EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringES8_jjPNS1_9ExecStateEm called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessageC1EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessageC1EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringEm called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessageC2EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringENS5_10PassRefPtrINS_15ScriptArgumentsEEEPNS1_9ExecStateEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessageC2EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringENS5_10PassRefPtrINS_15ScriptArgumentsEEEPNS1_9ExecStateEm called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessageC2EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringENS5_10PassRefPtrINS_15ScriptCallStackEEEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessageC2EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringENS5_10PassRefPtrINS_15ScriptCallStackEEEm called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessageC2EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringES8_jjPNS1_9ExecStateEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessageC2EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringES8_jjPNS1_9ExecStateEm called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessageC2EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessageC2EN3JSC13MessageSourceENS1_11MessageTypeENS1_12MessageLevelERKN3WTF6StringEm called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessageD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessageD1Ev called");
    return NULL;
}

void* _ZN9Inspector14ConsoleMessageD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14ConsoleMessageD2Ev called");
    return NULL;
}

void* _ZN9Inspector14FrontendRouter15connectFrontendEPNS_15FrontendChannelE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14FrontendRouter15connectFrontendEPNS_15FrontendChannelE called");
    return NULL;
}

void* _ZN9Inspector14FrontendRouter18disconnectFrontendEPNS_15FrontendChannelE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14FrontendRouter18disconnectFrontendEPNS_15FrontendChannelE called");
    return NULL;
}

void* _ZN9Inspector14FrontendRouter22disconnectAllFrontendsEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14FrontendRouter22disconnectAllFrontendsEv called");
    return NULL;
}

void* _ZN9Inspector14FrontendRouter6createEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14FrontendRouter6createEv called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript10saveResultERN3WTF6StringERKS2_PNS_8Protocol9OptOutputIiEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript10saveResultERN3WTF6StringERKS2_PNS_8Protocol9OptOutputIiEE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript13getPropertiesERN3WTF6StringERKS2_bbPNS1_6RefPtrINS_8Protocol5ArrayINS7_7Runtime18PropertyDescriptorEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript13getPropertiesERN3WTF6StringERKS2_bbPNS1_6RefPtrINS_8Protocol5ArrayINS7_7Runtime18PropertyDescriptorEEEEE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript13inspectObjectEN3JSC7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript13inspectObjectEN3JSC7JSValueE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript13releaseObjectERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript13releaseObjectERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript14callFunctionOnERN3WTF6StringERKS2_S5_S5_bbPNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNS7_9OptOutputIbEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript14callFunctionOnERN3WTF6StringERKS2_S5_S5_bbPNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNS7_9OptOutputIbEE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript15functionDetailsERN3WTF6StringEN3JSC7JSValueEPNS1_6RefPtrINS_8Protocol8Debugger15FunctionDetailsEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript15functionDetailsERN3WTF6StringEN3JSC7JSValueEPNS1_6RefPtrINS_8Protocol8Debugger15FunctionDetailsEEE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript17setExceptionValueEN3JSC7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript17setExceptionValueEN3JSC7JSValueE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript18getFunctionDetailsERN3WTF6StringERKS2_PNS1_6RefPtrINS_8Protocol8Debugger15FunctionDetailsEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript18getFunctionDetailsERN3WTF6StringERKS2_PNS1_6RefPtrINS_8Protocol8Debugger15FunctionDetailsEEE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript18releaseObjectGroupERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript18releaseObjectGroupERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript19clearExceptionValueEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript19clearExceptionValueEv called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript19evaluateOnCallFrameERN3WTF6StringEN3JSC7JSValueERKS2_S7_S7_bbbbPNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNS9_9OptOutputIbEEPNSE_IiEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript19evaluateOnCallFrameERN3WTF6StringEN3JSC7JSValueERKS2_S7_S7_bbbbPNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNS9_9OptOutputIbEEPNSE_IiEE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript20getCollectionEntriesERN3WTF6StringERKS2_S5_iiPNS1_6RefPtrINS_8Protocol5ArrayINS7_7Runtime15CollectionEntryEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript20getCollectionEntriesERN3WTF6StringERKS2_S5_iiPNS1_6RefPtrINS_8Protocol5ArrayINS7_7Runtime15CollectionEntryEEEEE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript21getInternalPropertiesERN3WTF6StringERKS2_bPNS1_6RefPtrINS_8Protocol5ArrayINS7_7Runtime26InternalPropertyDescriptorEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript21getInternalPropertiesERN3WTF6StringERKS2_bPNS1_6RefPtrINS_8Protocol5ArrayINS7_7Runtime26InternalPropertyDescriptorEEEEE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript24getDisplayablePropertiesERN3WTF6StringERKS2_bPNS1_6RefPtrINS_8Protocol5ArrayINS7_7Runtime18PropertyDescriptorEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript24getDisplayablePropertiesERN3WTF6StringERKS2_bPNS1_6RefPtrINS_8Protocol5ArrayINS7_7Runtime18PropertyDescriptorEEEEE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScript8evaluateERN3WTF6StringERKS2_S5_bbbbPNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNS7_9OptOutputIbEEPNSC_IiEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScript8evaluateERN3WTF6StringERKS2_S5_bbbbPNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNS7_9OptOutputIbEEPNSC_IiEE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScriptC1EN10Deprecated12ScriptObjectEPNS_20InspectorEnvironmentE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScriptC1EN10Deprecated12ScriptObjectEPNS_20InspectorEnvironmentE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScriptC1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScriptC1Ev called");
    return NULL;
}

void* _ZN9Inspector14InjectedScriptC2EN10Deprecated12ScriptObjectEPNS_20InspectorEnvironmentE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScriptC2EN10Deprecated12ScriptObjectEPNS_20InspectorEnvironmentE called");
    return NULL;
}

void* _ZN9Inspector14InjectedScriptC2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScriptC2Ev called");
    return NULL;
}

void* _ZN9Inspector14InjectedScriptD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScriptD0Ev called");
    return NULL;
}

void* _ZN9Inspector14InjectedScriptD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScriptD1Ev called");
    return NULL;
}

void* _ZN9Inspector14InjectedScriptD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InjectedScriptD2Ev called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgent11initializedERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgent11initializedERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgent19activateExtraDomainERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgent19activateExtraDomainERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgent20activateExtraDomainsERKN3WTF6VectorINS1_6StringELm0ENS1_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgent20activateExtraDomainsERKN3WTF6VectorINS1_6StringELm0ENS1_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgent25evaluateForTestInFrontendERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgent25evaluateForTestInFrontendERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgent27didCreateFrontendAndBackendEPNS_14FrontendRouterEPNS_17BackendDispatcherE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgent27didCreateFrontendAndBackendEPNS_14FrontendRouterEPNS_17BackendDispatcherE called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgent29willDestroyFrontendAndBackendENS_16DisconnectReasonE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgent29willDestroyFrontendAndBackendENS_16DisconnectReasonE called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgent6enableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgent6enableERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgent7disableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgent7disableERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgent7inspectEON3WTF6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEONS2_INS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgent7inspectEON3WTF6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEONS2_INS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgentC1ERNS_12AgentContextE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgentC1ERNS_12AgentContextE called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgentC2ERNS_12AgentContextE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgentC2ERNS_12AgentContextE called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgentD0Ev called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgentD1Ev called");
    return NULL;
}

void* _ZN9Inspector14InspectorAgentD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorAgentD2Ev called");
    return NULL;
}

void* _ZN9Inspector14InspectorArray6createEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorArray6createEv called");
    return NULL;
}

void* _ZN9Inspector14InspectorValue4nullEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorValue4nullEv called");
    return NULL;
}

void* _ZN9Inspector14InspectorValue6createEPKc(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorValue6createEPKc called");
    return NULL;
}

void* _ZN9Inspector14InspectorValue6createERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorValue6createERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector14InspectorValue6createEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorValue6createEb called");
    return NULL;
}

void* _ZN9Inspector14InspectorValue6createEd(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorValue6createEd called");
    return NULL;
}

void* _ZN9Inspector14InspectorValue6createEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorValue6createEi called");
    return NULL;
}

void* _ZN9Inspector14InspectorValue7asArrayERN3WTF6RefPtrINS_14InspectorArrayEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorValue7asArrayERN3WTF6RefPtrINS_14InspectorArrayEEE called");
    return NULL;
}

void* _ZN9Inspector14InspectorValue7asValueERN3WTF6RefPtrIS0_EE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorValue7asValueERN3WTF6RefPtrIS0_EE called");
    return NULL;
}

void* _ZN9Inspector14InspectorValue8asObjectERN3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorValue8asObjectERN3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector14InspectorValue9parseJSONERKN3WTF6StringERNS1_6RefPtrIS0_EE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector14InspectorValue9parseJSONERKN3WTF6StringERNS1_6RefPtrIS0_EE called");
    return NULL;
}

void* _ZN9Inspector15AsyncStackTrace18didCancelAsyncCallEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15AsyncStackTrace18didCancelAsyncCallEv called");
    return NULL;
}

void* _ZN9Inspector15AsyncStackTrace20didDispatchAsyncCallEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15AsyncStackTrace20didDispatchAsyncCallEv called");
    return NULL;
}

void* _ZN9Inspector15AsyncStackTrace21willDispatchAsyncCallEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15AsyncStackTrace21willDispatchAsyncCallEm called");
    return NULL;
}

void* _ZN9Inspector15AsyncStackTrace6createEN3WTF6RefPtrINS_15ScriptCallStackEEEbNS2_IS0_EE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15AsyncStackTrace6createEN3WTF6RefPtrINS_15ScriptCallStackEEEbNS2_IS0_EE called");
    return NULL;
}

void* _ZN9Inspector15AsyncStackTrace6removeEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15AsyncStackTrace6removeEv called");
    return NULL;
}

void* _ZN9Inspector15AsyncStackTrace8truncateEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15AsyncStackTrace8truncateEm called");
    return NULL;
}

void* _ZN9Inspector15AsyncStackTraceC1EN3WTF6RefPtrINS_15ScriptCallStackEEEbNS2_IS0_EE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15AsyncStackTraceC1EN3WTF6RefPtrINS_15ScriptCallStackEEEbNS2_IS0_EE called");
    return NULL;
}

void* _ZN9Inspector15AsyncStackTraceC2EN3WTF6RefPtrINS_15ScriptCallStackEEEbNS2_IS0_EE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15AsyncStackTraceC2EN3WTF6RefPtrINS_15ScriptCallStackEEEbNS2_IS0_EE called");
    return NULL;
}

void* _ZN9Inspector15AsyncStackTraceD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15AsyncStackTraceD1Ev called");
    return NULL;
}

void* _ZN9Inspector15AsyncStackTraceD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15AsyncStackTraceD2Ev called");
    return NULL;
}

void* _ZN9Inspector15InspectorObject6createEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15InspectorObject6createEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector11setupFailedEj(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector11setupFailedEj called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector12stopInternalENS0_10StopSourceE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector12stopInternalENS0_10StopSourceE called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector12updateTargetEPNS_24RemoteControllableTargetE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector12updateTargetEPNS_24RemoteControllableTargetE called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector13startDisabledEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector13startDisabledEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector14registerTargetEPNS_24RemoteControllableTargetE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector14registerTargetEPNS_24RemoteControllableTargetE called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector14setupCompletedEj(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector14setupCompletedEj called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector15pushListingsNowEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector15pushListingsNowEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector16pushListingsSoonEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector16pushListingsSoonEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector16unregisterTargetEPNS_24RemoteControllableTargetE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector16unregisterTargetEPNS_24RemoteControllableTargetE called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector19receivedDataMessageEP12NSDictionary(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector19receivedDataMessageEP12NSDictionary called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector19sendMessageToRemoteEjRKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector19sendMessageToRemoteEjRKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector19xpcConnectionFailedEPNS_28RemoteInspectorXPCConnectionE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector19xpcConnectionFailedEPNS_28RemoteInspectorXPCConnectionE called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector20receivedSetupMessageEP12NSDictionary(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector20receivedSetupMessageEP12NSDictionary called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector23receivedDidCloseMessageEP12NSDictionary(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector23receivedDidCloseMessageEP12NSDictionary called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector23receivedIndicateMessageEP12NSDictionary(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector23receivedIndicateMessageEP12NSDictionary called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector24setRemoteInspectorClientEPNS0_6ClientE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector24setRemoteInspectorClientEPNS0_6ClientE called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector24updateClientCapabilitiesEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector24updateClientCapabilitiesEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector25receivedGetListingMessageEP12NSDictionary(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector25receivedGetListingMessageEP12NSDictionary called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector26setupXPCConnectionIfNeededEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector26setupXPCConnectionIfNeededEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector27clientCapabilitiesDidChangeEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector27clientCapabilitiesDidChangeEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector27setParentProcessInformationEiN3WTF9RetainPtrIPK8__CFDataEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector27setParentProcessInformationEiN3WTF9RetainPtrIPK8__CFDataEE called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector27updateHasActiveDebugSessionEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector27updateHasActiveDebugSessionEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector28xpcConnectionReceivedMessageEPNS_28RemoteInspectorXPCConnectionEP8NSStringP12NSDictionary(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector28xpcConnectionReceivedMessageEPNS_28RemoteInspectorXPCConnectionEP8NSStringP12NSDictionary called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector29nextAvailableTargetIdentifierEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector29nextAvailableTargetIdentifierEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector29receivedConnectionDiedMessageEP12NSDictionary(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector29receivedConnectionDiedMessageEP12NSDictionary called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector29waitingForAutomaticInspectionEj(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector29waitingForAutomaticInspectionEj called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector29xpcConnectionUnhandledMessageEPNS_28RemoteInspectorXPCConnectionEPU24objcproto13OS_xpc_object8NSObject(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector29xpcConnectionUnhandledMessageEPNS_28RemoteInspectorXPCConnectionEPU24objcproto13OS_xpc_object8NSObject called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector34updateAutomaticInspectionCandidateEPNS_22RemoteInspectionTargetE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector34updateAutomaticInspectionCandidateEPNS_22RemoteInspectionTargetE called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector36receivedProxyApplicationSetupMessageEP12NSDictionary(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector36receivedProxyApplicationSetupMessageEP12NSDictionary called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector39receivedAutomationSessionRequestMessageEP12NSDictionary(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector39receivedAutomationSessionRequestMessageEP12NSDictionary called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector39sendAutomaticInspectionCandidateMessageEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector39sendAutomaticInspectionCandidateMessageEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector40receivedAutomaticInspectionRejectMessageEP12NSDictionary(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector40receivedAutomaticInspectionRejectMessageEP12NSDictionary called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector47receivedAutomaticInspectionConfigurationMessageEP12NSDictionary(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector47receivedAutomaticInspectionConfigurationMessageEP12NSDictionary called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector4stopEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector4stopEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector5startEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector5startEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspector9singletonEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspector9singletonEv called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspectorC1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspectorC1Ev called");
    return NULL;
}

void* _ZN9Inspector15RemoteInspectorC2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15RemoteInspectorC2Ev called");
    return NULL;
}

void* _ZN9Inspector15ScriptArguments11createEmptyEPN3JSC9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptArguments11createEmptyEPN3JSC9ExecStateE called");
    return NULL;
}

void* _ZN9Inspector15ScriptArguments24getFirstArgumentAsStringERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptArguments24getFirstArgumentAsStringERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector15ScriptArguments6createEPN3JSC9ExecStateERN3WTF6VectorIN10Deprecated11ScriptValueELm0ENS4_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptArguments6createEPN3JSC9ExecStateERN3WTF6VectorIN10Deprecated11ScriptValueELm0ENS4_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN9Inspector15ScriptArgumentsC1EPN3JSC9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptArgumentsC1EPN3JSC9ExecStateE called");
    return NULL;
}

void* _ZN9Inspector15ScriptArgumentsC1EPN3JSC9ExecStateERN3WTF6VectorIN10Deprecated11ScriptValueELm0ENS4_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptArgumentsC1EPN3JSC9ExecStateERN3WTF6VectorIN10Deprecated11ScriptValueELm0ENS4_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN9Inspector15ScriptArgumentsC2EPN3JSC9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptArgumentsC2EPN3JSC9ExecStateE called");
    return NULL;
}

void* _ZN9Inspector15ScriptArgumentsC2EPN3JSC9ExecStateERN3WTF6VectorIN10Deprecated11ScriptValueELm0ENS4_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptArgumentsC2EPN3JSC9ExecStateERN3WTF6VectorIN10Deprecated11ScriptValueELm0ENS4_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN9Inspector15ScriptArgumentsD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptArgumentsD1Ev called");
    return NULL;
}

void* _ZN9Inspector15ScriptArgumentsD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptArgumentsD2Ev called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallFrameC1ERKN3WTF6StringES4_mjj(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallFrameC1ERKN3WTF6StringES4_mjj called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallFrameC2ERKN3WTF6StringES4_mjj(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallFrameC2ERKN3WTF6StringES4_mjj called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallFrameD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallFrameD1Ev called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallFrameD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallFrameD2Ev called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallStack6appendERKNS_15ScriptCallFrameE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallStack6appendERKNS_15ScriptCallFrameE called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallStack6createERN3WTF6VectorINS_15ScriptCallFrameELm0ENS1_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallStack6createERN3WTF6VectorINS_15ScriptCallFrameELm0ENS1_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallStack6createEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallStack6createEv called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallStackC1ERN3WTF6VectorINS_15ScriptCallFrameELm0ENS1_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallStackC1ERN3WTF6VectorINS_15ScriptCallFrameELm0ENS1_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallStackC1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallStackC1Ev called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallStackC2ERN3WTF6VectorINS_15ScriptCallFrameELm0ENS1_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallStackC2ERN3WTF6VectorINS_15ScriptCallFrameELm0ENS1_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallStackC2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallStackC2Ev called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallStackD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallStackD1Ev called");
    return NULL;
}

void* _ZN9Inspector15ScriptCallStackD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector15ScriptCallStackD2Ev called");
    return NULL;
}

void* _ZN9Inspector16toInspectorValueERN3JSC9ExecStateENS0_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector16toInspectorValueERN3JSC9ExecStateENS0_7JSValueE called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher10getBooleanEPNS_15InspectorObjectERKN3WTF6StringEPb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher10getBooleanEPNS_15InspectorObjectERKN3WTF6StringEPb called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher10getIntegerEPNS_15InspectorObjectERKN3WTF6StringEPb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher10getIntegerEPNS_15InspectorObjectERKN3WTF6StringEPb called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher12CallbackBase11sendFailureERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher12CallbackBase11sendFailureERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher12CallbackBase11sendSuccessEON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher12CallbackBase11sendSuccessEON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher12CallbackBaseC1EON3WTF3RefIS0_EEl(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher12CallbackBaseC1EON3WTF3RefIS0_EEl called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher12CallbackBaseC2EON3WTF3RefIS0_EEl(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher12CallbackBaseC2EON3WTF3RefIS0_EEl called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher12sendResponseElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher12sendResponseElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher17sendPendingErrorsEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher17sendPendingErrorsEv called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher19reportProtocolErrorEN3WTF8OptionalIlEENS0_15CommonErrorCodeERKNS1_6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher19reportProtocolErrorEN3WTF8OptionalIlEENS0_15CommonErrorCodeERKNS1_6StringE called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher19reportProtocolErrorENS0_15CommonErrorCodeERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher19reportProtocolErrorENS0_15CommonErrorCodeERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher19reportProtocolErrorESt8optionalIlENS0_15CommonErrorCodeERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher19reportProtocolErrorESt8optionalIlENS0_15CommonErrorCodeERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher27registerDispatcherForDomainERKN3WTF6StringEPNS_29SupplementalBackendDispatcherE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher27registerDispatcherForDomainERKN3WTF6StringEPNS_29SupplementalBackendDispatcherE called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher6createEON3WTF3RefINS_14FrontendRouterEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher6createEON3WTF3RefINS_14FrontendRouterEEE called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher8dispatchERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher8dispatchERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher8getArrayEPNS_15InspectorObjectERKN3WTF6StringEPb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher8getArrayEPNS_15InspectorObjectERKN3WTF6StringEPb called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher8getValueEPNS_15InspectorObjectERKN3WTF6StringEPb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher8getValueEPNS_15InspectorObjectERKN3WTF6StringEPb called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher9getDoubleEPNS_15InspectorObjectERKN3WTF6StringEPb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher9getDoubleEPNS_15InspectorObjectERKN3WTF6StringEPb called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher9getObjectEPNS_15InspectorObjectERKN3WTF6StringEPb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher9getObjectEPNS_15InspectorObjectERKN3WTF6StringEPb called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcher9getStringEPNS_15InspectorObjectERKN3WTF6StringEPb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcher9getStringEPNS_15InspectorObjectERKN3WTF6StringEPb called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcherC1EON3WTF3RefINS_14FrontendRouterEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcherC1EON3WTF3RefINS_14FrontendRouterEEE called");
    return NULL;
}

void* _ZN9Inspector17BackendDispatcherC2EON3WTF3RefINS_14FrontendRouterEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17BackendDispatcherC2EON3WTF3RefINS_14FrontendRouterEEE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer11addListenerEPNS_19ScriptDebugListenerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer11addListenerEPNS_19ScriptDebugListenerE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer11handlePauseEPN3JSC14JSGlobalObjectENS1_8Debugger14ReasonForPauseE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer11handlePauseEPN3JSC14JSGlobalObjectENS1_8Debugger14ReasonForPauseE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer12sourceParsedEPN3JSC9ExecStateEPNS1_14SourceProviderEiRKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer12sourceParsedEPN3JSC9ExecStateEPNS1_14SourceProviderEiRKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer14removeListenerEPNS_19ScriptDebugListenerEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer14removeListenerEPNS_19ScriptDebugListenerEb called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer16dispatchDidPauseEPNS_19ScriptDebugListenerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer16dispatchDidPauseEPNS_19ScriptDebugListenerE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer19dispatchDidContinueEPNS_19ScriptDebugListenerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer19dispatchDidContinueEPNS_19ScriptDebugListenerE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer19handleBreakpointHitEPN3JSC14JSGlobalObjectERKNS1_10BreakpointE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer19handleBreakpointHitEPN3JSC14JSGlobalObjectERKNS1_10BreakpointE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer20setBreakpointActionsEmRKNS_16ScriptBreakpointE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer20setBreakpointActionsEmRKNS_16ScriptBreakpointE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer22clearBreakpointActionsEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer22clearBreakpointActionsEv called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer22dispatchDidParseSourceERKN3WTF7HashSetIPNS_19ScriptDebugListenerENS1_7PtrHashIS4_EENS1_10HashTraitsIS4_EEEEPN3JSC14SourceProviderEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer22dispatchDidParseSourceERKN3WTF7HashSetIPNS_19ScriptDebugListenerENS1_7PtrHashIS4_EENS1_10HashTraitsIS4_EEEEPN3JSC14SourceProviderEb called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer22exceptionOrCaughtValueEPN3JSC9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer22exceptionOrCaughtValueEPN3JSC9ExecStateE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer23getActionsForBreakpointEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer23getActionsForBreakpointEm called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer23removeBreakpointActionsEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer23removeBreakpointActionsEm called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer24evaluateBreakpointActionERKNS_22ScriptBreakpointActionE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer24evaluateBreakpointActionERKNS_22ScriptBreakpointActionE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer27dispatchBreakpointActionLogEPN3JSC9ExecStateERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer27dispatchBreakpointActionLogEPN3JSC9ExecStateERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer27dispatchFailedToParseSourceERKN3WTF7HashSetIPNS_19ScriptDebugListenerENS1_7PtrHashIS4_EENS1_10HashTraitsIS4_EEEEPN3JSC14SourceProviderEiRKNS1_6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer27dispatchFailedToParseSourceERKN3WTF7HashSetIPNS_19ScriptDebugListenerENS1_7PtrHashIS4_EENS1_10HashTraitsIS4_EEEEPN3JSC14SourceProviderEiRKNS1_6StringE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer27dispatchFunctionToListenersEMS0_FvPNS_19ScriptDebugListenerEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer27dispatchFunctionToListenersEMS0_FvPNS_19ScriptDebugListenerEE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer27dispatchFunctionToListenersERKN3WTF7HashSetIPNS_19ScriptDebugListenerENS1_7PtrHashIS4_EENS1_10HashTraitsIS4_EEEEMS0_FvS4_E(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer27dispatchFunctionToListenersERKN3WTF7HashSetIPNS_19ScriptDebugListenerENS1_7PtrHashIS4_EENS1_10HashTraitsIS4_EEEEMS0_FvS4_E called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer29dispatchBreakpointActionProbeEPN3JSC9ExecStateERKNS_22ScriptBreakpointActionENS1_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer29dispatchBreakpointActionProbeEPN3JSC9ExecStateERKNS_22ScriptBreakpointActionENS1_7JSValueE called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer29dispatchBreakpointActionSoundEPN3JSC9ExecStateEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer29dispatchBreakpointActionSoundEPN3JSC9ExecStateEi called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServer34notifyDoneProcessingDebuggerEventsEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServer34notifyDoneProcessingDebuggerEventsEv called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServerC2ERN3JSC2VME(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServerC2ERN3JSC2VME called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServerD0Ev called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServerD1Ev called");
    return NULL;
}

void* _ZN9Inspector17ScriptDebugServerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector17ScriptDebugServerD2Ev called");
    return NULL;
}

void* _ZN9Inspector18IdentifiersFactory16createIdentifierEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18IdentifiersFactory16createIdentifierEv called");
    return NULL;
}

void* _ZN9Inspector18IdentifiersFactory20addProcessIdPrefixToERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18IdentifiersFactory20addProcessIdPrefixToERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector18IdentifiersFactory9requestIdEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18IdentifiersFactory9requestIdEm called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptBase12makeEvalCallERN3WTF6StringERN10Deprecated18ScriptFunctionCallEPNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNS8_9OptOutputIbEEPNSD_IiEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptBase12makeEvalCallERN3WTF6StringERN10Deprecated18ScriptFunctionCallEPNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNS8_9OptOutputIbEEPNSD_IiEE called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptBase8makeCallERN10Deprecated18ScriptFunctionCallEPN3WTF6RefPtrINS_14InspectorValueEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptBase8makeCallERN10Deprecated18ScriptFunctionCallEPN3WTF6RefPtrINS_14InspectorValueEEE called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptBaseC1ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptBaseC1ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptBaseC1ERKN3WTF6StringEN10Deprecated12ScriptObjectEPNS_20InspectorEnvironmentE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptBaseC1ERKN3WTF6StringEN10Deprecated12ScriptObjectEPNS_20InspectorEnvironmentE called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptBaseC2ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptBaseC2ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptBaseC2ERKN3WTF6StringEN10Deprecated12ScriptObjectEPNS_20InspectorEnvironmentE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptBaseC2ERKN3WTF6StringEN10Deprecated12ScriptObjectEPNS_20InspectorEnvironmentE called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptBaseD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptBaseD0Ev called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptBaseD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptBaseD1Ev called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptBaseD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptBaseD2Ev called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptHost16clearAllWrappersEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptHost16clearAllWrappersEv called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptHost7wrapperEPN3JSC9ExecStateEPNS1_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptHost7wrapperEPN3JSC9ExecStateEPNS1_14JSGlobalObjectE called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptHostD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptHostD0Ev called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptHostD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptHostD1Ev called");
    return NULL;
}

void* _ZN9Inspector18InjectedScriptHostD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InjectedScriptHostD2Ev called");
    return NULL;
}

void* _ZN9Inspector18InspectorArrayBase7asArrayERN3WTF6RefPtrINS_14InspectorArrayEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorArrayBase7asArrayERN3WTF6RefPtrINS_14InspectorArrayEEE called");
    return NULL;
}

void* _ZN9Inspector18InspectorArrayBaseC1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorArrayBaseC1Ev called");
    return NULL;
}

void* _ZN9Inspector18InspectorArrayBaseC2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorArrayBaseC2Ev called");
    return NULL;
}

void* _ZN9Inspector18InspectorArrayBaseD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorArrayBaseD0Ev called");
    return NULL;
}

void* _ZN9Inspector18InspectorArrayBaseD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorArrayBaseD1Ev called");
    return NULL;
}

void* _ZN9Inspector18InspectorArrayBaseD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorArrayBaseD2Ev called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent10getPreviewERN3WTF6StringEiPNS_8Protocol9OptOutputIS2_EERNS1_6RefPtrINS4_8Debugger15FunctionDetailsEEERNS8_INS4_7Runtime13ObjectPreviewEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent10getPreviewERN3WTF6StringEiPNS_8Protocol9OptOutputIS2_EERNS1_6RefPtrINS4_8Debugger15FunctionDetailsEEERNS8_INS4_7Runtime13ObjectPreviewEEE called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent12stopTrackingERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent12stopTrackingERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent13startTrackingERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent13startTrackingERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent15getRemoteObjectERN3WTF6StringEiPKS2_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent15getRemoteObjectERN3WTF6StringEiPKS2_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEE called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent17didGarbageCollectEN3JSC15CollectionScopeE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent17didGarbageCollectEN3JSC15CollectionScopeE called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent18clearHeapSnapshotsEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent18clearHeapSnapshotsEv called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent18willGarbageCollectEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent18willGarbageCollectEv called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent27didCreateFrontendAndBackendEPNS_14FrontendRouterEPNS_17BackendDispatcherE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent27didCreateFrontendAndBackendEPNS_14FrontendRouterEPNS_17BackendDispatcherE called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent27nodeForHeapObjectIdentifierERN3WTF6StringEj(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent27nodeForHeapObjectIdentifierERN3WTF6StringEj called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent29willDestroyFrontendAndBackendENS_16DisconnectReasonE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent29willDestroyFrontendAndBackendENS_16DisconnectReasonE called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent2gcERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent2gcERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent6enableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent6enableERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent7disableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent7disableERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgent8snapshotERN3WTF6StringEPdPS2_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgent8snapshotERN3WTF6StringEPdPS2_ called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgentC1ERNS_12AgentContextE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgentC1ERNS_12AgentContextE called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgentC2ERNS_12AgentContextE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgentC2ERNS_12AgentContextE called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgentD0Ev called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgentD1Ev called");
    return NULL;
}

void* _ZN9Inspector18InspectorHeapAgentD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector18InspectorHeapAgentD2Ev called");
    return NULL;
}

void* _ZN9Inspector19InspectorObjectBase13openAccessorsEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector19InspectorObjectBase13openAccessorsEv called");
    return NULL;
}

void* _ZN9Inspector19InspectorObjectBase6removeERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector19InspectorObjectBase6removeERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector19InspectorObjectBase8asObjectERN3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector19InspectorObjectBase8asObjectERN3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector19InspectorObjectBaseC1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector19InspectorObjectBaseC1Ev called");
    return NULL;
}

void* _ZN9Inspector19InspectorObjectBaseC2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector19InspectorObjectBaseC2Ev called");
    return NULL;
}

void* _ZN9Inspector19InspectorObjectBaseD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector19InspectorObjectBaseD0Ev called");
    return NULL;
}

void* _ZN9Inspector19InspectorObjectBaseD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector19InspectorObjectBaseD1Ev called");
    return NULL;
}

void* _ZN9Inspector19InspectorObjectBaseD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector19InspectorObjectBaseD2Ev called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher12setStyleTextElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher12setStyleTextElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher13getStyleSheetElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher13getStyleSheetElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher15setRuleSelectorElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher15setRuleSelectorElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher16createStyleSheetElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher16createStyleSheetElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher16forcePseudoStateElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher16forcePseudoStateElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher17getAllStyleSheetsElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher17getAllStyleSheetsElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher17getStyleSheetTextElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher17getStyleSheetTextElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher17setStyleSheetTextElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher17setStyleSheetTextElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher22getInlineStylesForNodeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher22getInlineStylesForNodeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher22getNamedFlowCollectionElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher22getNamedFlowCollectionElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher23getComputedStyleForNodeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher23getComputedStyleForNodeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher23getMatchedStylesForNodeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher23getMatchedStylesForNodeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher25getSupportedCSSPropertiesElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher25getSupportedCSSPropertiesElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher33getSupportedSystemFontFamilyNamesElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher33getSupportedSystemFontFamilyNamesElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher6createERNS_17BackendDispatcherEPNS_27CSSBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher6createERNS_17BackendDispatcherEPNS_27CSSBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher7addRuleElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher7addRuleElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcherC1ERNS_17BackendDispatcherEPNS_27CSSBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcherC1ERNS_17BackendDispatcherEPNS_27CSSBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector20CSSBackendDispatcherC2ERNS_17BackendDispatcherEPNS_27CSSBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20CSSBackendDispatcherC2ERNS_17BackendDispatcherEPNS_27CSSBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher10removeNodeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher10removeNodeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher11getDocumentElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher11getDocumentElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher11requestNodeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher11requestNodeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher11resolveNodeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher11resolveNodeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher11setNodeNameElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher11setNodeNameElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher12getOuterHTMLElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher12getOuterHTMLElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher12setNodeValueElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher12setNodeValueElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher12setOuterHTMLElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher12setOuterHTMLElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher13getAttributesElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher13getAttributesElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher13hideHighlightElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher13hideHighlightElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher13highlightNodeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher13highlightNodeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher13highlightQuadElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher13highlightQuadElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher13highlightRectElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher13highlightRectElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher13performSearchElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher13performSearchElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher13querySelectorElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher13querySelectorElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher14highlightFrameElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher14highlightFrameElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher15removeAttributeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher15removeAttributeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher16getSearchResultsElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher16getSearchResultsElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher16querySelectorAllElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher16querySelectorAllElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher17highlightSelectorElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher17highlightSelectorElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher17markUndoableStateElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher17markUndoableStateElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher17requestChildNodesElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher17requestChildNodesElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher17setAttributeValueElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher17setAttributeValueElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher19setAttributesAsTextElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher19setAttributesAsTextElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher20discardSearchResultsElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher20discardSearchResultsElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher21releaseBackendNodeIdsElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher21releaseBackendNodeIdsElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher21setInspectModeEnabledElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher21setInspectModeEnabledElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher24getEventListenersForNodeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher24getEventListenersForNodeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher24pushNodeByPathToFrontendElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher24pushNodeByPathToFrontendElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher29pushNodeByBackendIdToFrontendElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher29pushNodeByBackendIdToFrontendElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher33getAccessibilityPropertiesForNodeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher33getAccessibilityPropertiesForNodeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher4redoElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher4redoElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher4undoElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher4undoElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher5focusElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher5focusElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher6createERNS_17BackendDispatcherEPNS_27DOMBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher6createERNS_17BackendDispatcherEPNS_27DOMBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher6moveToElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher6moveToElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcherC1ERNS_17BackendDispatcherEPNS_27DOMBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcherC1ERNS_17BackendDispatcherEPNS_27DOMBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector20DOMBackendDispatcherC2ERNS_17BackendDispatcherEPNS_27DOMBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20DOMBackendDispatcherC2ERNS_17BackendDispatcherEPNS_27DOMBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector20InjectedScriptModule14ensureInjectedEPNS_21InjectedScriptManagerEPN3JSC9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20InjectedScriptModule14ensureInjectedEPNS_21InjectedScriptManagerEPN3JSC9ExecStateE called");
    return NULL;
}

void* _ZN9Inspector20InjectedScriptModule14ensureInjectedEPNS_21InjectedScriptManagerERKNS_14InjectedScriptE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20InjectedScriptModule14ensureInjectedEPNS_21InjectedScriptManagerERKNS_14InjectedScriptE called");
    return NULL;
}

void* _ZN9Inspector20InjectedScriptModuleC2ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20InjectedScriptModuleC2ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector20InjectedScriptModuleD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20InjectedScriptModuleD0Ev called");
    return NULL;
}

void* _ZN9Inspector20InjectedScriptModuleD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20InjectedScriptModuleD1Ev called");
    return NULL;
}

void* _ZN9Inspector20InjectedScriptModuleD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector20InjectedScriptModuleD2Ev called");
    return NULL;
}

void* _ZN9Inspector21CSSFrontendDispatcher15styleSheetAddedEN3WTF6RefPtrINS_8Protocol3CSS19CSSStyleSheetHeaderEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21CSSFrontendDispatcher15styleSheetAddedEN3WTF6RefPtrINS_8Protocol3CSS19CSSStyleSheetHeaderEEE called");
    return NULL;
}

void* _ZN9Inspector21CSSFrontendDispatcher16namedFlowCreatedEN3WTF6RefPtrINS_8Protocol3CSS9NamedFlowEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21CSSFrontendDispatcher16namedFlowCreatedEN3WTF6RefPtrINS_8Protocol3CSS9NamedFlowEEE called");
    return NULL;
}

void* _ZN9Inspector21CSSFrontendDispatcher16namedFlowRemovedEiRKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21CSSFrontendDispatcher16namedFlowRemovedEiRKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21CSSFrontendDispatcher17styleSheetChangedERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21CSSFrontendDispatcher17styleSheetChangedERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21CSSFrontendDispatcher17styleSheetRemovedERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21CSSFrontendDispatcher17styleSheetRemovedERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21CSSFrontendDispatcher20regionOversetChangedEN3WTF6RefPtrINS_8Protocol3CSS9NamedFlowEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21CSSFrontendDispatcher20regionOversetChangedEN3WTF6RefPtrINS_8Protocol3CSS9NamedFlowEEE called");
    return NULL;
}

void* _ZN9Inspector21CSSFrontendDispatcher23mediaQueryResultChangedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21CSSFrontendDispatcher23mediaQueryResultChangedEv called");
    return NULL;
}

void* _ZN9Inspector21CSSFrontendDispatcher33registeredNamedFlowContentElementEiRKN3WTF6StringEii(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21CSSFrontendDispatcher33registeredNamedFlowContentElementEiRKN3WTF6StringEii called");
    return NULL;
}

void* _ZN9Inspector21CSSFrontendDispatcher35unregisteredNamedFlowContentElementEiRKN3WTF6StringEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21CSSFrontendDispatcher35unregisteredNamedFlowContentElementEiRKN3WTF6StringEi called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher13setChildNodesEiN3WTF6RefPtrINS_8Protocol5ArrayINS3_3DOM4NodeEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher13setChildNodesEiN3WTF6RefPtrINS_8Protocol5ArrayINS3_3DOM4NodeEEEEE called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher15documentUpdatedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher15documentUpdatedEv called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher16attributeRemovedEiRKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher16attributeRemovedEiRKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher16childNodeRemovedEii(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher16childNodeRemovedEii called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher16shadowRootPoppedEii(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher16shadowRootPoppedEii called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher16shadowRootPushedEiN3WTF6RefPtrINS_8Protocol3DOM4NodeEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher16shadowRootPushedEiN3WTF6RefPtrINS_8Protocol3DOM4NodeEEE called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher17attributeModifiedEiRKN3WTF6StringES4_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher17attributeModifiedEiRKN3WTF6StringES4_ called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher17childNodeInsertedEiiN3WTF6RefPtrINS_8Protocol3DOM4NodeEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher17childNodeInsertedEiiN3WTF6RefPtrINS_8Protocol3DOM4NodeEEE called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher18pseudoElementAddedEiN3WTF6RefPtrINS_8Protocol3DOM4NodeEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher18pseudoElementAddedEiN3WTF6RefPtrINS_8Protocol3DOM4NodeEEE called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher20pseudoElementRemovedEii(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher20pseudoElementRemovedEii called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher21characterDataModifiedEiRKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher21characterDataModifiedEiRKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher21childNodeCountUpdatedEii(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher21childNodeCountUpdatedEii called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher22inlineStyleInvalidatedEN3WTF6RefPtrINS_8Protocol5ArrayIiEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher22inlineStyleInvalidatedEN3WTF6RefPtrINS_8Protocol5ArrayIiEEEE called");
    return NULL;
}

void* _ZN9Inspector21DOMFrontendDispatcher25customElementStateChangedEiNS_8Protocol3DOM18CustomElementStateE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21DOMFrontendDispatcher25customElementStateChangedEiNS_8Protocol3DOM18CustomElementStateE called");
    return NULL;
}

void* _ZN9Inspector21HeapBackendDispatcher10getPreviewElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21HeapBackendDispatcher10getPreviewElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21HeapBackendDispatcher12stopTrackingElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21HeapBackendDispatcher12stopTrackingElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21HeapBackendDispatcher13startTrackingElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21HeapBackendDispatcher13startTrackingElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21HeapBackendDispatcher15getRemoteObjectElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21HeapBackendDispatcher15getRemoteObjectElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21HeapBackendDispatcher2gcElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21HeapBackendDispatcher2gcElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21HeapBackendDispatcher6createERNS_17BackendDispatcherEPNS_28HeapBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21HeapBackendDispatcher6createERNS_17BackendDispatcherEPNS_28HeapBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector21HeapBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21HeapBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21HeapBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21HeapBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21HeapBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21HeapBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21HeapBackendDispatcher8snapshotElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21HeapBackendDispatcher8snapshotElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21HeapBackendDispatcherC1ERNS_17BackendDispatcherEPNS_28HeapBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21HeapBackendDispatcherC1ERNS_17BackendDispatcherEPNS_28HeapBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector21HeapBackendDispatcherC2ERNS_17BackendDispatcherEPNS_28HeapBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21HeapBackendDispatcherC2ERNS_17BackendDispatcherEPNS_28HeapBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManager10disconnectEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManager10disconnectEv called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManager17injectedScriptForEPN3JSC9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManager17injectedScriptForEPN3JSC9ExecStateE called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManager18injectedScriptHostEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManager18injectedScriptHostEv called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManager18releaseObjectGroupERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManager18releaseObjectGroupERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManager19clearExceptionValueEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManager19clearExceptionValueEv called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManager19injectedScriptForIdEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManager19injectedScriptForIdEi called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManager19injectedScriptIdForEPN3JSC9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManager19injectedScriptIdForEPN3JSC9ExecStateE called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManager20createInjectedScriptERKN3WTF6StringEPN3JSC9ExecStateEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManager20createInjectedScriptERKN3WTF6StringEPN3JSC9ExecStateEi called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManager20injectedScriptSourceEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManager20injectedScriptSourceEv called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManager22discardInjectedScriptsEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManager22discardInjectedScriptsEv called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManager23didCreateInjectedScriptERKNS_14InjectedScriptE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManager23didCreateInjectedScriptERKNS_14InjectedScriptE called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManager25injectedScriptForObjectIdERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManager25injectedScriptForObjectIdERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManagerC1ERNS_20InspectorEnvironmentEN3WTF10PassRefPtrINS_18InjectedScriptHostEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManagerC1ERNS_20InspectorEnvironmentEN3WTF10PassRefPtrINS_18InjectedScriptHostEEE called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManagerC2ERNS_20InspectorEnvironmentEN3WTF10PassRefPtrINS_18InjectedScriptHostEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManagerC2ERNS_20InspectorEnvironmentEN3WTF10PassRefPtrINS_18InjectedScriptHostEEE called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManagerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManagerD0Ev called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManagerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManagerD1Ev called");
    return NULL;
}

void* _ZN9Inspector21InjectedScriptManagerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InjectedScriptManagerD2Ev called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent10stopTimingERKN3WTF6StringENS1_10PassRefPtrINS_15ScriptCallStackEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent10stopTimingERKN3WTF6StringENS1_10PassRefPtrINS_15ScriptCallStackEEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent11startTimingERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent11startTimingERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent13clearMessagesERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent13clearMessagesERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent13discardValuesEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent13discardValuesEv called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent16takeHeapSnapshotERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent16takeHeapSnapshotERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent17addConsoleMessageENSt3__110unique_ptrINS_14ConsoleMessageENS1_14default_deleteIS3_EEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent17addConsoleMessageENSt3__110unique_ptrINS_14ConsoleMessageENS1_14default_deleteIS3_EEEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent19addMessageToConsoleENSt3__110unique_ptrINS_14ConsoleMessageENS1_14default_deleteIS3_EEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent19addMessageToConsoleENSt3__110unique_ptrINS_14ConsoleMessageENS1_14default_deleteIS3_EEEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent27didCreateFrontendAndBackendEPNS_14FrontendRouterEPNS_17BackendDispatcherE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent27didCreateFrontendAndBackendEPNS_14FrontendRouterEPNS_17BackendDispatcherE called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent29willDestroyFrontendAndBackendENS_16DisconnectReasonE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent29willDestroyFrontendAndBackendENS_16DisconnectReasonE called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent5countEPN3JSC9ExecStateEN3WTF10PassRefPtrINS_15ScriptArgumentsEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent5countEPN3JSC9ExecStateEN3WTF10PassRefPtrINS_15ScriptArgumentsEEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent5resetEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent5resetEv called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent6enableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent6enableERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgent7disableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgent7disableERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgentC2ERNS_12AgentContextEPNS_18InspectorHeapAgentE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgentC2ERNS_12AgentContextEPNS_18InspectorHeapAgentE called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgentD0Ev called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgentD1Ev called");
    return NULL;
}

void* _ZN9Inspector21InspectorConsoleAgentD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorConsoleAgentD2Ev called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent10saveResultERN3WTF6StringERKNS_15InspectorObjectEPKiPNS_8Protocol9OptOutputIiEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent10saveResultERN3WTF6StringERKNS_15InspectorObjectEPKiPNS_8Protocol9OptOutputIiEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent13getPropertiesERN3WTF6StringERKS2_PKbS7_RNS1_6RefPtrINS_8Protocol5ArrayINS9_7Runtime18PropertyDescriptorEEEEERNS8_INSA_INSB_26InternalPropertyDescriptorEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent13getPropertiesERN3WTF6StringERKS2_PKbS7_RNS1_6RefPtrINS_8Protocol5ArrayINS9_7Runtime18PropertyDescriptorEEEEERNS8_INSA_INSB_26InternalPropertyDescriptorEEEEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent13releaseObjectERN3WTF6StringERKS2_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent13releaseObjectERN3WTF6StringERKS2_ called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent14callFunctionOnERN3WTF6StringERKS2_S5_PKNS_14InspectorArrayEPKbSA_SA_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNSC_9OptOutputIbEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent14callFunctionOnERN3WTF6StringERKS2_S5_PKNS_14InspectorArrayEPKbSA_SA_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNSC_9OptOutputIbEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent14getBasicBlocksERN3WTF6StringERKS2_RNS1_6RefPtrINS_8Protocol5ArrayINS7_7Runtime10BasicBlockEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent14getBasicBlocksERN3WTF6StringERKS2_RNS1_6RefPtrINS_8Protocol5ArrayINS7_7Runtime10BasicBlockEEEEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent18enableTypeProfilerERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent18enableTypeProfilerERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent18releaseObjectGroupERN3WTF6StringERKS2_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent18releaseObjectGroupERN3WTF6StringERKS2_ called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent19disableTypeProfilerERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent19disableTypeProfilerERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent20getCollectionEntriesERN3WTF6StringERKS2_PS4_PKiS8_RNS1_6RefPtrINS_8Protocol5ArrayINSA_7Runtime15CollectionEntryEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent20getCollectionEntriesERN3WTF6StringERKS2_PS4_PKiS8_RNS1_6RefPtrINS_8Protocol5ArrayINSA_7Runtime15CollectionEntryEEEEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent24getDisplayablePropertiesERN3WTF6StringERKS2_PKbRNS1_6RefPtrINS_8Protocol5ArrayINS9_7Runtime18PropertyDescriptorEEEEERNS8_INSA_INSB_26InternalPropertyDescriptorEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent24getDisplayablePropertiesERN3WTF6StringERKS2_PKbRNS1_6RefPtrINS_8Protocol5ArrayINS9_7Runtime18PropertyDescriptorEEEEERNS8_INSA_INSB_26InternalPropertyDescriptorEEEEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent25enableControlFlowProfilerERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent25enableControlFlowProfilerERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent26disableControlFlowProfilerERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent26disableControlFlowProfilerERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent27setTypeProfilerEnabledStateEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent27setTypeProfilerEnabledStateEb called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent29willDestroyFrontendAndBackendENS_16DisconnectReasonE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent29willDestroyFrontendAndBackendENS_16DisconnectReasonE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent34setControlFlowProfilerEnabledStateEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent34setControlFlowProfilerEnabledStateEb called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent36getRuntimeTypesForVariablesAtOffsetsERN3WTF6StringERKNS_14InspectorArrayERNS1_6RefPtrINS_8Protocol5ArrayINS8_7Runtime15TypeDescriptionEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent36getRuntimeTypesForVariablesAtOffsetsERN3WTF6StringERKNS_14InspectorArrayERNS1_6RefPtrINS_8Protocol5ArrayINS8_7Runtime15TypeDescriptionEEEEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent5parseERN3WTF6StringERKS2_PNS_8Protocol7Runtime15SyntaxErrorTypeEPNS6_9OptOutputIS2_EERNS1_6RefPtrINS7_10ErrorRangeEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent5parseERN3WTF6StringERKS2_PNS_8Protocol7Runtime15SyntaxErrorTypeEPNS6_9OptOutputIS2_EERNS1_6RefPtrINS7_10ErrorRangeEEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgent8evaluateERN3WTF6StringERKS2_PS4_PKbS8_PKiS8_S8_S8_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNSC_9OptOutputIbEEPNSH_IiEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgent8evaluateERN3WTF6StringERKS2_PS4_PKbS8_PKiS8_S8_S8_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNSC_9OptOutputIbEEPNSH_IiEE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgentC2ERNS_12AgentContextE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgentC2ERNS_12AgentContextE called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgentD0Ev called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgentD1Ev called");
    return NULL;
}

void* _ZN9Inspector21InspectorRuntimeAgentD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21InspectorRuntimeAgentD2Ev called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher10getCookiesElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher10getCookiesElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher12deleteCookieElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher12deleteCookieElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher12snapshotNodeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher12snapshotNodeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher12snapshotRectElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher12snapshotRectElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher15getResourceTreeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher15getResourceTreeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher16searchInResourceElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher16searchInResourceElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher16setEmulatedMediaElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher16setEmulatedMediaElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher17searchInResourcesElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher17searchInResourcesElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher17setShowPaintRectsElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher17setShowPaintRectsElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher18getResourceContentElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher18getResourceContentElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher25addScriptToEvaluateOnLoadElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher25addScriptToEvaluateOnLoadElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher28getCompositingBordersVisibleElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher28getCompositingBordersVisibleElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher28removeScriptToEvaluateOnLoadElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher28removeScriptToEvaluateOnLoadElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher28setCompositingBordersVisibleElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher28setCompositingBordersVisibleElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher6createERNS_17BackendDispatcherEPNS_28PageBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher6createERNS_17BackendDispatcherEPNS_28PageBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher6reloadElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher6reloadElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher7archiveElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher7archiveElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcher8navigateElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcher8navigateElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcherC1ERNS_17BackendDispatcherEPNS_28PageBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcherC1ERNS_17BackendDispatcherEPNS_28PageBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector21PageBackendDispatcherC2ERNS_17BackendDispatcherEPNS_28PageBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21PageBackendDispatcherC2ERNS_17BackendDispatcherEPNS_28PageBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector21createScriptArgumentsEPN3JSC9ExecStateEj(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21createScriptArgumentsEPN3JSC9ExecStateEj called");
    return NULL;
}

void* _ZN9Inspector21createScriptCallStackEPN3JSC9ExecStateEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector21createScriptCallStackEPN3JSC9ExecStateEm called");
    return NULL;
}

void* _ZN9Inspector22ContentSearchUtilities11lineEndingsERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22ContentSearchUtilities11lineEndingsERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22ContentSearchUtilities17createSearchRegexERKN3WTF6StringEbb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22ContentSearchUtilities17createSearchRegexERKN3WTF6StringEbb called");
    return NULL;
}

void* _ZN9Inspector22ContentSearchUtilities19searchInTextByLinesERKN3WTF6StringES4_bb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22ContentSearchUtilities19searchInTextByLinesERKN3WTF6StringES4_bb called");
    return NULL;
}

void* _ZN9Inspector22ContentSearchUtilities22textPositionFromOffsetEmRKN3WTF6VectorImLm0ENS1_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22ContentSearchUtilities22textPositionFromOffsetEmRKN3WTF6VectorImLm0ENS1_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN9Inspector22ContentSearchUtilities26findStylesheetSourceMapURLERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22ContentSearchUtilities26findStylesheetSourceMapURLERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22ContentSearchUtilities29countRegularExpressionMatchesERKN3JSC4Yarr17RegularExpressionERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22ContentSearchUtilities29countRegularExpressionMatchesERKN3JSC4Yarr17RegularExpressionERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22HeapFrontendDispatcher13trackingStartEdRKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22HeapFrontendDispatcher13trackingStartEdRKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22HeapFrontendDispatcher16garbageCollectedEN3WTF6RefPtrINS_8Protocol4Heap17GarbageCollectionEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22HeapFrontendDispatcher16garbageCollectedEN3WTF6RefPtrINS_8Protocol4Heap17GarbageCollectionEEE called");
    return NULL;
}

void* _ZN9Inspector22HeapFrontendDispatcher16trackingCompleteEdRKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22HeapFrontendDispatcher16trackingCompleteEdRKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent11didContinueEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent11didContinueEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent12assertPausedERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent12assertPausedERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent12breakProgramENS_26DebuggerFrontendDispatcher6ReasonEON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent12breakProgramENS_26DebuggerFrontendDispatcher6ReasonEON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent13didBecomeIdleEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent13didBecomeIdleEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent13setBreakpointERN3JSC10BreakpointERb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent13setBreakpointERN3JSC10BreakpointERb called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent13setBreakpointERN3WTF6StringERKNS_15InspectorObjectEPS5_PS2_RNS1_6RefPtrINS_8Protocol8Debugger8LocationEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent13setBreakpointERN3WTF6StringERKNS_15InspectorObjectEPS5_PS2_RNS1_6RefPtrINS_8Protocol8Debugger8LocationEEE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent14didParseSourceEmRKNS_19ScriptDebugListener6ScriptE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent14didParseSourceEmRKNS_19ScriptDebugListener6ScriptE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent15getScriptSourceERN3WTF6StringERKS2_PS2_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent15getScriptSourceERN3WTF6StringERKS2_PS2_ called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent15searchInContentERN3WTF6StringERKS2_S5_PKbS7_RNS1_6RefPtrINS_8Protocol5ArrayINS9_12GenericTypes11SearchMatchEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent15searchInContentERN3WTF6StringERKS2_S5_PKbS7_RNS1_6RefPtrINS_8Protocol5ArrayINS9_12GenericTypes11SearchMatchEEEEE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent16didSetBreakpointERKN3JSC10BreakpointERKN3WTF6StringERKNS_16ScriptBreakpointE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent16didSetBreakpointERKN3JSC10BreakpointERKN3WTF6StringERKNS_16ScriptBreakpointE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent16removeBreakpointERN3WTF6StringERKS2_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent16removeBreakpointERN3WTF6StringERKS2_ called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent17clearBreakDetailsEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent17clearBreakDetailsEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent17currentCallFramesERKNS_14InjectedScriptE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent17currentCallFramesERKNS_14InjectedScriptE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent17resolveBreakpointERKNS_19ScriptDebugListener6ScriptERN3JSC10BreakpointE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent17resolveBreakpointERKNS_19ScriptDebugListener6ScriptERN3JSC10BreakpointE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent17setOverlayMessageERN3WTF6StringEPKS2_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent17setOverlayMessageERN3WTF6StringEPKS2_ called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent18continueToLocationERN3WTF6StringERKNS_15InspectorObjectE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent18continueToLocationERN3WTF6StringERKNS_15InspectorObjectE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent18didCancelAsyncCallEii(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent18didCancelAsyncCallEii called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent18getFunctionDetailsERN3WTF6StringERKS2_RNS1_6RefPtrINS_8Protocol8Debugger15FunctionDetailsEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent18getFunctionDetailsERN3WTF6StringERKS2_RNS1_6RefPtrINS_8Protocol8Debugger15FunctionDetailsEEE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent18setBreakpointByUrlERN3WTF6StringEiPKS2_S5_PKiPKNS_15InspectorObjectEPS2_RNS1_6RefPtrINS_8Protocol5ArrayINSD_8Debugger8LocationEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent18setBreakpointByUrlERN3WTF6StringEiPKS2_S5_PKiPKNS_15InspectorObjectEPS2_RNS1_6RefPtrINS_8Protocol5ArrayINSD_8Debugger8LocationEEEEE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent19clearExceptionValueEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent19clearExceptionValueEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent19evaluateOnCallFrameERN3WTF6StringERKS2_S5_PS4_PKbS8_S8_S8_S8_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNSA_9OptOutputIbEEPNSF_IiEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent19evaluateOnCallFrameERN3WTF6StringERKS2_S5_PS4_PKbS8_S8_S8_S8_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNSA_9OptOutputIbEEPNSF_IiEE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent19failedToParseSourceERKN3WTF6StringES4_iiS4_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent19failedToParseSourceERKN3WTF6StringES4_iiS4_ called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent19handleConsoleAssertERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent19handleConsoleAssertERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent19registerIdleHandlerEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent19registerIdleHandlerEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent20didClearGlobalObjectEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent20didClearGlobalObjectEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent20didDispatchAsyncCallEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent20didDispatchAsyncCallEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent20didScheduleAsyncCallEPN3JSC9ExecStateEiib(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent20didScheduleAsyncCallEPN3JSC9ExecStateEiib called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent20setBreakpointsActiveERN3WTF6StringEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent20setBreakpointsActiveERN3WTF6StringEb called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent20setPauseOnAssertionsERN3WTF6StringEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent20setPauseOnAssertionsERN3WTF6StringEb called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent20setPauseOnExceptionsERN3WTF6StringERKS2_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent20setPauseOnExceptionsERN3WTF6StringERKS2_ called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent20setSuppressAllPausesEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent20setSuppressAllPausesEb called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent21breakpointActionProbeERN3JSC9ExecStateERKNS_22ScriptBreakpointActionEjjNS1_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent21breakpointActionProbeERN3JSC9ExecStateERKNS_22ScriptBreakpointActionEjjNS1_7JSValueE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent21breakpointActionSoundEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent21breakpointActionSoundEi called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent21sourceMapURLForScriptERKNS_19ScriptDebugListener6ScriptE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent21sourceMapURLForScriptERKNS_19ScriptDebugListener6ScriptE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent21willDispatchAsyncCallEii(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent21willDispatchAsyncCallEii called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent23setAsyncStackTraceDepthERN3WTF6StringEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent23setAsyncStackTraceDepthERN3WTF6StringEi called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent24clearAsyncStackTraceDataEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent24clearAsyncStackTraceDataEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent24continueUntilNextRunLoopERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent24continueUntilNextRunLoopERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent24willStepAndMayBecomeIdleEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent24willStepAndMayBecomeIdleEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent25buildExceptionPauseReasonEN3JSC7JSValueERKNS_14InjectedScriptE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent25buildExceptionPauseReasonEN3JSC7JSValueERKNS_14InjectedScriptE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent26buildBreakpointPauseReasonEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent26buildBreakpointPauseReasonEm called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent26cancelPauseOnNextStatementEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent26cancelPauseOnNextStatementEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent27didCreateFrontendAndBackendEPNS_14FrontendRouterEPNS_17BackendDispatcherE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent27didCreateFrontendAndBackendEPNS_14FrontendRouterEPNS_17BackendDispatcherE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent27scriptExecutionBlockedByCSPERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent27scriptExecutionBlockedByCSPERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent28clearDebuggerBreakpointStateEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent28clearDebuggerBreakpointStateEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent28schedulePauseOnNextStatementENS_26DebuggerFrontendDispatcher6ReasonEON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent28schedulePauseOnNextStatementENS_26DebuggerFrontendDispatcher6ReasonEON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent29breakpointActionsFromProtocolERN3WTF6StringERNS1_6RefPtrINS_14InspectorArrayEEEPNS1_6VectorINS_22ScriptBreakpointActionELm0ENS1_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent29breakpointActionsFromProtocolERN3WTF6StringERNS1_6RefPtrINS_14InspectorArrayEEEPNS1_6VectorINS_22ScriptBreakpointActionELm0ENS1_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent29clearInspectorBreakpointStateEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent29clearInspectorBreakpointStateEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent29willDestroyFrontendAndBackendENS_16DisconnectReasonE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent29willDestroyFrontendAndBackendENS_16DisconnectReasonE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent5pauseERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent5pauseERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent6enableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent6enableERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent6enableEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent6enableEv called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent6resumeERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent6resumeERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent7disableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent7disableERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent7disableEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent7disableEb called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent7stepOutERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent7stepOutERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent8didPauseERN3JSC9ExecStateENS1_7JSValueES4_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent8didPauseERN3JSC9ExecStateENS1_7JSValueES4_ called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent8stepIntoERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent8stepIntoERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgent8stepOverERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgent8stepOverERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgentC2ERNS_12AgentContextE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgentC2ERNS_12AgentContextE called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgentD0Ev called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgentD1Ev called");
    return NULL;
}

void* _ZN9Inspector22InspectorDebuggerAgentD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22InspectorDebuggerAgentD2Ev called");
    return NULL;
}

void* _ZN9Inspector22PageFrontendDispatcher13frameDetachedERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22PageFrontendDispatcher13frameDetachedERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22PageFrontendDispatcher14frameNavigatedEN3WTF6RefPtrINS_8Protocol4Page5FrameEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22PageFrontendDispatcher14frameNavigatedEN3WTF6RefPtrINS_8Protocol4Page5FrameEEE called");
    return NULL;
}

void* _ZN9Inspector22PageFrontendDispatcher14loadEventFiredEd(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22PageFrontendDispatcher14loadEventFiredEd called");
    return NULL;
}

void* _ZN9Inspector22PageFrontendDispatcher19frameStartedLoadingERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22PageFrontendDispatcher19frameStartedLoadingERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22PageFrontendDispatcher19frameStoppedLoadingERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22PageFrontendDispatcher19frameStoppedLoadingERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22PageFrontendDispatcher20domContentEventFiredEd(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22PageFrontendDispatcher20domContentEventFiredEd called");
    return NULL;
}

void* _ZN9Inspector22PageFrontendDispatcher24frameScheduledNavigationERKN3WTF6StringEd(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22PageFrontendDispatcher24frameScheduledNavigationERKN3WTF6StringEd called");
    return NULL;
}

void* _ZN9Inspector22PageFrontendDispatcher31frameClearedScheduledNavigationERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22PageFrontendDispatcher31frameClearedScheduledNavigationERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector22RemoteAutomationTarget11setIsPairedEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22RemoteAutomationTarget11setIsPairedEb called");
    return NULL;
}

void* _ZN9Inspector22RemoteInspectionTarget25setRemoteDebuggingAllowedEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22RemoteInspectionTarget25setRemoteDebuggingAllowedEb called");
    return NULL;
}

void* _ZN9Inspector22RemoteInspectionTarget30unpauseForInitializedInspectorEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22RemoteInspectionTarget30unpauseForInitializedInspectorEv called");
    return NULL;
}

void* _ZN9Inspector22RemoteInspectionTarget34pauseWaitingForAutomaticInspectionEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector22RemoteInspectionTarget34pauseWaitingForAutomaticInspectionEv called");
    return NULL;
}

void* _ZN9Inspector23MemoryBackendDispatcher12stopTrackingElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23MemoryBackendDispatcher12stopTrackingElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector23MemoryBackendDispatcher13startTrackingElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23MemoryBackendDispatcher13startTrackingElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector23MemoryBackendDispatcher6createERNS_17BackendDispatcherEPNS_30MemoryBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23MemoryBackendDispatcher6createERNS_17BackendDispatcherEPNS_30MemoryBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector23MemoryBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23MemoryBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector23MemoryBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23MemoryBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector23MemoryBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23MemoryBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector23MemoryBackendDispatcherC1ERNS_17BackendDispatcherEPNS_30MemoryBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23MemoryBackendDispatcherC1ERNS_17BackendDispatcherEPNS_30MemoryBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector23MemoryBackendDispatcherC2ERNS_17BackendDispatcherEPNS_30MemoryBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23MemoryBackendDispatcherC2ERNS_17BackendDispatcherEPNS_30MemoryBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector23WorkerBackendDispatcher11initializedElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23WorkerBackendDispatcher11initializedElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector23WorkerBackendDispatcher19sendMessageToWorkerElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23WorkerBackendDispatcher19sendMessageToWorkerElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector23WorkerBackendDispatcher6createERNS_17BackendDispatcherEPNS_30WorkerBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23WorkerBackendDispatcher6createERNS_17BackendDispatcherEPNS_30WorkerBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector23WorkerBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23WorkerBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector23WorkerBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23WorkerBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector23WorkerBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23WorkerBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector23WorkerBackendDispatcherC1ERNS_17BackendDispatcherEPNS_30WorkerBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23WorkerBackendDispatcherC1ERNS_17BackendDispatcherEPNS_30WorkerBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector23WorkerBackendDispatcherC2ERNS_17BackendDispatcherEPNS_30WorkerBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector23WorkerBackendDispatcherC2ERNS_17BackendDispatcherEPNS_30WorkerBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector24ConsoleBackendDispatcher13clearMessagesElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24ConsoleBackendDispatcher13clearMessagesElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24ConsoleBackendDispatcher16addInspectedNodeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24ConsoleBackendDispatcher16addInspectedNodeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24ConsoleBackendDispatcher23setMonitoringXHREnabledElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24ConsoleBackendDispatcher23setMonitoringXHREnabledElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24ConsoleBackendDispatcher6createERNS_17BackendDispatcherEPNS_31ConsoleBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24ConsoleBackendDispatcher6createERNS_17BackendDispatcherEPNS_31ConsoleBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector24ConsoleBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24ConsoleBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24ConsoleBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24ConsoleBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24ConsoleBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24ConsoleBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24ConsoleBackendDispatcherC1ERNS_17BackendDispatcherEPNS_31ConsoleBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24ConsoleBackendDispatcherC1ERNS_17BackendDispatcherEPNS_31ConsoleBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector24ConsoleBackendDispatcherC2ERNS_17BackendDispatcherEPNS_31ConsoleBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24ConsoleBackendDispatcherC2ERNS_17BackendDispatcherEPNS_31ConsoleBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector24MemoryFrontendDispatcher13trackingStartEd(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24MemoryFrontendDispatcher13trackingStartEd called");
    return NULL;
}

void* _ZN9Inspector24MemoryFrontendDispatcher14memoryPressureEdNS0_8SeverityE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24MemoryFrontendDispatcher14memoryPressureEdNS0_8SeverityE called");
    return NULL;
}

void* _ZN9Inspector24MemoryFrontendDispatcher14trackingUpdateEN3WTF6RefPtrINS_8Protocol6Memory5EventEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24MemoryFrontendDispatcher14trackingUpdateEN3WTF6RefPtrINS_8Protocol6Memory5EventEEE called");
    return NULL;
}

void* _ZN9Inspector24MemoryFrontendDispatcher16trackingCompleteEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24MemoryFrontendDispatcher16trackingCompleteEv called");
    return NULL;
}

void* _ZN9Inspector24NetworkBackendDispatcher12loadResourceElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24NetworkBackendDispatcher12loadResourceElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24NetworkBackendDispatcher15getResponseBodyElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24NetworkBackendDispatcher15getResponseBodyElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24NetworkBackendDispatcher16setCacheDisabledElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24NetworkBackendDispatcher16setCacheDisabledElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24NetworkBackendDispatcher19setExtraHTTPHeadersElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24NetworkBackendDispatcher19setExtraHTTPHeadersElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24NetworkBackendDispatcher6createERNS_17BackendDispatcherEPNS_31NetworkBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24NetworkBackendDispatcher6createERNS_17BackendDispatcherEPNS_31NetworkBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector24NetworkBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24NetworkBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24NetworkBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24NetworkBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24NetworkBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24NetworkBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24NetworkBackendDispatcherC1ERNS_17BackendDispatcherEPNS_31NetworkBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24NetworkBackendDispatcherC1ERNS_17BackendDispatcherEPNS_31NetworkBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector24NetworkBackendDispatcherC2ERNS_17BackendDispatcherEPNS_31NetworkBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24NetworkBackendDispatcherC2ERNS_17BackendDispatcherEPNS_31NetworkBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector24RemoteControllableTarget4initEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RemoteControllableTarget4initEv called");
    return NULL;
}

void* _ZN9Inspector24RemoteControllableTarget6updateEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RemoteControllableTarget6updateEv called");
    return NULL;
}

void* _ZN9Inspector24RemoteControllableTargetD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RemoteControllableTargetD0Ev called");
    return NULL;
}

void* _ZN9Inspector24RemoteControllableTargetD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RemoteControllableTargetD1Ev called");
    return NULL;
}

void* _ZN9Inspector24RemoteControllableTargetD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RemoteControllableTargetD2Ev called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher10saveResultElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher10saveResultElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher13getPropertiesElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher13getPropertiesElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher13releaseObjectElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher13releaseObjectElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher14callFunctionOnElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher14callFunctionOnElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher14getBasicBlocksElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher14getBasicBlocksElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher18enableTypeProfilerElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher18enableTypeProfilerElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher18releaseObjectGroupElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher18releaseObjectGroupElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher19disableTypeProfilerElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher19disableTypeProfilerElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher20getCollectionEntriesElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher20getCollectionEntriesElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher24getDisplayablePropertiesElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher24getDisplayablePropertiesElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher25enableControlFlowProfilerElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher25enableControlFlowProfilerElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher26disableControlFlowProfilerElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher26disableControlFlowProfilerElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher36getRuntimeTypesForVariablesAtOffsetsElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher36getRuntimeTypesForVariablesAtOffsetsElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher5parseElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher5parseElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher6createERNS_17BackendDispatcherEPNS_31RuntimeBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher6createERNS_17BackendDispatcherEPNS_31RuntimeBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcher8evaluateElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcher8evaluateElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcherC1ERNS_17BackendDispatcherEPNS_31RuntimeBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcherC1ERNS_17BackendDispatcherEPNS_31RuntimeBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector24RuntimeBackendDispatcherC2ERNS_17BackendDispatcherEPNS_31RuntimeBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24RuntimeBackendDispatcherC2ERNS_17BackendDispatcherEPNS_31RuntimeBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector24WorkerFrontendDispatcher13workerCreatedERKN3WTF6StringES4_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24WorkerFrontendDispatcher13workerCreatedERKN3WTF6StringES4_ called");
    return NULL;
}

void* _ZN9Inspector24WorkerFrontendDispatcher16workerTerminatedERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24WorkerFrontendDispatcher16workerTerminatedERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector24WorkerFrontendDispatcher25dispatchMessageFromWorkerERKN3WTF6StringES4_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector24WorkerFrontendDispatcher25dispatchMessageFromWorkerERKN3WTF6StringES4_ called");
    return NULL;
}

void* _ZN9Inspector25ConsoleFrontendDispatcher12heapSnapshotEdRKN3WTF6StringEPS3_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25ConsoleFrontendDispatcher12heapSnapshotEdRKN3WTF6StringEPS3_ called");
    return NULL;
}

void* _ZN9Inspector25ConsoleFrontendDispatcher12messageAddedEN3WTF6RefPtrINS_8Protocol7Console14ConsoleMessageEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25ConsoleFrontendDispatcher12messageAddedEN3WTF6RefPtrINS_8Protocol7Console14ConsoleMessageEEE called");
    return NULL;
}

void* _ZN9Inspector25ConsoleFrontendDispatcher15messagesClearedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25ConsoleFrontendDispatcher15messagesClearedEv called");
    return NULL;
}

void* _ZN9Inspector25ConsoleFrontendDispatcher25messageRepeatCountUpdatedEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25ConsoleFrontendDispatcher25messageRepeatCountUpdatedEi called");
    return NULL;
}

void* _ZN9Inspector25DatabaseBackendDispatcher10executeSQLElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DatabaseBackendDispatcher10executeSQLElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DatabaseBackendDispatcher21getDatabaseTableNamesElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DatabaseBackendDispatcher21getDatabaseTableNamesElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DatabaseBackendDispatcher6createERNS_17BackendDispatcherEPNS_32DatabaseBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DatabaseBackendDispatcher6createERNS_17BackendDispatcherEPNS_32DatabaseBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector25DatabaseBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DatabaseBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DatabaseBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DatabaseBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DatabaseBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DatabaseBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DatabaseBackendDispatcherC1ERNS_17BackendDispatcherEPNS_32DatabaseBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DatabaseBackendDispatcherC1ERNS_17BackendDispatcherEPNS_32DatabaseBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector25DatabaseBackendDispatcherC2ERNS_17BackendDispatcherEPNS_32DatabaseBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DatabaseBackendDispatcherC2ERNS_17BackendDispatcherEPNS_32DatabaseBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher13setBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher13setBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher15getScriptSourceElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher15getScriptSourceElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher15searchInContentElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher15searchInContentElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher16removeBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher16removeBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher17setOverlayMessageElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher17setOverlayMessageElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher18continueToLocationElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher18continueToLocationElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher18getFunctionDetailsElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher18getFunctionDetailsElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher18setBreakpointByUrlElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher18setBreakpointByUrlElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher19evaluateOnCallFrameElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher19evaluateOnCallFrameElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher20setBreakpointsActiveElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher20setBreakpointsActiveElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher20setPauseOnAssertionsElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher20setPauseOnAssertionsElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher20setPauseOnExceptionsElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher20setPauseOnExceptionsElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher23setAsyncStackTraceDepthElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher23setAsyncStackTraceDepthElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher24continueUntilNextRunLoopElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher24continueUntilNextRunLoopElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher5pauseElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher5pauseElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher6createERNS_17BackendDispatcherEPNS_32DebuggerBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher6createERNS_17BackendDispatcherEPNS_32DebuggerBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher6resumeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher6resumeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher7stepOutElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher7stepOutElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher8stepIntoElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher8stepIntoElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcher8stepOverElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcher8stepOverElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcherC1ERNS_17BackendDispatcherEPNS_32DebuggerBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcherC1ERNS_17BackendDispatcherEPNS_32DebuggerBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector25DebuggerBackendDispatcherC2ERNS_17BackendDispatcherEPNS_32DebuggerBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25DebuggerBackendDispatcherC2ERNS_17BackendDispatcherEPNS_32DebuggerBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher12dataReceivedERKN3WTF6StringEdii(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher12dataReceivedERKN3WTF6StringEdii called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher13loadingFailedERKN3WTF6StringEdS4_PKb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher13loadingFailedERKN3WTF6StringEdS4_PKb called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher15loadingFinishedERKN3WTF6StringEdPS3_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher15loadingFinishedERKN3WTF6StringEdPS3_ called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher15webSocketClosedERKN3WTF6StringEd(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher15webSocketClosedERKN3WTF6StringEd called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher16responseReceivedERKN3WTF6StringES4_S4_dNS_8Protocol4Page12ResourceTypeENS1_6RefPtrINS5_7Network8ResponseEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher16responseReceivedERKN3WTF6StringES4_S4_dNS_8Protocol4Page12ResourceTypeENS1_6RefPtrINS5_7Network8ResponseEEE called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher16webSocketCreatedERKN3WTF6StringES4_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher16webSocketCreatedERKN3WTF6StringES4_ called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher17requestWillBeSentERKN3WTF6StringES4_S4_S4_NS1_6RefPtrINS_8Protocol7Network7RequestEEEdNS5_INS7_9InitiatorEEENS5_INS7_8ResponseEEEPNS6_4Page12ResourceTypeEPS3_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher17requestWillBeSentERKN3WTF6StringES4_S4_S4_NS1_6RefPtrINS_8Protocol7Network7RequestEEEdNS5_INS7_9InitiatorEEENS5_INS7_8ResponseEEEPNS6_4Page12ResourceTypeEPS3_ called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher18webSocketFrameSentERKN3WTF6StringEdNS1_6RefPtrINS_8Protocol7Network14WebSocketFrameEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher18webSocketFrameSentERKN3WTF6StringEdNS1_6RefPtrINS_8Protocol7Network14WebSocketFrameEEE called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher19webSocketFrameErrorERKN3WTF6StringEdS4_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher19webSocketFrameErrorERKN3WTF6StringEdS4_ called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher22requestServedFromCacheERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher22requestServedFromCacheERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher22webSocketFrameReceivedERKN3WTF6StringEdNS1_6RefPtrINS_8Protocol7Network14WebSocketFrameEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher22webSocketFrameReceivedERKN3WTF6StringEdNS1_6RefPtrINS_8Protocol7Network14WebSocketFrameEEE called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher28requestServedFromMemoryCacheERKN3WTF6StringES4_S4_S4_dNS1_6RefPtrINS_8Protocol7Network9InitiatorEEENS5_INS7_14CachedResourceEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher28requestServedFromMemoryCacheERKN3WTF6StringES4_S4_S4_dNS1_6RefPtrINS_8Protocol7Network9InitiatorEEENS5_INS7_14CachedResourceEEE called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher33webSocketWillSendHandshakeRequestERKN3WTF6StringEdNS1_6RefPtrINS_8Protocol7Network16WebSocketRequestEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher33webSocketWillSendHandshakeRequestERKN3WTF6StringEdNS1_6RefPtrINS_8Protocol7Network16WebSocketRequestEEE called");
    return NULL;
}

void* _ZN9Inspector25NetworkFrontendDispatcher34webSocketHandshakeResponseReceivedERKN3WTF6StringEdNS1_6RefPtrINS_8Protocol7Network17WebSocketResponseEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25NetworkFrontendDispatcher34webSocketHandshakeResponseReceivedERKN3WTF6StringEdNS1_6RefPtrINS_8Protocol7Network17WebSocketResponseEEE called");
    return NULL;
}

void* _ZN9Inspector25RuntimeFrontendDispatcher23executionContextCreatedEN3WTF6RefPtrINS_8Protocol7Runtime27ExecutionContextDescriptionEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25RuntimeFrontendDispatcher23executionContextCreatedEN3WTF6RefPtrINS_8Protocol7Runtime27ExecutionContextDescriptionEEE called");
    return NULL;
}

void* _ZN9Inspector25TimelineBackendDispatcher14setInstrumentsElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25TimelineBackendDispatcher14setInstrumentsElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25TimelineBackendDispatcher21setAutoCaptureEnabledElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25TimelineBackendDispatcher21setAutoCaptureEnabledElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25TimelineBackendDispatcher4stopElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25TimelineBackendDispatcher4stopElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25TimelineBackendDispatcher5startElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25TimelineBackendDispatcher5startElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25TimelineBackendDispatcher6createERNS_17BackendDispatcherEPNS_32TimelineBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25TimelineBackendDispatcher6createERNS_17BackendDispatcherEPNS_32TimelineBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector25TimelineBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25TimelineBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector25TimelineBackendDispatcherC1ERNS_17BackendDispatcherEPNS_32TimelineBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25TimelineBackendDispatcherC1ERNS_17BackendDispatcherEPNS_32TimelineBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector25TimelineBackendDispatcherC2ERNS_17BackendDispatcherEPNS_32TimelineBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector25TimelineBackendDispatcherC2ERNS_17BackendDispatcherEPNS_32TimelineBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector26DatabaseFrontendDispatcher11addDatabaseEN3WTF6RefPtrINS_8Protocol8Database8DatabaseEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26DatabaseFrontendDispatcher11addDatabaseEN3WTF6RefPtrINS_8Protocol8Database8DatabaseEEE called");
    return NULL;
}

void* _ZN9Inspector26DebuggerFrontendDispatcher12scriptParsedERKN3WTF6StringES4_iiiiPKbPS3_S7_S6_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26DebuggerFrontendDispatcher12scriptParsedERKN3WTF6StringES4_iiiiPKbPS3_S7_S6_ called");
    return NULL;
}

void* _ZN9Inspector26DebuggerFrontendDispatcher14didSampleProbeEN3WTF6RefPtrINS_8Protocol8Debugger11ProbeSampleEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26DebuggerFrontendDispatcher14didSampleProbeEN3WTF6RefPtrINS_8Protocol8Debugger11ProbeSampleEEE called");
    return NULL;
}

void* _ZN9Inspector26DebuggerFrontendDispatcher18breakpointResolvedERKN3WTF6StringENS1_6RefPtrINS_8Protocol8Debugger8LocationEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26DebuggerFrontendDispatcher18breakpointResolvedERKN3WTF6StringENS1_6RefPtrINS_8Protocol8Debugger8LocationEEE called");
    return NULL;
}

void* _ZN9Inspector26DebuggerFrontendDispatcher19globalObjectClearedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26DebuggerFrontendDispatcher19globalObjectClearedEv called");
    return NULL;
}

void* _ZN9Inspector26DebuggerFrontendDispatcher19scriptFailedToParseERKN3WTF6StringES4_iiS4_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26DebuggerFrontendDispatcher19scriptFailedToParseERKN3WTF6StringES4_iiS4_ called");
    return NULL;
}

void* _ZN9Inspector26DebuggerFrontendDispatcher25playBreakpointActionSoundEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26DebuggerFrontendDispatcher25playBreakpointActionSoundEi called");
    return NULL;
}

void* _ZN9Inspector26DebuggerFrontendDispatcher6pausedEN3WTF6RefPtrINS_8Protocol5ArrayINS3_8Debugger9CallFrameEEEEENS0_6ReasonENS2_INS_15InspectorObjectEEENS2_INS3_7Console10StackTraceEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26DebuggerFrontendDispatcher6pausedEN3WTF6RefPtrINS_8Protocol5ArrayINS3_8Debugger9CallFrameEEEEENS0_6ReasonENS2_INS_15InspectorObjectEEENS2_INS3_7Console10StackTraceEEE called");
    return NULL;
}

void* _ZN9Inspector26DebuggerFrontendDispatcher7resumedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26DebuggerFrontendDispatcher7resumedEv called");
    return NULL;
}

void* _ZN9Inspector26IndexedDBBackendDispatcher11requestDataElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26IndexedDBBackendDispatcher11requestDataElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26IndexedDBBackendDispatcher15requestDatabaseElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26IndexedDBBackendDispatcher15requestDatabaseElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26IndexedDBBackendDispatcher16clearObjectStoreElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26IndexedDBBackendDispatcher16clearObjectStoreElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26IndexedDBBackendDispatcher20requestDatabaseNamesElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26IndexedDBBackendDispatcher20requestDatabaseNamesElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26IndexedDBBackendDispatcher6createERNS_17BackendDispatcherEPNS_33IndexedDBBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26IndexedDBBackendDispatcher6createERNS_17BackendDispatcherEPNS_33IndexedDBBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector26IndexedDBBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26IndexedDBBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26IndexedDBBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26IndexedDBBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26IndexedDBBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26IndexedDBBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26IndexedDBBackendDispatcherC1ERNS_17BackendDispatcherEPNS_33IndexedDBBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26IndexedDBBackendDispatcherC1ERNS_17BackendDispatcherEPNS_33IndexedDBBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector26IndexedDBBackendDispatcherC2ERNS_17BackendDispatcherEPNS_33IndexedDBBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26IndexedDBBackendDispatcherC2ERNS_17BackendDispatcherEPNS_33IndexedDBBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector26InspectorBackendDispatcher11initializedElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26InspectorBackendDispatcher11initializedElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26InspectorBackendDispatcher6createERNS_17BackendDispatcherEPNS_33InspectorBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26InspectorBackendDispatcher6createERNS_17BackendDispatcherEPNS_33InspectorBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector26InspectorBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26InspectorBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26InspectorBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26InspectorBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26InspectorBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26InspectorBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26InspectorBackendDispatcherC1ERNS_17BackendDispatcherEPNS_33InspectorBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26InspectorBackendDispatcherC1ERNS_17BackendDispatcherEPNS_33InspectorBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector26InspectorBackendDispatcherC2ERNS_17BackendDispatcherEPNS_33InspectorBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26InspectorBackendDispatcherC2ERNS_17BackendDispatcherEPNS_33InspectorBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector26LayerTreeBackendDispatcher13layersForNodeElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26LayerTreeBackendDispatcher13layersForNodeElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26LayerTreeBackendDispatcher26reasonsForCompositingLayerElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26LayerTreeBackendDispatcher26reasonsForCompositingLayerElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26LayerTreeBackendDispatcher6createERNS_17BackendDispatcherEPNS_33LayerTreeBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26LayerTreeBackendDispatcher6createERNS_17BackendDispatcherEPNS_33LayerTreeBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector26LayerTreeBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26LayerTreeBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26LayerTreeBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26LayerTreeBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26LayerTreeBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26LayerTreeBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector26LayerTreeBackendDispatcherC1ERNS_17BackendDispatcherEPNS_33LayerTreeBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26LayerTreeBackendDispatcherC1ERNS_17BackendDispatcherEPNS_33LayerTreeBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector26LayerTreeBackendDispatcherC2ERNS_17BackendDispatcherEPNS_33LayerTreeBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26LayerTreeBackendDispatcherC2ERNS_17BackendDispatcherEPNS_33LayerTreeBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector26TimelineFrontendDispatcher13eventRecordedEN3WTF6RefPtrINS_8Protocol8Timeline13TimelineEventEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26TimelineFrontendDispatcher13eventRecordedEN3WTF6RefPtrINS_8Protocol8Timeline13TimelineEventEEE called");
    return NULL;
}

void* _ZN9Inspector26TimelineFrontendDispatcher16recordingStartedEd(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26TimelineFrontendDispatcher16recordingStartedEd called");
    return NULL;
}

void* _ZN9Inspector26TimelineFrontendDispatcher16recordingStoppedEd(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26TimelineFrontendDispatcher16recordingStoppedEd called");
    return NULL;
}

void* _ZN9Inspector26TimelineFrontendDispatcher18autoCaptureStartedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26TimelineFrontendDispatcher18autoCaptureStartedEv called");
    return NULL;
}

void* _ZN9Inspector26TimelineFrontendDispatcher26programmaticCaptureStartedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26TimelineFrontendDispatcher26programmaticCaptureStartedEv called");
    return NULL;
}

void* _ZN9Inspector26TimelineFrontendDispatcher26programmaticCaptureStoppedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector26TimelineFrontendDispatcher26programmaticCaptureStoppedEv called");
    return NULL;
}

void* _ZN9Inspector27CSSBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27CSSBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector27CSSBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27CSSBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector27CSSBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27CSSBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector27DOMBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27DOMBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector27DOMBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27DOMBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector27DOMBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27DOMBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector27DOMStorageBackendDispatcher17setDOMStorageItemElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27DOMStorageBackendDispatcher17setDOMStorageItemElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector27DOMStorageBackendDispatcher18getDOMStorageItemsElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27DOMStorageBackendDispatcher18getDOMStorageItemsElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector27DOMStorageBackendDispatcher20removeDOMStorageItemElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27DOMStorageBackendDispatcher20removeDOMStorageItemElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector27DOMStorageBackendDispatcher6createERNS_17BackendDispatcherEPNS_34DOMStorageBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27DOMStorageBackendDispatcher6createERNS_17BackendDispatcherEPNS_34DOMStorageBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector27DOMStorageBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27DOMStorageBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector27DOMStorageBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27DOMStorageBackendDispatcher7disableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector27DOMStorageBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27DOMStorageBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector27DOMStorageBackendDispatcherC1ERNS_17BackendDispatcherEPNS_34DOMStorageBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27DOMStorageBackendDispatcherC1ERNS_17BackendDispatcherEPNS_34DOMStorageBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector27DOMStorageBackendDispatcherC2ERNS_17BackendDispatcherEPNS_34DOMStorageBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27DOMStorageBackendDispatcherC2ERNS_17BackendDispatcherEPNS_34DOMStorageBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector27InspectorFrontendDispatcher13targetCrashedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27InspectorFrontendDispatcher13targetCrashedEv called");
    return NULL;
}

void* _ZN9Inspector27InspectorFrontendDispatcher20activateExtraDomainsEN3WTF6RefPtrINS_8Protocol5ArrayINS1_6StringEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27InspectorFrontendDispatcher20activateExtraDomainsEN3WTF6RefPtrINS_8Protocol5ArrayINS1_6StringEEEEE called");
    return NULL;
}

void* _ZN9Inspector27InspectorFrontendDispatcher25evaluateForTestInFrontendERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27InspectorFrontendDispatcher25evaluateForTestInFrontendERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector27InspectorFrontendDispatcher7inspectEN3WTF6RefPtrINS_8Protocol7Runtime12RemoteObjectEEENS2_INS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27InspectorFrontendDispatcher7inspectEN3WTF6RefPtrINS_8Protocol7Runtime12RemoteObjectEEENS2_INS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector27InspectorFrontendDispatcher8detachedERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27InspectorFrontendDispatcher8detachedERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector27LayerTreeFrontendDispatcher18layerTreeDidChangeEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27LayerTreeFrontendDispatcher18layerTreeDidChangeEv called");
    return NULL;
}

void* _ZN9Inspector27PerGlobalObjectWrapperWorld10addWrapperEPN3JSC14JSGlobalObjectEPNS1_8JSObjectE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27PerGlobalObjectWrapperWorld10addWrapperEPN3JSC14JSGlobalObjectEPNS1_8JSObjectE called");
    return NULL;
}

void* _ZN9Inspector27PerGlobalObjectWrapperWorld10getWrapperEPN3JSC14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27PerGlobalObjectWrapperWorld10getWrapperEPN3JSC14JSGlobalObjectE called");
    return NULL;
}

void* _ZN9Inspector27PerGlobalObjectWrapperWorld16clearAllWrappersEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector27PerGlobalObjectWrapperWorld16clearAllWrappersEv called");
    return NULL;
}

void* _ZN9Inspector28DOMDebuggerBackendDispatcher16setDOMBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMDebuggerBackendDispatcher16setDOMBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector28DOMDebuggerBackendDispatcher16setXHRBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMDebuggerBackendDispatcher16setXHRBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector28DOMDebuggerBackendDispatcher19removeDOMBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMDebuggerBackendDispatcher19removeDOMBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector28DOMDebuggerBackendDispatcher19removeXHRBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMDebuggerBackendDispatcher19removeXHRBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector28DOMDebuggerBackendDispatcher26setEventListenerBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMDebuggerBackendDispatcher26setEventListenerBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector28DOMDebuggerBackendDispatcher28setInstrumentationBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMDebuggerBackendDispatcher28setInstrumentationBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector28DOMDebuggerBackendDispatcher29removeEventListenerBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMDebuggerBackendDispatcher29removeEventListenerBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector28DOMDebuggerBackendDispatcher31removeInstrumentationBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMDebuggerBackendDispatcher31removeInstrumentationBreakpointElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector28DOMDebuggerBackendDispatcher6createERNS_17BackendDispatcherEPNS_35DOMDebuggerBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMDebuggerBackendDispatcher6createERNS_17BackendDispatcherEPNS_35DOMDebuggerBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector28DOMDebuggerBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMDebuggerBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector28DOMDebuggerBackendDispatcherC1ERNS_17BackendDispatcherEPNS_35DOMDebuggerBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMDebuggerBackendDispatcherC1ERNS_17BackendDispatcherEPNS_35DOMDebuggerBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector28DOMDebuggerBackendDispatcherC2ERNS_17BackendDispatcherEPNS_35DOMDebuggerBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMDebuggerBackendDispatcherC2ERNS_17BackendDispatcherEPNS_35DOMDebuggerBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector28DOMStorageFrontendDispatcher19domStorageItemAddedEN3WTF6RefPtrINS_8Protocol10DOMStorage9StorageIdEEERKNS1_6StringES9_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMStorageFrontendDispatcher19domStorageItemAddedEN3WTF6RefPtrINS_8Protocol10DOMStorage9StorageIdEEERKNS1_6StringES9_ called");
    return NULL;
}

void* _ZN9Inspector28DOMStorageFrontendDispatcher21domStorageItemRemovedEN3WTF6RefPtrINS_8Protocol10DOMStorage9StorageIdEEERKNS1_6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMStorageFrontendDispatcher21domStorageItemRemovedEN3WTF6RefPtrINS_8Protocol10DOMStorage9StorageIdEEERKNS1_6StringE called");
    return NULL;
}

void* _ZN9Inspector28DOMStorageFrontendDispatcher21domStorageItemUpdatedEN3WTF6RefPtrINS_8Protocol10DOMStorage9StorageIdEEERKNS1_6StringES9_S9_(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMStorageFrontendDispatcher21domStorageItemUpdatedEN3WTF6RefPtrINS_8Protocol10DOMStorage9StorageIdEEERKNS1_6StringES9_S9_ called");
    return NULL;
}

void* _ZN9Inspector28DOMStorageFrontendDispatcher22domStorageItemsClearedEN3WTF6RefPtrINS_8Protocol10DOMStorage9StorageIdEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28DOMStorageFrontendDispatcher22domStorageItemsClearedEN3WTF6RefPtrINS_8Protocol10DOMStorage9StorageIdEEE called");
    return NULL;
}

void* _ZN9Inspector28HeapBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28HeapBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector28HeapBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28HeapBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector28HeapBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28HeapBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgent12stopTrackingERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgent12stopTrackingERN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgent13startTrackingERN3WTF6StringEPKb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgent13startTrackingERN3WTF6StringEPKb called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgent16trackingCompleteEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgent16trackingCompleteEv called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgent17didEvaluateScriptEdN3JSC15ProfilingReasonE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgent17didEvaluateScriptEdN3JSC15ProfilingReasonE called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgent18willEvaluateScriptEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgent18willEvaluateScriptEv called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgent26programmaticCaptureStartedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgent26programmaticCaptureStartedEv called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgent26programmaticCaptureStoppedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgent26programmaticCaptureStoppedEv called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgent27didCreateFrontendAndBackendEPNS_14FrontendRouterEPNS_17BackendDispatcherE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgent27didCreateFrontendAndBackendEPNS_14FrontendRouterEPNS_17BackendDispatcherE called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgent29stopSamplingWhenDisconnectingEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgent29stopSamplingWhenDisconnectingEv called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgent29willDestroyFrontendAndBackendENS_16DisconnectReasonE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgent29willDestroyFrontendAndBackendENS_16DisconnectReasonE called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgent8addEventEddN3JSC15ProfilingReasonE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgent8addEventEddN3JSC15ProfilingReasonE called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgentC1ERNS_12AgentContextE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgentC1ERNS_12AgentContextE called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgentC2ERNS_12AgentContextE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgentC2ERNS_12AgentContextE called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgentD0Ev called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgentD1Ev called");
    return NULL;
}

void* _ZN9Inspector28InspectorScriptProfilerAgentD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28InspectorScriptProfilerAgentD2Ev called");
    return NULL;
}

void* _ZN9Inspector28PageBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28PageBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector28PageBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28PageBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector28PageBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector28PageBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector29SupplementalBackendDispatcherC2ERNS_17BackendDispatcherE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector29SupplementalBackendDispatcherC2ERNS_17BackendDispatcherE called");
    return NULL;
}

void* _ZN9Inspector29SupplementalBackendDispatcherD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector29SupplementalBackendDispatcherD0Ev called");
    return NULL;
}

void* _ZN9Inspector29SupplementalBackendDispatcherD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector29SupplementalBackendDispatcherD1Ev called");
    return NULL;
}

void* _ZN9Inspector29SupplementalBackendDispatcherD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector29SupplementalBackendDispatcherD2Ev called");
    return NULL;
}

void* _ZN9Inspector30MemoryBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector30MemoryBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector30MemoryBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector30MemoryBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector30MemoryBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector30MemoryBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector30WorkerBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector30WorkerBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector30WorkerBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector30WorkerBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector30WorkerBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector30WorkerBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector31ConsoleBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31ConsoleBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector31ConsoleBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31ConsoleBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector31ConsoleBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31ConsoleBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector31NetworkBackendDispatcherHandler20LoadResourceCallback11sendSuccessERKN3WTF6StringES5_d(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31NetworkBackendDispatcherHandler20LoadResourceCallback11sendSuccessERKN3WTF6StringES5_d called");
    return NULL;
}

void* _ZN9Inspector31NetworkBackendDispatcherHandler20LoadResourceCallbackC1EON3WTF3RefINS_17BackendDispatcherEEEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31NetworkBackendDispatcherHandler20LoadResourceCallbackC1EON3WTF3RefINS_17BackendDispatcherEEEi called");
    return NULL;
}

void* _ZN9Inspector31NetworkBackendDispatcherHandler20LoadResourceCallbackC2EON3WTF3RefINS_17BackendDispatcherEEEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31NetworkBackendDispatcherHandler20LoadResourceCallbackC2EON3WTF3RefINS_17BackendDispatcherEEEi called");
    return NULL;
}

void* _ZN9Inspector31NetworkBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31NetworkBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector31NetworkBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31NetworkBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector31NetworkBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31NetworkBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector31RuntimeBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31RuntimeBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector31RuntimeBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31RuntimeBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector31RuntimeBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31RuntimeBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector31ScriptProfilerBackendDispatcher12stopTrackingElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31ScriptProfilerBackendDispatcher12stopTrackingElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector31ScriptProfilerBackendDispatcher13startTrackingElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31ScriptProfilerBackendDispatcher13startTrackingElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector31ScriptProfilerBackendDispatcher6createERNS_17BackendDispatcherEPNS_38ScriptProfilerBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31ScriptProfilerBackendDispatcher6createERNS_17BackendDispatcherEPNS_38ScriptProfilerBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector31ScriptProfilerBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31ScriptProfilerBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector31ScriptProfilerBackendDispatcherC1ERNS_17BackendDispatcherEPNS_38ScriptProfilerBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31ScriptProfilerBackendDispatcherC1ERNS_17BackendDispatcherEPNS_38ScriptProfilerBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector31ScriptProfilerBackendDispatcherC2ERNS_17BackendDispatcherEPNS_38ScriptProfilerBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31ScriptProfilerBackendDispatcherC2ERNS_17BackendDispatcherEPNS_38ScriptProfilerBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector31createScriptCallStackForConsoleEPN3JSC9ExecStateEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector31createScriptCallStackForConsoleEPN3JSC9ExecStateEm called");
    return NULL;
}

void* _ZN9Inspector32DatabaseBackendDispatcherHandler18ExecuteSQLCallback11sendSuccessEON3WTF6RefPtrINS_8Protocol5ArrayINS2_6StringEEEEEONS3_INS5_INS_14InspectorValueEEEEEONS3_INS4_8Database5ErrorEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32DatabaseBackendDispatcherHandler18ExecuteSQLCallback11sendSuccessEON3WTF6RefPtrINS_8Protocol5ArrayINS2_6StringEEEEEONS3_INS5_INS_14InspectorValueEEEEEONS3_INS4_8Database5ErrorEEE called");
    return NULL;
}

void* _ZN9Inspector32DatabaseBackendDispatcherHandler18ExecuteSQLCallbackC1EON3WTF3RefINS_17BackendDispatcherEEEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32DatabaseBackendDispatcherHandler18ExecuteSQLCallbackC1EON3WTF3RefINS_17BackendDispatcherEEEi called");
    return NULL;
}

void* _ZN9Inspector32DatabaseBackendDispatcherHandler18ExecuteSQLCallbackC2EON3WTF3RefINS_17BackendDispatcherEEEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32DatabaseBackendDispatcherHandler18ExecuteSQLCallbackC2EON3WTF3RefINS_17BackendDispatcherEEEi called");
    return NULL;
}

void* _ZN9Inspector32DatabaseBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32DatabaseBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector32DatabaseBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32DatabaseBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector32DatabaseBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32DatabaseBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector32DebuggerBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32DebuggerBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector32DebuggerBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32DebuggerBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector32DebuggerBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32DebuggerBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector32ScriptProfilerFrontendDispatcher13trackingStartEd(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32ScriptProfilerFrontendDispatcher13trackingStartEd called");
    return NULL;
}

void* _ZN9Inspector32ScriptProfilerFrontendDispatcher14trackingUpdateEN3WTF6RefPtrINS_8Protocol14ScriptProfiler5EventEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32ScriptProfilerFrontendDispatcher14trackingUpdateEN3WTF6RefPtrINS_8Protocol14ScriptProfiler5EventEEE called");
    return NULL;
}

void* _ZN9Inspector32ScriptProfilerFrontendDispatcher16trackingCompleteEN3WTF6RefPtrINS_8Protocol14ScriptProfiler7SamplesEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32ScriptProfilerFrontendDispatcher16trackingCompleteEN3WTF6RefPtrINS_8Protocol14ScriptProfiler7SamplesEEE called");
    return NULL;
}

void* _ZN9Inspector32ScriptProfilerFrontendDispatcher26programmaticCaptureStartedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32ScriptProfilerFrontendDispatcher26programmaticCaptureStartedEv called");
    return NULL;
}

void* _ZN9Inspector32ScriptProfilerFrontendDispatcher26programmaticCaptureStoppedEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32ScriptProfilerFrontendDispatcher26programmaticCaptureStoppedEv called");
    return NULL;
}

void* _ZN9Inspector32TimelineBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32TimelineBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector32TimelineBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32TimelineBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector32TimelineBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector32TimelineBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector33ApplicationCacheBackendDispatcher19getManifestForFrameElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33ApplicationCacheBackendDispatcher19getManifestForFrameElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector33ApplicationCacheBackendDispatcher22getFramesWithManifestsElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33ApplicationCacheBackendDispatcher22getFramesWithManifestsElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector33ApplicationCacheBackendDispatcher27getApplicationCacheForFrameElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33ApplicationCacheBackendDispatcher27getApplicationCacheForFrameElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector33ApplicationCacheBackendDispatcher6createERNS_17BackendDispatcherEPNS_40ApplicationCacheBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33ApplicationCacheBackendDispatcher6createERNS_17BackendDispatcherEPNS_40ApplicationCacheBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector33ApplicationCacheBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33ApplicationCacheBackendDispatcher6enableElON3WTF6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector33ApplicationCacheBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33ApplicationCacheBackendDispatcher8dispatchElRKN3WTF6StringEONS1_3RefINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZN9Inspector33ApplicationCacheBackendDispatcherC1ERNS_17BackendDispatcherEPNS_40ApplicationCacheBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33ApplicationCacheBackendDispatcherC1ERNS_17BackendDispatcherEPNS_40ApplicationCacheBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector33ApplicationCacheBackendDispatcherC2ERNS_17BackendDispatcherEPNS_40ApplicationCacheBackendDispatcherHandlerE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33ApplicationCacheBackendDispatcherC2ERNS_17BackendDispatcherEPNS_40ApplicationCacheBackendDispatcherHandlerE called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandler19RequestDataCallback11sendSuccessEON3WTF6RefPtrINS_8Protocol5ArrayINS4_9IndexedDB9DataEntryEEEEEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandler19RequestDataCallback11sendSuccessEON3WTF6RefPtrINS_8Protocol5ArrayINS4_9IndexedDB9DataEntryEEEEEb called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandler19RequestDataCallbackC1EON3WTF3RefINS_17BackendDispatcherEEEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandler19RequestDataCallbackC1EON3WTF3RefINS_17BackendDispatcherEEEi called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandler19RequestDataCallbackC2EON3WTF3RefINS_17BackendDispatcherEEEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandler19RequestDataCallbackC2EON3WTF3RefINS_17BackendDispatcherEEEi called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandler23RequestDatabaseCallback11sendSuccessEON3WTF6RefPtrINS_8Protocol9IndexedDB24DatabaseWithObjectStoresEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandler23RequestDatabaseCallback11sendSuccessEON3WTF6RefPtrINS_8Protocol9IndexedDB24DatabaseWithObjectStoresEEE called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandler23RequestDatabaseCallbackC1EON3WTF3RefINS_17BackendDispatcherEEEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandler23RequestDatabaseCallbackC1EON3WTF3RefINS_17BackendDispatcherEEEi called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandler23RequestDatabaseCallbackC2EON3WTF3RefINS_17BackendDispatcherEEEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandler23RequestDatabaseCallbackC2EON3WTF3RefINS_17BackendDispatcherEEEi called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandler24ClearObjectStoreCallback11sendSuccessEv(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandler24ClearObjectStoreCallback11sendSuccessEv called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandler24ClearObjectStoreCallbackC1EON3WTF3RefINS_17BackendDispatcherEEEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandler24ClearObjectStoreCallbackC1EON3WTF3RefINS_17BackendDispatcherEEEi called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandler24ClearObjectStoreCallbackC2EON3WTF3RefINS_17BackendDispatcherEEEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandler24ClearObjectStoreCallbackC2EON3WTF3RefINS_17BackendDispatcherEEEi called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandler28RequestDatabaseNamesCallback11sendSuccessEON3WTF6RefPtrINS_8Protocol5ArrayINS2_6StringEEEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandler28RequestDatabaseNamesCallback11sendSuccessEON3WTF6RefPtrINS_8Protocol5ArrayINS2_6StringEEEEE called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandler28RequestDatabaseNamesCallbackC1EON3WTF3RefINS_17BackendDispatcherEEEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandler28RequestDatabaseNamesCallbackC1EON3WTF3RefINS_17BackendDispatcherEEEi called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandler28RequestDatabaseNamesCallbackC2EON3WTF3RefINS_17BackendDispatcherEEEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandler28RequestDatabaseNamesCallbackC2EON3WTF3RefINS_17BackendDispatcherEEEi called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector33IndexedDBBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33IndexedDBBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector33InspectorBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33InspectorBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector33InspectorBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33InspectorBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector33InspectorBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33InspectorBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector33LayerTreeBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33LayerTreeBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector33LayerTreeBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33LayerTreeBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector33LayerTreeBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector33LayerTreeBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector34ApplicationCacheFrontendDispatcher19networkStateUpdatedEb(void)
{
    if (verbose) puts("STUB: _ZN9Inspector34ApplicationCacheFrontendDispatcher19networkStateUpdatedEb called");
    return NULL;
}

void* _ZN9Inspector34ApplicationCacheFrontendDispatcher29applicationCacheStatusUpdatedERKN3WTF6StringES4_i(void)
{
    if (verbose) puts("STUB: _ZN9Inspector34ApplicationCacheFrontendDispatcher29applicationCacheStatusUpdatedERKN3WTF6StringES4_i called");
    return NULL;
}

void* _ZN9Inspector34DOMStorageBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector34DOMStorageBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector34DOMStorageBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector34DOMStorageBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector34DOMStorageBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector34DOMStorageBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector34createScriptCallStackFromExceptionEPN3JSC9ExecStateEPNS0_9ExceptionEm(void)
{
    if (verbose) puts("STUB: _ZN9Inspector34createScriptCallStackFromExceptionEPN3JSC9ExecStateEPNS0_9ExceptionEm called");
    return NULL;
}

void* _ZN9Inspector35DOMDebuggerBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector35DOMDebuggerBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector35DOMDebuggerBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector35DOMDebuggerBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector35DOMDebuggerBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector35DOMDebuggerBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector38ScriptProfilerBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector38ScriptProfilerBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector38ScriptProfilerBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector38ScriptProfilerBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector38ScriptProfilerBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector38ScriptProfilerBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector40ApplicationCacheBackendDispatcherHandlerD0Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector40ApplicationCacheBackendDispatcherHandlerD0Ev called");
    return NULL;
}

void* _ZN9Inspector40ApplicationCacheBackendDispatcherHandlerD1Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector40ApplicationCacheBackendDispatcherHandlerD1Ev called");
    return NULL;
}

void* _ZN9Inspector40ApplicationCacheBackendDispatcherHandlerD2Ev(void)
{
    if (verbose) puts("STUB: _ZN9Inspector40ApplicationCacheBackendDispatcherHandlerD2Ev called");
    return NULL;
}

void* _ZN9Inspector8Protocol13BindingTraitsINS0_7Runtime12RemoteObjectEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol13BindingTraitsINS0_7Runtime12RemoteObjectEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE called");
    return NULL;
}

void* _ZN9Inspector8Protocol13BindingTraitsINS0_7Runtime13ObjectPreviewEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol13BindingTraitsINS0_7Runtime13ObjectPreviewEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE called");
    return NULL;
}

void* _ZN9Inspector8Protocol13BindingTraitsINS0_7Runtime15CollectionEntryEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol13BindingTraitsINS0_7Runtime15CollectionEntryEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE called");
    return NULL;
}

void* _ZN9Inspector8Protocol13BindingTraitsINS0_7Runtime18PropertyDescriptorEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol13BindingTraitsINS0_7Runtime18PropertyDescriptorEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE called");
    return NULL;
}

void* _ZN9Inspector8Protocol13BindingTraitsINS0_7Runtime26InternalPropertyDescriptorEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol13BindingTraitsINS0_7Runtime26InternalPropertyDescriptorEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE called");
    return NULL;
}

void* _ZN9Inspector8Protocol13BindingTraitsINS0_8Debugger15FunctionDetailsEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol13BindingTraitsINS0_8Debugger15FunctionDetailsEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE called");
    return NULL;
}

void* _ZN9Inspector8Protocol13BindingTraitsINS0_8Debugger9CallFrameEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol13BindingTraitsINS0_8Debugger9CallFrameEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE called");
    return NULL;
}

void* _ZN9Inspector8Protocol13BindingTraitsINS0_8Timeline13TimelineEventEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol13BindingTraitsINS0_8Timeline13TimelineEventEE11runtimeCastEON3WTF6RefPtrINS_14InspectorValueEEE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers20getEnumConstantValueEi(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers20getEnumConstantValueEi called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_11DOMDebugger17DOMBreakpointTypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_11DOMDebugger17DOMBreakpointTypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_14ScriptProfiler9EventTypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_14ScriptProfiler9EventTypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3CSS16StyleSheetOriginEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3CSS16StyleSheetOriginEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3CSS17CSSPropertyStatusEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3CSS17CSSPropertyStatusEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3CSS6Region13RegionOversetEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3CSS6Region13RegionOversetEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3CSS8CSSMedia6SourceEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3CSS8CSSMedia6SourceEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM10PseudoTypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM10PseudoTypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM14ShadowRootTypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM14ShadowRootTypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM18CustomElementStateEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM18CustomElementStateEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM18LiveRegionRelevantEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM18LiveRegionRelevantEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM23AccessibilityProperties16LiveRegionStatusEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM23AccessibilityProperties16LiveRegionStatusEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM23AccessibilityProperties7CheckedEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM23AccessibilityProperties7CheckedEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM23AccessibilityProperties7CurrentEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM23AccessibilityProperties7CurrentEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM23AccessibilityProperties7InvalidEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_3DOM23AccessibilityProperties7InvalidEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_4Heap17GarbageCollection4TypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_4Heap17GarbageCollection4TypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_4Page12ResourceTypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_4Page12ResourceTypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_4Page16CoordinateSystemEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_4Page16CoordinateSystemEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_6Memory12CategoryData4TypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_6Memory12CategoryData4TypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Console14ConsoleMessage4TypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Console14ConsoleMessage4TypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Console14ConsoleMessage5LevelEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Console14ConsoleMessage5LevelEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Console14ConsoleMessage6SourceEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Console14ConsoleMessage6SourceEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Network9Initiator4TypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Network9Initiator4TypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime12RemoteObject4TypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime12RemoteObject4TypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime12RemoteObject7SubtypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime12RemoteObject7SubtypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime13ObjectPreview4TypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime13ObjectPreview4TypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime13ObjectPreview7SubtypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime13ObjectPreview7SubtypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime15PropertyPreview4TypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime15PropertyPreview4TypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime15PropertyPreview7SubtypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime15PropertyPreview7SubtypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime15SyntaxErrorTypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_7Runtime15SyntaxErrorTypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_8Debugger16BreakpointAction4TypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_8Debugger16BreakpointAction4TypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_8Debugger5Scope4TypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_8Debugger5Scope4TypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_8Timeline10InstrumentEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_8Timeline10InstrumentEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_8Timeline9EventTypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_8Timeline9EventTypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_9IndexedDB3Key4TypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_9IndexedDB3Key4TypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_9IndexedDB7KeyPath4TypeEEESt8optionalIT_ERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZN9Inspector8Protocol16InspectorHelpers24parseEnumValueFromStringINS0_9IndexedDB7KeyPath4TypeEEESt8optionalIT_ERKN3WTF6StringE called");
    return NULL;
}

void* _ZNK10Deprecated11ScriptValue10isFunctionEv(void)
{
    if (verbose) puts("STUB: _ZNK10Deprecated11ScriptValue10isFunctionEv called");
    return NULL;
}

void* _ZNK10Deprecated11ScriptValue11isUndefinedEv(void)
{
    if (verbose) puts("STUB: _ZNK10Deprecated11ScriptValue11isUndefinedEv called");
    return NULL;
}

void* _ZNK10Deprecated11ScriptValue16toInspectorValueEPN3JSC9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK10Deprecated11ScriptValue16toInspectorValueEPN3JSC9ExecStateE called");
    return NULL;
}

void* _ZNK10Deprecated11ScriptValue6isNullEv(void)
{
    if (verbose) puts("STUB: _ZNK10Deprecated11ScriptValue6isNullEv called");
    return NULL;
}

void* _ZNK10Deprecated11ScriptValue7isEqualEPN3JSC9ExecStateERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK10Deprecated11ScriptValue7isEqualEPN3JSC9ExecStateERKS0_ called");
    return NULL;
}

void* _ZNK10Deprecated11ScriptValue8isObjectEv(void)
{
    if (verbose) puts("STUB: _ZNK10Deprecated11ScriptValue8isObjectEv called");
    return NULL;
}

void* _ZNK10Deprecated11ScriptValue8toStringEPN3JSC9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK10Deprecated11ScriptValue8toStringEPN3JSC9ExecStateE called");
    return NULL;
}

void* _ZNK10Deprecated11ScriptValue9getStringEPN3JSC9ExecStateERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZNK10Deprecated11ScriptValue9getStringEPN3JSC9ExecStateERN3WTF6StringE called");
    return NULL;
}

void* _ZNK14OpaqueJSString6stringEv(void)
{
    if (verbose) puts("STUB: _ZNK14OpaqueJSString6stringEv called");
    return NULL;
}

void* _ZNK3JSC10CodeOrigin4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC10CodeOrigin4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC10JSFunction10sourceCodeEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC10JSFunction10sourceCodeEv called");
    return NULL;
}

void* _ZNK3JSC10JSFunction23isHostFunctionNonInlineEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC10JSFunction23isHostFunctionNonInlineEv called");
    return NULL;
}

void* _ZNK3JSC11ArrayBuffer5sliceEi(void)
{
    if (verbose) puts("STUB: _ZNK3JSC11ArrayBuffer5sliceEi called");
    return NULL;
}

void* _ZNK3JSC11ArrayBuffer5sliceEii(void)
{
    if (verbose) puts("STUB: _ZNK3JSC11ArrayBuffer5sliceEii called");
    return NULL;
}

void* _ZNK3JSC11RegisterSet4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC11RegisterSet4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC11SlotVisitor18containsOpaqueRootEPv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC11SlotVisitor18containsOpaqueRootEPv called");
    return NULL;
}

void* _ZNK3JSC12DateInstance26calculateGregorianDateTimeEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC12DateInstance26calculateGregorianDateTimeEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC12DateInstance29calculateGregorianDateTimeUTCEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC12DateInstance29calculateGregorianDateTimeUTCEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC12JSRopeString11resolveRopeEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC12JSRopeString11resolveRopeEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC12JSRopeString25resolveRopeToAtomicStringEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC12JSRopeString25resolveRopeToAtomicStringEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC12JSRopeString33resolveRopeToExistingAtomicStringEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC12JSRopeString33resolveRopeToExistingAtomicStringEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC12PropertySlot12customGetterEPNS_9ExecStateENS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC12PropertySlot12customGetterEPNS_9ExecStateENS_12PropertyNameE called");
    return NULL;
}

void* _ZNK3JSC12PropertySlot14functionGetterEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC12PropertySlot14functionGetterEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC12PropertySlot20customAccessorGetterEPNS_9ExecStateENS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC12PropertySlot20customAccessorGetterEPNS_9ExecStateENS_12PropertyNameE called");
    return NULL;
}

void* _ZNK3JSC12StackVisitor5Frame12functionNameEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC12StackVisitor5Frame12functionNameEv called");
    return NULL;
}

void* _ZNK3JSC12StackVisitor5Frame20computeLineAndColumnERjS2_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC12StackVisitor5Frame20computeLineAndColumnERjS2_ called");
    return NULL;
}

void* _ZNK3JSC12StackVisitor5Frame8toStringEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC12StackVisitor5Frame8toStringEv called");
    return NULL;
}

void* _ZNK3JSC12StackVisitor5Frame9sourceURLEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC12StackVisitor5Frame9sourceURLEv called");
    return NULL;
}

void* _ZNK3JSC13JSArrayBuffer8isSharedEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC13JSArrayBuffer8isSharedEv called");
    return NULL;
}

void* _ZNK3JSC14JSGlobalObject22remoteDebuggingEnabledEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC14JSGlobalObject22remoteDebuggingEnabledEv called");
    return NULL;
}

void* _ZNK3JSC17DebuggerCallFrame12functionNameEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC17DebuggerCallFrame12functionNameEv called");
    return NULL;
}

void* _ZNK3JSC17DebuggerCallFrame19vmEntryGlobalObjectEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC17DebuggerCallFrame19vmEntryGlobalObjectEv called");
    return NULL;
}

void* _ZNK3JSC17DebuggerCallFrame4typeEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC17DebuggerCallFrame4typeEv called");
    return NULL;
}

void* _ZNK3JSC17DebuggerCallFrame8sourceIDEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC17DebuggerCallFrame8sourceIDEv called");
    return NULL;
}

void* _ZNK3JSC17DebuggerCallFrame9thisValueEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC17DebuggerCallFrame9thisValueEv called");
    return NULL;
}

void* _ZNK3JSC18BasicBlockLocation8dumpDataEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC18BasicBlockLocation8dumpDataEv called");
    return NULL;
}

void* _ZNK3JSC18PropertyDescriptor10enumerableEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC18PropertyDescriptor10enumerableEv called");
    return NULL;
}

void* _ZNK3JSC18PropertyDescriptor12configurableEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC18PropertyDescriptor12configurableEv called");
    return NULL;
}

void* _ZNK3JSC18PropertyDescriptor16isDataDescriptorEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC18PropertyDescriptor16isDataDescriptorEv called");
    return NULL;
}

void* _ZNK3JSC18PropertyDescriptor20isAccessorDescriptorEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC18PropertyDescriptor20isAccessorDescriptorEv called");
    return NULL;
}

void* _ZNK3JSC18PropertyDescriptor6getterEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC18PropertyDescriptor6getterEv called");
    return NULL;
}

void* _ZNK3JSC18PropertyDescriptor6setterEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC18PropertyDescriptor6setterEv called");
    return NULL;
}

void* _ZNK3JSC18PropertyDescriptor8writableEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC18PropertyDescriptor8writableEv called");
    return NULL;
}

void* _ZNK3JSC19ControlFlowProfiler8dumpDataEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC19ControlFlowProfiler8dumpDataEv called");
    return NULL;
}

void* _ZNK3JSC21MacroAssemblerCodeRef11disassemblyEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC21MacroAssemblerCodeRef11disassemblyEv called");
    return NULL;
}

void* _ZNK3JSC23VariableWriteFireDetail4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC23VariableWriteFireDetail4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC25JSInternalPromiseDeferred7promiseEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC25JSInternalPromiseDeferred7promiseEv called");
    return NULL;
}

void* _ZNK3JSC2B310CCallValue9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B310CCallValue9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B310FenceValue9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B310FenceValue9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B311MemoryValue14accessByteSizeEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B311MemoryValue14accessByteSizeEv called");
    return NULL;
}

void* _ZNK3JSC2B311MemoryValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B311MemoryValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B311MemoryValue9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B311MemoryValue9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value11addConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value11addConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value11addConstantERNS0_9ProcedureEi(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value11addConstantERNS0_9ProcedureEi called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value11divConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value11divConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value11modConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value11modConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value11mulConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value11mulConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value11negConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value11negConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value11shlConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value11shlConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value11subConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value11subConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value12iToDConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value12iToDConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value12iToFConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value12iToFConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value12rotLConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value12rotLConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value12rotRConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value12rotRConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value12sShrConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value12sShrConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value12uDivConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value12uDivConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value12uModConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value12uModConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value12zShrConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value12zShrConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value13aboveConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value13aboveConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value13belowConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value13belowConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value13bitOrConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value13bitOrConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value13equalConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value13equalConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value14bitAndConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value14bitAndConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value14bitXorConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value14bitXorConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value16checkAddConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value16checkAddConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value16checkMulConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value16checkMulConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value16checkNegConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value16checkNegConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value16checkSubConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value16checkSubConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value16lessThanConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value16lessThanConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value16notEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value16notEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value17lessEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value17lessEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value18aboveEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value18aboveEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value18belowEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value18belowEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value19bitwiseCastConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value19bitwiseCastConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value19greaterThanConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value19greaterThanConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value20greaterEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value20greaterEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B312Const32Value9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const32Value9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value11addConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value11addConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value11addConstantERNS0_9ProcedureEi(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value11addConstantERNS0_9ProcedureEi called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value11divConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value11divConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value11modConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value11modConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value11mulConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value11mulConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value11negConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value11negConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value11shlConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value11shlConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value11subConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value11subConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value12iToDConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value12iToDConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value12iToFConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value12iToFConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value12rotLConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value12rotLConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value12rotRConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value12rotRConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value12sShrConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value12sShrConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value12uDivConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value12uDivConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value12uModConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value12uModConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value12zShrConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value12zShrConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value13aboveConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value13aboveConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value13belowConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value13belowConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value13bitOrConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value13bitOrConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value13equalConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value13equalConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value14bitAndConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value14bitAndConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value14bitXorConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value14bitXorConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value16checkAddConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value16checkAddConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value16checkMulConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value16checkMulConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value16checkNegConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value16checkNegConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value16checkSubConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value16checkSubConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value16lessThanConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value16lessThanConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value16notEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value16notEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value17lessEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value17lessEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value18aboveEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value18aboveEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value18belowEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value18belowEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value19bitwiseCastConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value19bitwiseCastConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value19greaterThanConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value19greaterThanConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value20greaterEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value20greaterEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B312Const64Value9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312Const64Value9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B312UpsilonValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312UpsilonValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B312UpsilonValue9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B312UpsilonValue9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B313SlotBaseValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B313SlotBaseValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B313SlotBaseValue9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B313SlotBaseValue9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B313StackmapValue12dumpChildrenERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B313StackmapValue12dumpChildrenERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B313StackmapValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B313StackmapValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B313VariableValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B313VariableValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B313VariableValue9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B313VariableValue9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue11absConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue11absConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue11addConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue11addConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue11addConstantERNS0_9ProcedureEi(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue11addConstantERNS0_9ProcedureEi called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue11divConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue11divConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue11mulConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue11mulConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue11negConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue11negConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue11subConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue11subConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue12ceilConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue12ceilConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue12sqrtConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue12sqrtConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue13equalConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue13equalConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue13floorConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue13floorConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue14bitAndConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue14bitAndConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue16lessThanConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue16lessThanConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue16notEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue16notEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue17lessEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue17lessEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue19bitwiseCastConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue19bitwiseCastConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue19greaterThanConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue19greaterThanConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue20greaterEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue20greaterEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue21floatToDoubleConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue21floatToDoubleConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B315ConstFloatValue9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B315ConstFloatValue9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B316ArgumentRegValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ArgumentRegValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B316ArgumentRegValue9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ArgumentRegValue9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue11absConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue11absConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue11addConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue11addConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue11addConstantERNS0_9ProcedureEi(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue11addConstantERNS0_9ProcedureEi called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue11divConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue11divConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue11modConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue11modConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue11mulConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue11mulConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue11negConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue11negConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue11subConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue11subConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue12ceilConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue12ceilConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue12sqrtConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue12sqrtConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue13equalConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue13equalConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue13floorConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue13floorConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue14bitAndConstantERNS0_9ProcedureEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue14bitAndConstantERNS0_9ProcedureEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue16lessThanConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue16lessThanConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue16notEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue16notEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue17lessEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue17lessEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue19bitwiseCastConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue19bitwiseCastConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue19greaterThanConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue19greaterThanConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue20greaterEqualConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue20greaterEqualConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue21doubleToFloatConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue21doubleToFloatConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue24equalOrUnorderedConstantEPKNS0_5ValueE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue24equalOrUnorderedConstantEPKNS0_5ValueE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B316ConstDoubleValue9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316ConstDoubleValue9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B316WasmAddressValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316WasmAddressValue8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B316WasmAddressValue9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B316WasmAddressValue9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B324StackmapGenerationParams15successorLabelsEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B324StackmapGenerationParams15successorLabelsEv called");
    return NULL;
}

void* _ZNK3JSC2B324StackmapGenerationParams20unavailableRegistersEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B324StackmapGenerationParams20unavailableRegistersEv called");
    return NULL;
}

void* _ZNK3JSC2B324StackmapGenerationParams23fallsThroughToSuccessorEj(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B324StackmapGenerationParams23fallsThroughToSuccessorEj called");
    return NULL;
}

void* _ZNK3JSC2B324StackmapGenerationParams4procEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B324StackmapGenerationParams4procEv called");
    return NULL;
}

void* _ZNK3JSC2B33Air4Code19findFirstBlockIndexEj(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B33Air4Code19findFirstBlockIndexEj called");
    return NULL;
}

void* _ZNK3JSC2B33Air4Code4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B33Air4Code4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B35Value10asTriStateEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value10asTriStateEv called");
    return NULL;
}

void* _ZNK3JSC2B35Value11absConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value11absConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B35Value11addConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value11addConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value11addConstantERNS0_9ProcedureEi(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value11addConstantERNS0_9ProcedureEi called");
    return NULL;
}

void* _ZNK3JSC2B35Value11divConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value11divConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value11modConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value11modConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value11mulConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value11mulConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value11negConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value11negConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B35Value11returnsBoolEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value11returnsBoolEv called");
    return NULL;
}

void* _ZNK3JSC2B35Value11shlConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value11shlConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value11subConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value11subConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value12ceilConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value12ceilConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B35Value12dumpChildrenERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value12dumpChildrenERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B35Value12iToDConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value12iToDConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B35Value12iToFConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value12iToFConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B35Value12rotLConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value12rotLConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value12rotRConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value12rotRConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value12sShrConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value12sShrConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value12sqrtConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value12sqrtConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B35Value12uDivConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value12uDivConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value12uModConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value12uModConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value12zShrConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value12zShrConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value13aboveConstantEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value13aboveConstantEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value13belowConstantEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value13belowConstantEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value13bitOrConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value13bitOrConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value13equalConstantEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value13equalConstantEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value13floorConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value13floorConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B35Value14bitAndConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value14bitAndConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value14bitXorConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value14bitXorConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value14dumpSuccessorsEPKNS0_10BasicBlockERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value14dumpSuccessorsEPKNS0_10BasicBlockERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B35Value15invertedCompareERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value15invertedCompareERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B35Value16checkAddConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value16checkAddConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value16checkMulConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value16checkMulConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value16checkNegConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value16checkNegConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B35Value16checkSubConstantERNS0_9ProcedureEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value16checkSubConstantERNS0_9ProcedureEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value16lessThanConstantEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value16lessThanConstantEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value16notEqualConstantEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value16notEqualConstantEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value17lessEqualConstantEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value17lessEqualConstantEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value18aboveEqualConstantEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value18aboveEqualConstantEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value18belowEqualConstantEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value18belowEqualConstantEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value19bitwiseCastConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value19bitwiseCastConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B35Value19greaterThanConstantEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value19greaterThanConstantEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value20greaterEqualConstantEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value20greaterEqualConstantEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value21doubleToFloatConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value21doubleToFloatConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B35Value21floatToDoubleConstantERNS0_9ProcedureE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value21floatToDoubleConstantERNS0_9ProcedureE called");
    return NULL;
}

void* _ZNK3JSC2B35Value24equalOrUnorderedConstantEPKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value24equalOrUnorderedConstantEPKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B35Value3keyEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value3keyEv called");
    return NULL;
}

void* _ZNK3JSC2B35Value4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B35Value6isFreeEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value6isFreeEv called");
    return NULL;
}

void* _ZNK3JSC2B35Value7effectsEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value7effectsEv called");
    return NULL;
}

void* _ZNK3JSC2B35Value8deepDumpEPKNS0_9ProcedureERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value8deepDumpEPKNS0_9ProcedureERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B35Value8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value8dumpMetaERN3WTF12CommaPrinterERNS2_11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B35Value9cloneImplEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value9cloneImplEv called");
    return NULL;
}

void* _ZNK3JSC2B35Value9isRoundedEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B35Value9isRoundedEv called");
    return NULL;
}

void* _ZNK3JSC2B37Effects4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B37Effects4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B37EffectseqERKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B37EffectseqERKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B37EffectsneERKS1_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B37EffectsneERKS1_ called");
    return NULL;
}

void* _ZNK3JSC2B38ValueRep4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B38ValueRep4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B39HeapRange4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B39HeapRange4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B39Procedure15entrypointLabelEj(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B39Procedure15entrypointLabelEj called");
    return NULL;
}

void* _ZNK3JSC2B39Procedure19calleeSaveRegistersEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B39Procedure19calleeSaveRegistersEv called");
    return NULL;
}

void* _ZNK3JSC2B39Procedure4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B39Procedure4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC2B39Procedure9frameSizeEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC2B39Procedure9frameSizeEv called");
    return NULL;
}

void* _ZNK3JSC4Heap18isHeapSnapshottingEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC4Heap18isHeapSnapshottingEv called");
    return NULL;
}

void* _ZNK3JSC4Yarr17RegularExpression13matchedLengthEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC4Yarr17RegularExpression13matchedLengthEv called");
    return NULL;
}

void* _ZNK3JSC4Yarr17RegularExpression5matchERKN3WTF6StringEiPi(void)
{
    if (verbose) puts("STUB: _ZNK3JSC4Yarr17RegularExpression5matchERKN3WTF6StringEiPi called");
    return NULL;
}

void* _ZNK3JSC4Yarr17RegularExpression7isValidEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC4Yarr17RegularExpression7isValidEv called");
    return NULL;
}

void* _ZNK3JSC4Yarr17RegularExpression9searchRevERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC4Yarr17RegularExpression9searchRevERKN3WTF6StringE called");
    return NULL;
}

void* _ZNK3JSC6DOMJIT12AbstractHeap11shallowDumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC6DOMJIT12AbstractHeap11shallowDumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC6DOMJIT12AbstractHeap4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC6DOMJIT12AbstractHeap4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC6DOMJIT12AbstractHeap8deepDumpERN3WTF11PrintStreamEj(void)
{
    if (verbose) puts("STUB: _ZNK3JSC6DOMJIT12AbstractHeap8deepDumpERN3WTF11PrintStreamEj called");
    return NULL;
}

void* _ZNK3JSC6DOMJIT9HeapRange4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC6DOMJIT9HeapRange4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC6JSCell11toPrimitiveEPNS_9ExecStateENS_22PreferredPrimitiveTypeE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC6JSCell11toPrimitiveEPNS_9ExecStateENS_22PreferredPrimitiveTypeE called");
    return NULL;
}

void* _ZNK3JSC6JSCell12toObjectSlowEPNS_9ExecStateEPNS_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC6JSCell12toObjectSlowEPNS_9ExecStateEPNS_14JSGlobalObjectE called");
    return NULL;
}

void* _ZNK3JSC6JSCell8toNumberEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC6JSCell8toNumberEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC6JSCell9getStringEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC6JSCell9getStringEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC6JSCell9getStringEPNS_9ExecStateERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC6JSCell9getStringEPNS_9ExecStateERN3WTF6StringE called");
    return NULL;
}

void* _ZNK3JSC7ArgList8getSliceEiRS0_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC7ArgList8getSliceEiRS0_ called");
    return NULL;
}

void* _ZNK3JSC7JSValue14toThisSlowCaseEPNS_9ExecStateENS_8ECMAModeE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC7JSValue14toThisSlowCaseEPNS_9ExecStateENS_8ECMAModeE called");
    return NULL;
}

void* _ZNK3JSC7JSValue16toNumberSlowCaseEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC7JSValue16toNumberSlowCaseEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC7JSValue16toObjectSlowCaseEPNS_9ExecStateEPNS_14JSGlobalObjectE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC7JSValue16toObjectSlowCaseEPNS_9ExecStateEPNS_14JSGlobalObjectE called");
    return NULL;
}

void* _ZNK3JSC7JSValue16toStringSlowCaseEPNS_9ExecStateEb(void)
{
    if (verbose) puts("STUB: _ZNK3JSC7JSValue16toStringSlowCaseEPNS_9ExecStateEb called");
    return NULL;
}

void* _ZNK3JSC7JSValue19synthesizePrototypeEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC7JSValue19synthesizePrototypeEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC7JSValue19toWTFStringSlowCaseEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC7JSValue19toWTFStringSlowCaseEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC7JSValue20toIntegerPreserveNaNEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC7JSValue20toIntegerPreserveNaNEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC7JSValue4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC7JSValue4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC7JSValue9toIntegerEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC7JSValue9toIntegerEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC8Debugger13isBlacklistedEm(void)
{
    if (verbose) puts("STUB: _ZNK3JSC8Debugger13isBlacklistedEm called");
    return NULL;
}

void* _ZNK3JSC8JSObject11hasPropertyEPNS_9ExecStateENS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC8JSObject11hasPropertyEPNS_9ExecStateENS_12PropertyNameE called");
    return NULL;
}

void* _ZNK3JSC8JSObject11hasPropertyEPNS_9ExecStateEj(void)
{
    if (verbose) puts("STUB: _ZNK3JSC8JSObject11hasPropertyEPNS_9ExecStateEj called");
    return NULL;
}

void* _ZNK3JSC8JSObject11toPrimitiveEPNS_9ExecStateENS_22PreferredPrimitiveTypeE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC8JSObject11toPrimitiveEPNS_9ExecStateENS_22PreferredPrimitiveTypeE called");
    return NULL;
}

void* _ZNK3JSC8JSObject21findPropertyHashEntryENS_12PropertyNameE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC8JSObject21findPropertyHashEntryENS_12PropertyNameE called");
    return NULL;
}

void* _ZNK3JSC8JSObject8toNumberEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC8JSObject8toNumberEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC8JSObject8toStringEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC8JSObject8toStringEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC8JSString13equalSlowCaseEPNS_9ExecStateEPS0_(void)
{
    if (verbose) puts("STUB: _ZNK3JSC8JSString13equalSlowCaseEPNS_9ExecStateEPS0_ called");
    return NULL;
}

void* _ZNK3JSC8Profiler8Database4saveEPKc(void)
{
    if (verbose) puts("STUB: _ZNK3JSC8Profiler8Database4saveEPKc called");
    return NULL;
}

void* _ZNK3JSC8Profiler8Database4toJSEPNS_9ExecStateE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC8Profiler8Database4toJSEPNS_9ExecStateE called");
    return NULL;
}

void* _ZNK3JSC8Profiler8Database6toJSONEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC8Profiler8Database6toJSONEv called");
    return NULL;
}

void* _ZNK3JSC9ClassInfo35hasStaticSetterOrReadonlyPropertiesEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC9ClassInfo35hasStaticSetterOrReadonlyPropertiesEv called");
    return NULL;
}

void* _ZNK3JSC9CodeBlock26reoptimizationRetryCounterEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC9CodeBlock26reoptimizationRetryCounterEv called");
    return NULL;
}

void* _ZNK3JSC9CodeBlock4dumpERN3WTF11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3JSC9CodeBlock4dumpERN3WTF11PrintStreamE called");
    return NULL;
}

void* _ZNK3JSC9Structure43anyObjectInChainMayInterceptIndexedAccessesEv(void)
{
    if (verbose) puts("STUB: _ZNK3JSC9Structure43anyObjectInChainMayInterceptIndexedAccessesEv called");
    return NULL;
}

void* _ZNK3WTF10StringImpl10startsWithEPKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl10startsWithEPKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringImpl10startsWithEPKcjb(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl10startsWithEPKcjb called");
    return NULL;
}

void* _ZNK3WTF10StringImpl10startsWithERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl10startsWithERKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringImpl10startsWithEt(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl10startsWithEt called");
    return NULL;
}

void* _ZNK3WTF10StringImpl11sizeInBytesEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl11sizeInBytesEv called");
    return NULL;
}

void* _ZNK3WTF10StringImpl12hashSlowCaseEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl12hashSlowCaseEv called");
    return NULL;
}

void* _ZNK3WTF10StringImpl12utf8ForRangeEjjNS_14ConversionModeE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl12utf8ForRangeEjjNS_14ConversionModeE called");
    return NULL;
}

void* _ZNK3WTF10StringImpl14concurrentHashEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl14concurrentHashEv called");
    return NULL;
}

void* _ZNK3WTF10StringImpl16hasInfixEndingAtERKS0_j(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl16hasInfixEndingAtERKS0_j called");
    return NULL;
}

void* _ZNK3WTF10StringImpl18hasInfixStartingAtERKS0_j(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl18hasInfixStartingAtERKS0_j called");
    return NULL;
}

void* _ZNK3WTF10StringImpl21findIgnoringASCIICaseEPKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl21findIgnoringASCIICaseEPKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringImpl21findIgnoringASCIICaseEPKS0_j(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl21findIgnoringASCIICaseEPKS0_j called");
    return NULL;
}

void* _ZNK3WTF10StringImpl21findIgnoringASCIICaseERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl21findIgnoringASCIICaseERKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringImpl21findIgnoringASCIICaseERKS0_j(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl21findIgnoringASCIICaseERKS0_j called");
    return NULL;
}

void* _ZNK3WTF10StringImpl25endsWithIgnoringASCIICaseEPKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl25endsWithIgnoringASCIICaseEPKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringImpl25endsWithIgnoringASCIICaseERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl25endsWithIgnoringASCIICaseERKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringImpl27startsWithIgnoringASCIICaseEPKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl27startsWithIgnoringASCIICaseEPKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringImpl27startsWithIgnoringASCIICaseERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl27startsWithIgnoringASCIICaseERKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringImpl4utf8ENS_14ConversionModeE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl4utf8ENS_14ConversionModeE called");
    return NULL;
}

void* _ZNK3WTF10StringImpl8endsWithEPKcjb(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl8endsWithEPKcjb called");
    return NULL;
}

void* _ZNK3WTF10StringImpl8endsWithEt(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringImpl8endsWithEt called");
    return NULL;
}

void* _ZNK3WTF10StringView10startsWithERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView10startsWithERKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringView14createNSStringEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView14createNSStringEv called");
    return NULL;
}

void* _ZNK3WTF10StringView16GraphemeClusters8IteratordeEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView16GraphemeClusters8IteratordeEv called");
    return NULL;
}

void* _ZNK3WTF10StringView16GraphemeClusters8IteratoreqERKS2_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView16GraphemeClusters8IteratoreqERKS2_ called");
    return NULL;
}

void* _ZNK3WTF10StringView16GraphemeClusters8IteratorneERKS2_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView16GraphemeClusters8IteratorneERKS2_ called");
    return NULL;
}

void* _ZNK3WTF10StringView21findIgnoringASCIICaseERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView21findIgnoringASCIICaseERKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringView21findIgnoringASCIICaseERKS0_j(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView21findIgnoringASCIICaseERKS0_j called");
    return NULL;
}

void* _ZNK3WTF10StringView25containsIgnoringASCIICaseERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView25containsIgnoringASCIICaseERKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringView25containsIgnoringASCIICaseERKS0_j(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView25containsIgnoringASCIICaseERKS0_j called");
    return NULL;
}

void* _ZNK3WTF10StringView25endsWithIgnoringASCIICaseERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView25endsWithIgnoringASCIICaseERKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringView27startsWithIgnoringASCIICaseERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView27startsWithIgnoringASCIICaseERKS0_ called");
    return NULL;
}

void* _ZNK3WTF10StringView28createCFStringWithoutCopyingEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView28createCFStringWithoutCopyingEv called");
    return NULL;
}

void* _ZNK3WTF10StringView28createNSStringWithoutCopyingEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView28createNSStringWithoutCopyingEv called");
    return NULL;
}

void* _ZNK3WTF10StringView4findES0_j(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView4findES0_j called");
    return NULL;
}

void* _ZNK3WTF10StringView4utf8ENS_14ConversionModeE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView4utf8ENS_14ConversionModeE called");
    return NULL;
}

void* _ZNK3WTF10StringView8endsWithERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF10StringView8endsWithERKS0_ called");
    return NULL;
}

void* _ZNK3WTF12AtomicString23convertToASCIILowercaseEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF12AtomicString23convertToASCIILowercaseEv called");
    return NULL;
}

void* _ZNK3WTF12AtomicString23convertToASCIIUppercaseEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF12AtomicString23convertToASCIIUppercaseEv called");
    return NULL;
}

void* _ZNK3WTF12SchedulePaireqERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF12SchedulePaireqERKS0_ called");
    return NULL;
}

void* _ZNK3WTF13DecimalNumber15toStringDecimalEPhj(void)
{
    if (verbose) puts("STUB: _ZNK3WTF13DecimalNumber15toStringDecimalEPhj called");
    return NULL;
}

void* _ZNK3WTF13DecimalNumber19toStringExponentialEPhj(void)
{
    if (verbose) puts("STUB: _ZNK3WTF13DecimalNumber19toStringExponentialEPhj called");
    return NULL;
}

void* _ZNK3WTF13DecimalNumber28bufferLengthForStringDecimalEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF13DecimalNumber28bufferLengthForStringDecimalEv called");
    return NULL;
}

void* _ZNK3WTF13DecimalNumber32bufferLengthForStringExponentialEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF13DecimalNumber32bufferLengthForStringExponentialEv called");
    return NULL;
}

void* _ZNK3WTF13MonotonicTime19approximateWallTimeEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF13MonotonicTime19approximateWallTimeEv called");
    return NULL;
}

void* _ZNK3WTF13MonotonicTime4dumpERNS_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF13MonotonicTime4dumpERNS_11PrintStreamE called");
    return NULL;
}

void* _ZNK3WTF13StringBuilder11reifyStringEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF13StringBuilder11reifyStringEv called");
    return NULL;
}

void* _ZNK3WTF13StringBuilder9canShrinkEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF13StringBuilder9canShrinkEv called");
    return NULL;
}

void* _ZNK3WTF16RunLoopTimerBase8isActiveEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF16RunLoopTimerBase8isActiveEv called");
    return NULL;
}

void* _ZNK3WTF17double_conversion23DoubleToStringConverter13ToExponentialEdiPNS0_13StringBuilderE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF17double_conversion23DoubleToStringConverter13ToExponentialEdiPNS0_13StringBuilderE called");
    return NULL;
}

void* _ZNK3WTF19MetaAllocatorHandle4dumpERNS_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF19MetaAllocatorHandle4dumpERNS_11PrintStreamE called");
    return NULL;
}

void* _ZNK3WTF24TimeWithDynamicClockType13monotonicTimeEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF24TimeWithDynamicClockType13monotonicTimeEv called");
    return NULL;
}

void* _ZNK3WTF24TimeWithDynamicClockType16nowWithSameClockEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF24TimeWithDynamicClockType16nowWithSameClockEv called");
    return NULL;
}

void* _ZNK3WTF24TimeWithDynamicClockType19approximateWallTimeEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF24TimeWithDynamicClockType19approximateWallTimeEv called");
    return NULL;
}

void* _ZNK3WTF24TimeWithDynamicClockType24approximateMonotonicTimeEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF24TimeWithDynamicClockType24approximateMonotonicTimeEv called");
    return NULL;
}

void* _ZNK3WTF24TimeWithDynamicClockType4dumpERNS_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF24TimeWithDynamicClockType4dumpERNS_11PrintStreamE called");
    return NULL;
}

void* _ZNK3WTF24TimeWithDynamicClockType8wallTimeEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF24TimeWithDynamicClockType8wallTimeEv called");
    return NULL;
}

void* _ZNK3WTF24TimeWithDynamicClockTypegeERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF24TimeWithDynamicClockTypegeERKS0_ called");
    return NULL;
}

void* _ZNK3WTF24TimeWithDynamicClockTypegtERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF24TimeWithDynamicClockTypegtERKS0_ called");
    return NULL;
}

void* _ZNK3WTF24TimeWithDynamicClockTypeleERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF24TimeWithDynamicClockTypeleERKS0_ called");
    return NULL;
}

void* _ZNK3WTF24TimeWithDynamicClockTypeltERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF24TimeWithDynamicClockTypeltERKS0_ called");
    return NULL;
}

void* _ZNK3WTF24TimeWithDynamicClockTypemiERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF24TimeWithDynamicClockTypemiERKS0_ called");
    return NULL;
}

void* _ZNK3WTF6String11toIntStrictEPbi(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String11toIntStrictEPbi called");
    return NULL;
}

void* _ZNK3WTF6String12toUIntStrictEPbi(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String12toUIntStrictEPbi called");
    return NULL;
}

void* _ZNK3WTF6String13toInt64StrictEPbi(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String13toInt64StrictEPbi called");
    return NULL;
}

void* _ZNK3WTF6String14createCFStringEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String14createCFStringEv called");
    return NULL;
}

void* _ZNK3WTF6String14toIntPtrStrictEPbi(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String14toIntPtrStrictEPbi called");
    return NULL;
}

void* _ZNK3WTF6String14toUInt64StrictEPbi(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String14toUInt64StrictEPbi called");
    return NULL;
}

void* _ZNK3WTF6String15stripWhiteSpaceEPFbtE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String15stripWhiteSpaceEPFbtE called");
    return NULL;
}

void* _ZNK3WTF6String15stripWhiteSpaceEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String15stripWhiteSpaceEv called");
    return NULL;
}

void* _ZNK3WTF6String16removeCharactersEPFbtE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String16removeCharactersEPFbtE called");
    return NULL;
}

void* _ZNK3WTF6String18simplifyWhiteSpaceEPFbtE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String18simplifyWhiteSpaceEPFbtE called");
    return NULL;
}

void* _ZNK3WTF6String18simplifyWhiteSpaceEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String18simplifyWhiteSpaceEv called");
    return NULL;
}

void* _ZNK3WTF6String19characterStartingAtEj(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String19characterStartingAtEj called");
    return NULL;
}

void* _ZNK3WTF6String20substringSharingImplEjj(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String20substringSharingImplEjj called");
    return NULL;
}

void* _ZNK3WTF6String23convertToASCIILowercaseEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String23convertToASCIILowercaseEv called");
    return NULL;
}

void* _ZNK3WTF6String23convertToASCIIUppercaseEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String23convertToASCIIUppercaseEv called");
    return NULL;
}

void* _ZNK3WTF6String27isSafeToSendToAnotherThreadEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String27isSafeToSendToAnotherThreadEv called");
    return NULL;
}

void* _ZNK3WTF6String28convertToLowercaseWithLocaleERKNS_12AtomicStringE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String28convertToLowercaseWithLocaleERKNS_12AtomicStringE called");
    return NULL;
}

void* _ZNK3WTF6String28convertToUppercaseWithLocaleERKNS_12AtomicStringE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String28convertToUppercaseWithLocaleERKNS_12AtomicStringE called");
    return NULL;
}

void* _ZNK3WTF6String29charactersWithNullTerminationEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String29charactersWithNullTerminationEv called");
    return NULL;
}

void* _ZNK3WTF6String31convertToLowercaseWithoutLocaleEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String31convertToLowercaseWithoutLocaleEv called");
    return NULL;
}

void* _ZNK3WTF6String31convertToUppercaseWithoutLocaleEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String31convertToUppercaseWithoutLocaleEv called");
    return NULL;
}

void* _ZNK3WTF6String4utf8ENS_14ConversionModeE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String4utf8ENS_14ConversionModeE called");
    return NULL;
}

void* _ZNK3WTF6String4utf8Ev(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String4utf8Ev called");
    return NULL;
}

void* _ZNK3WTF6String57convertToLowercaseWithoutLocaleStartingAtFailingIndex8BitEj(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String57convertToLowercaseWithoutLocaleStartingAtFailingIndex8BitEj called");
    return NULL;
}

void* _ZNK3WTF6String5asciiEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String5asciiEv called");
    return NULL;
}

void* _ZNK3WTF6String5splitERKS0_bRNS_6VectorIS0_Lm0ENS_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String5splitERKS0_bRNS_6VectorIS0_Lm0ENS_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZNK3WTF6String5splitEtbRNS_6VectorIS0_Lm0ENS_15CrashOnOverflowELm16EEE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String5splitEtbRNS_6VectorIS0_Lm0ENS_15CrashOnOverflowELm16EEE called");
    return NULL;
}

void* _ZNK3WTF6String5toIntEPb(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String5toIntEPb called");
    return NULL;
}

void* _ZNK3WTF6String6latin1Ev(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String6latin1Ev called");
    return NULL;
}

void* _ZNK3WTF6String6toUIntEPb(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String6toUIntEPb called");
    return NULL;
}

void* _ZNK3WTF6String7toFloatEPb(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String7toFloatEPb called");
    return NULL;
}

void* _ZNK3WTF6String7toInt64EPb(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String7toInt64EPb called");
    return NULL;
}

void* _ZNK3WTF6String8foldCaseEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String8foldCaseEv called");
    return NULL;
}

void* _ZNK3WTF6String8toDoubleEPb(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String8toDoubleEPb called");
    return NULL;
}

void* _ZNK3WTF6String8toIntPtrEPb(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String8toIntPtrEPb called");
    return NULL;
}

void* _ZNK3WTF6String8toUInt64EPb(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String8toUInt64EPb called");
    return NULL;
}

void* _ZNK3WTF6String9substringEjj(void)
{
    if (verbose) puts("STUB: _ZNK3WTF6String9substringEjj called");
    return NULL;
}

void* _ZNK3WTF7CString4hashEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF7CString4hashEv called");
    return NULL;
}

void* _ZNK3WTF7RunLoop9TimerBase8isActiveEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF7RunLoop9TimerBase8isActiveEv called");
    return NULL;
}

void* _ZNK3WTF7Seconds4dumpERNS_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF7Seconds4dumpERNS_11PrintStreamE called");
    return NULL;
}

void* _ZNK3WTF7SecondsmiENS_13MonotonicTimeE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF7SecondsmiENS_13MonotonicTimeE called");
    return NULL;
}

void* _ZNK3WTF7SecondsmiENS_8WallTimeE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF7SecondsmiENS_8WallTimeE called");
    return NULL;
}

void* _ZNK3WTF7SecondsmiERKNS_24TimeWithDynamicClockTypeE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF7SecondsmiERKNS_24TimeWithDynamicClockTypeE called");
    return NULL;
}

void* _ZNK3WTF7SecondsplENS_13MonotonicTimeE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF7SecondsplENS_13MonotonicTimeE called");
    return NULL;
}

void* _ZNK3WTF7SecondsplENS_8WallTimeE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF7SecondsplENS_8WallTimeE called");
    return NULL;
}

void* _ZNK3WTF7SecondsplERKNS_24TimeWithDynamicClockTypeE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF7SecondsplERKNS_24TimeWithDynamicClockTypeE called");
    return NULL;
}

void* _ZNK3WTF8Collator11collateUTF8EPKcS2_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF8Collator11collateUTF8EPKcS2_ called");
    return NULL;
}

void* _ZNK3WTF8Collator7collateENS_10StringViewES1_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF8Collator7collateENS_10StringViewES1_ called");
    return NULL;
}

void* _ZNK3WTF8WallTime24approximateMonotonicTimeEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF8WallTime24approximateMonotonicTimeEv called");
    return NULL;
}

void* _ZNK3WTF8WallTime4dumpERNS_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF8WallTime4dumpERNS_11PrintStreamE called");
    return NULL;
}

void* _ZNK3WTF9BitVector12bitCountSlowEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9BitVector12bitCountSlowEv called");
    return NULL;
}

void* _ZNK3WTF9BitVector12hashSlowCaseEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9BitVector12hashSlowCaseEv called");
    return NULL;
}

void* _ZNK3WTF9BitVector14equalsSlowCaseERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9BitVector14equalsSlowCaseERKS0_ called");
    return NULL;
}

void* _ZNK3WTF9BitVector4dumpERNS_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9BitVector4dumpERNS_11PrintStreamE called");
    return NULL;
}

void* _ZNK3WTF9MediaTime4dumpERNS_11PrintStreamE(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9MediaTime4dumpERNS_11PrintStreamE called");
    return NULL;
}

void* _ZNK3WTF9MediaTime7compareERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9MediaTime7compareERKS0_ called");
    return NULL;
}

void* _ZNK3WTF9MediaTime7toFloatEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9MediaTime7toFloatEv called");
    return NULL;
}

void* _ZNK3WTF9MediaTime8toDoubleEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9MediaTime8toDoubleEv called");
    return NULL;
}

void* _ZNK3WTF9MediaTime9isBetweenERKS0_S2_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9MediaTime9isBetweenERKS0_S2_ called");
    return NULL;
}

void* _ZNK3WTF9MediaTimecvbEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9MediaTimecvbEv called");
    return NULL;
}

void* _ZNK3WTF9MediaTimemiERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9MediaTimemiERKS0_ called");
    return NULL;
}

void* _ZNK3WTF9MediaTimemlEi(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9MediaTimemlEi called");
    return NULL;
}

void* _ZNK3WTF9MediaTimengEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9MediaTimengEv called");
    return NULL;
}

void* _ZNK3WTF9MediaTimentEv(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9MediaTimentEv called");
    return NULL;
}

void* _ZNK3WTF9MediaTimeplERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK3WTF9MediaTimeplERKS0_ called");
    return NULL;
}

void* _ZNK9Inspector14ConsoleMessage11scriptStateEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14ConsoleMessage11scriptStateEv called");
    return NULL;
}

void* _ZNK9Inspector14ConsoleMessage13argumentCountEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14ConsoleMessage13argumentCountEv called");
    return NULL;
}

void* _ZNK9Inspector14ConsoleMessage7isEqualEPS0_(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14ConsoleMessage7isEqualEPS0_ called");
    return NULL;
}

void* _ZNK9Inspector14FrontendRouter12sendResponseERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14FrontendRouter12sendResponseERKN3WTF6StringE called");
    return NULL;
}

void* _ZNK9Inspector14FrontendRouter16hasLocalFrontendEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14FrontendRouter16hasLocalFrontendEv called");
    return NULL;
}

void* _ZNK9Inspector14FrontendRouter17hasRemoteFrontendEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14FrontendRouter17hasRemoteFrontendEv called");
    return NULL;
}

void* _ZNK9Inspector14FrontendRouter9sendEventERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14FrontendRouter9sendEventERKN3WTF6StringE called");
    return NULL;
}

void* _ZNK9Inspector14InjectedScript10wrapObjectEN3JSC7JSValueERKN3WTF6StringEb(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InjectedScript10wrapObjectEN3JSC7JSValueERKN3WTF6StringEb called");
    return NULL;
}

void* _ZNK9Inspector14InjectedScript12previewValueEN3JSC7JSValueE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InjectedScript12previewValueEN3JSC7JSValueE called");
    return NULL;
}

void* _ZNK9Inspector14InjectedScript14findObjectByIdERKN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InjectedScript14findObjectByIdERKN3WTF6StringE called");
    return NULL;
}

void* _ZNK9Inspector14InjectedScript14wrapCallFramesEN3JSC7JSValueE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InjectedScript14wrapCallFramesEN3JSC7JSValueE called");
    return NULL;
}

void* _ZNK9Inspector14InjectedScript9wrapTableEN3JSC7JSValueES2_(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InjectedScript9wrapTableEN3JSC7JSValueES2_ called");
    return NULL;
}

void* _ZNK9Inspector14InspectorValue12toJSONStringEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InspectorValue12toJSONStringEv called");
    return NULL;
}

void* _ZNK9Inspector14InspectorValue8asDoubleERd(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InspectorValue8asDoubleERd called");
    return NULL;
}

void* _ZNK9Inspector14InspectorValue8asDoubleERf(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InspectorValue8asDoubleERf called");
    return NULL;
}

void* _ZNK9Inspector14InspectorValue8asStringERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InspectorValue8asStringERN3WTF6StringE called");
    return NULL;
}

void* _ZNK9Inspector14InspectorValue9asBooleanERb(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InspectorValue9asBooleanERb called");
    return NULL;
}

void* _ZNK9Inspector14InspectorValue9asIntegerERi(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InspectorValue9asIntegerERi called");
    return NULL;
}

void* _ZNK9Inspector14InspectorValue9asIntegerERj(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InspectorValue9asIntegerERj called");
    return NULL;
}

void* _ZNK9Inspector14InspectorValue9asIntegerERl(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InspectorValue9asIntegerERl called");
    return NULL;
}

void* _ZNK9Inspector14InspectorValue9asIntegerERm(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InspectorValue9asIntegerERm called");
    return NULL;
}

void* _ZNK9Inspector14InspectorValue9asIntegerERx(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InspectorValue9asIntegerERx called");
    return NULL;
}

void* _ZNK9Inspector14InspectorValue9asIntegerERy(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InspectorValue9asIntegerERy called");
    return NULL;
}

void* _ZNK9Inspector14InspectorValue9writeJSONERN3WTF13StringBuilderE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector14InspectorValue9writeJSONERN3WTF13StringBuilderE called");
    return NULL;
}

void* _ZNK9Inspector15AsyncStackTrace20buildInspectorObjectEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15AsyncStackTrace20buildInspectorObjectEv called");
    return NULL;
}

void* _ZNK9Inspector15AsyncStackTrace8isLockedEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15AsyncStackTrace8isLockedEv called");
    return NULL;
}

void* _ZNK9Inspector15AsyncStackTrace9isPendingEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15AsyncStackTrace9isPendingEv called");
    return NULL;
}

void* _ZNK9Inspector15RemoteInspector16listingForTargetERKNS_24RemoteControllableTargetE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15RemoteInspector16listingForTargetERKNS_24RemoteControllableTargetE called");
    return NULL;
}

void* _ZNK9Inspector15RemoteInspector26listingForAutomationTargetERKNS_22RemoteAutomationTargetE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15RemoteInspector26listingForAutomationTargetERKNS_22RemoteAutomationTargetE called");
    return NULL;
}

void* _ZNK9Inspector15RemoteInspector26listingForInspectionTargetERKNS_22RemoteInspectionTargetE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15RemoteInspector26listingForInspectionTargetERKNS_22RemoteInspectionTargetE called");
    return NULL;
}

void* _ZNK9Inspector15ScriptArguments10argumentAtEm(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15ScriptArguments10argumentAtEm called");
    return NULL;
}

void* _ZNK9Inspector15ScriptArguments11globalStateEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15ScriptArguments11globalStateEv called");
    return NULL;
}

void* _ZNK9Inspector15ScriptArguments7isEqualEPS0_(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15ScriptArguments7isEqualEPS0_ called");
    return NULL;
}

void* _ZNK9Inspector15ScriptCallFrame20buildInspectorObjectEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15ScriptCallFrame20buildInspectorObjectEv called");
    return NULL;
}

void* _ZNK9Inspector15ScriptCallFrame7isEqualERKS0_(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15ScriptCallFrame7isEqualERKS0_ called");
    return NULL;
}

void* _ZNK9Inspector15ScriptCallFrame8isNativeEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15ScriptCallFrame8isNativeEv called");
    return NULL;
}

void* _ZNK9Inspector15ScriptCallStack19buildInspectorArrayEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15ScriptCallStack19buildInspectorArrayEv called");
    return NULL;
}

void* _ZNK9Inspector15ScriptCallStack23firstNonNativeCallFrameEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15ScriptCallStack23firstNonNativeCallFrameEv called");
    return NULL;
}

void* _ZNK9Inspector15ScriptCallStack2atEm(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15ScriptCallStack2atEm called");
    return NULL;
}

void* _ZNK9Inspector15ScriptCallStack4sizeEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15ScriptCallStack4sizeEv called");
    return NULL;
}

void* _ZNK9Inspector15ScriptCallStack7isEqualEPS0_(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector15ScriptCallStack7isEqualEPS0_ called");
    return NULL;
}

void* _ZNK9Inspector17BackendDispatcher12CallbackBase8isActiveEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector17BackendDispatcher12CallbackBase8isActiveEv called");
    return NULL;
}

void* _ZNK9Inspector17BackendDispatcher8isActiveEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector17BackendDispatcher8isActiveEv called");
    return NULL;
}

void* _ZNK9Inspector17ScriptDebugServer36handleExceptionInBreakpointConditionEPN3JSC9ExecStateEPNS1_9ExceptionE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector17ScriptDebugServer36handleExceptionInBreakpointConditionEPN3JSC9ExecStateEPNS1_9ExceptionE called");
    return NULL;
}

void* _ZNK9Inspector18InjectedScriptBase20injectedScriptObjectEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector18InjectedScriptBase20injectedScriptObjectEv called");
    return NULL;
}

void* _ZNK9Inspector18InjectedScriptBase27callFunctionWithEvalEnabledERN10Deprecated18ScriptFunctionCallERb(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector18InjectedScriptBase27callFunctionWithEvalEnabledERN10Deprecated18ScriptFunctionCallERb called");
    return NULL;
}

void* _ZNK9Inspector18InjectedScriptBase31hasAccessToInspectedScriptStateEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector18InjectedScriptBase31hasAccessToInspectedScriptStateEv called");
    return NULL;
}

void* _ZNK9Inspector18InspectorArrayBase3getEm(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector18InspectorArrayBase3getEm called");
    return NULL;
}

void* _ZNK9Inspector18InspectorArrayBase9writeJSONERN3WTF13StringBuilderE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector18InspectorArrayBase9writeJSONERN3WTF13StringBuilderE called");
    return NULL;
}

void* _ZNK9Inspector19InspectorObjectBase10getBooleanERKN3WTF6StringERb(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector19InspectorObjectBase10getBooleanERKN3WTF6StringERb called");
    return NULL;
}

void* _ZNK9Inspector19InspectorObjectBase8getArrayERKN3WTF6StringERNS1_6RefPtrINS_14InspectorArrayEEE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector19InspectorObjectBase8getArrayERKN3WTF6StringERNS1_6RefPtrINS_14InspectorArrayEEE called");
    return NULL;
}

void* _ZNK9Inspector19InspectorObjectBase8getValueERKN3WTF6StringERNS1_6RefPtrINS_14InspectorValueEEE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector19InspectorObjectBase8getValueERKN3WTF6StringERNS1_6RefPtrINS_14InspectorValueEEE called");
    return NULL;
}

void* _ZNK9Inspector19InspectorObjectBase9getObjectERKN3WTF6StringERNS1_6RefPtrINS_15InspectorObjectEEE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector19InspectorObjectBase9getObjectERKN3WTF6StringERNS1_6RefPtrINS_15InspectorObjectEEE called");
    return NULL;
}

void* _ZNK9Inspector19InspectorObjectBase9getStringERKN3WTF6StringERS2_(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector19InspectorObjectBase9getStringERKN3WTF6StringERS2_ called");
    return NULL;
}

void* _ZNK9Inspector19InspectorObjectBase9writeJSONERN3WTF13StringBuilderE(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector19InspectorObjectBase9writeJSONERN3WTF13StringBuilderE called");
    return NULL;
}

void* _ZNK9Inspector22InspectorDebuggerAgent17breakpointsActiveEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector22InspectorDebuggerAgent17breakpointsActiveEv called");
    return NULL;
}

void* _ZNK9Inspector22InspectorDebuggerAgent8isPausedEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector22InspectorDebuggerAgent8isPausedEv called");
    return NULL;
}

void* _ZNK9Inspector22RemoteInspectionTarget20remoteControlAllowedEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector22RemoteInspectionTarget20remoteControlAllowedEv called");
    return NULL;
}

void* _ZNK9Inspector28InspectorScriptProfilerAgent18isAlreadyProfilingEv(void)
{
    if (verbose) puts("STUB: _ZNK9Inspector28InspectorScriptProfilerAgent18isAlreadyProfilingEv called");
    return NULL;
}

void* _ZNKR3WTF6String12isolatedCopyEv(void)
{
    if (verbose) puts("STUB: _ZNKR3WTF6String12isolatedCopyEv called");
    return NULL;
}

void* _ZNO3WTF6String12isolatedCopyEv(void)
{
    if (verbose) puts("STUB: _ZNO3WTF6String12isolatedCopyEv called");
    return NULL;
}

void* _ZThn16_N9Inspector14InspectorAgent11initializedERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector14InspectorAgent11initializedERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector14InspectorAgent6enableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector14InspectorAgent6enableERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector14InspectorAgent7disableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector14InspectorAgent7disableERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector14InspectorAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector14InspectorAgentD0Ev called");
    return NULL;
}

void* _ZThn16_N9Inspector14InspectorAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector14InspectorAgentD1Ev called");
    return NULL;
}

void* _ZThn16_N9Inspector18InspectorHeapAgent10getPreviewERN3WTF6StringEiPNS_8Protocol9OptOutputIS2_EERNS1_6RefPtrINS4_8Debugger15FunctionDetailsEEERNS8_INS4_7Runtime13ObjectPreviewEEE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector18InspectorHeapAgent10getPreviewERN3WTF6StringEiPNS_8Protocol9OptOutputIS2_EERNS1_6RefPtrINS4_8Debugger15FunctionDetailsEEERNS8_INS4_7Runtime13ObjectPreviewEEE called");
    return NULL;
}

void* _ZThn16_N9Inspector18InspectorHeapAgent12stopTrackingERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector18InspectorHeapAgent12stopTrackingERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector18InspectorHeapAgent13startTrackingERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector18InspectorHeapAgent13startTrackingERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector18InspectorHeapAgent15getRemoteObjectERN3WTF6StringEiPKS2_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector18InspectorHeapAgent15getRemoteObjectERN3WTF6StringEiPKS2_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEE called");
    return NULL;
}

void* _ZThn16_N9Inspector18InspectorHeapAgent2gcERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector18InspectorHeapAgent2gcERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector18InspectorHeapAgent6enableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector18InspectorHeapAgent6enableERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector18InspectorHeapAgent7disableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector18InspectorHeapAgent7disableERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector18InspectorHeapAgent8snapshotERN3WTF6StringEPdPS2_(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector18InspectorHeapAgent8snapshotERN3WTF6StringEPdPS2_ called");
    return NULL;
}

void* _ZThn16_N9Inspector18InspectorHeapAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector18InspectorHeapAgentD0Ev called");
    return NULL;
}

void* _ZThn16_N9Inspector18InspectorHeapAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector18InspectorHeapAgentD1Ev called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorConsoleAgent13clearMessagesERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorConsoleAgent13clearMessagesERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorConsoleAgent6enableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorConsoleAgent6enableERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorConsoleAgent7disableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorConsoleAgent7disableERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorConsoleAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorConsoleAgentD0Ev called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorConsoleAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorConsoleAgentD1Ev called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent10saveResultERN3WTF6StringERKNS_15InspectorObjectEPKiPNS_8Protocol9OptOutputIiEE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent10saveResultERN3WTF6StringERKNS_15InspectorObjectEPKiPNS_8Protocol9OptOutputIiEE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent13getPropertiesERN3WTF6StringERKS2_PKbS7_RNS1_6RefPtrINS_8Protocol5ArrayINS9_7Runtime18PropertyDescriptorEEEEERNS8_INSA_INSB_26InternalPropertyDescriptorEEEEE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent13getPropertiesERN3WTF6StringERKS2_PKbS7_RNS1_6RefPtrINS_8Protocol5ArrayINS9_7Runtime18PropertyDescriptorEEEEERNS8_INSA_INSB_26InternalPropertyDescriptorEEEEE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent13releaseObjectERN3WTF6StringERKS2_(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent13releaseObjectERN3WTF6StringERKS2_ called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent14callFunctionOnERN3WTF6StringERKS2_S5_PKNS_14InspectorArrayEPKbSA_SA_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNSC_9OptOutputIbEE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent14callFunctionOnERN3WTF6StringERKS2_S5_PKNS_14InspectorArrayEPKbSA_SA_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNSC_9OptOutputIbEE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent14getBasicBlocksERN3WTF6StringERKS2_RNS1_6RefPtrINS_8Protocol5ArrayINS7_7Runtime10BasicBlockEEEEE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent14getBasicBlocksERN3WTF6StringERKS2_RNS1_6RefPtrINS_8Protocol5ArrayINS7_7Runtime10BasicBlockEEEEE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent18enableTypeProfilerERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent18enableTypeProfilerERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent18releaseObjectGroupERN3WTF6StringERKS2_(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent18releaseObjectGroupERN3WTF6StringERKS2_ called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent19disableTypeProfilerERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent19disableTypeProfilerERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent20getCollectionEntriesERN3WTF6StringERKS2_PS4_PKiS8_RNS1_6RefPtrINS_8Protocol5ArrayINSA_7Runtime15CollectionEntryEEEEE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent20getCollectionEntriesERN3WTF6StringERKS2_PS4_PKiS8_RNS1_6RefPtrINS_8Protocol5ArrayINSA_7Runtime15CollectionEntryEEEEE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent24getDisplayablePropertiesERN3WTF6StringERKS2_PKbRNS1_6RefPtrINS_8Protocol5ArrayINS9_7Runtime18PropertyDescriptorEEEEERNS8_INSA_INSB_26InternalPropertyDescriptorEEEEE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent24getDisplayablePropertiesERN3WTF6StringERKS2_PKbRNS1_6RefPtrINS_8Protocol5ArrayINS9_7Runtime18PropertyDescriptorEEEEERNS8_INSA_INSB_26InternalPropertyDescriptorEEEEE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent25enableControlFlowProfilerERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent25enableControlFlowProfilerERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent26disableControlFlowProfilerERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent26disableControlFlowProfilerERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent36getRuntimeTypesForVariablesAtOffsetsERN3WTF6StringERKNS_14InspectorArrayERNS1_6RefPtrINS_8Protocol5ArrayINS8_7Runtime15TypeDescriptionEEEEE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent36getRuntimeTypesForVariablesAtOffsetsERN3WTF6StringERKNS_14InspectorArrayERNS1_6RefPtrINS_8Protocol5ArrayINS8_7Runtime15TypeDescriptionEEEEE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent5parseERN3WTF6StringERKS2_PNS_8Protocol7Runtime15SyntaxErrorTypeEPNS6_9OptOutputIS2_EERNS1_6RefPtrINS7_10ErrorRangeEEE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent5parseERN3WTF6StringERKS2_PNS_8Protocol7Runtime15SyntaxErrorTypeEPNS6_9OptOutputIS2_EERNS1_6RefPtrINS7_10ErrorRangeEEE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgent8evaluateERN3WTF6StringERKS2_PS4_PKbS8_PKiS8_S8_S8_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNSC_9OptOutputIbEEPNSH_IiEE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgent8evaluateERN3WTF6StringERKS2_PS4_PKbS8_PKiS8_S8_S8_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNSC_9OptOutputIbEEPNSH_IiEE called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgentD0Ev called");
    return NULL;
}

void* _ZThn16_N9Inspector21InspectorRuntimeAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector21InspectorRuntimeAgentD1Ev called");
    return NULL;
}

void* _ZThn16_N9Inspector22InspectorDebuggerAgent11didContinueEv(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector22InspectorDebuggerAgent11didContinueEv called");
    return NULL;
}

void* _ZThn16_N9Inspector22InspectorDebuggerAgent14didParseSourceEmRKNS_19ScriptDebugListener6ScriptE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector22InspectorDebuggerAgent14didParseSourceEmRKNS_19ScriptDebugListener6ScriptE called");
    return NULL;
}

void* _ZThn16_N9Inspector22InspectorDebuggerAgent19failedToParseSourceERKN3WTF6StringES4_iiS4_(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector22InspectorDebuggerAgent19failedToParseSourceERKN3WTF6StringES4_iiS4_ called");
    return NULL;
}

void* _ZThn16_N9Inspector22InspectorDebuggerAgent21breakpointActionProbeERN3JSC9ExecStateERKNS_22ScriptBreakpointActionEjjNS1_7JSValueE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector22InspectorDebuggerAgent21breakpointActionProbeERN3JSC9ExecStateERKNS_22ScriptBreakpointActionEjjNS1_7JSValueE called");
    return NULL;
}

void* _ZThn16_N9Inspector22InspectorDebuggerAgent21breakpointActionSoundEi(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector22InspectorDebuggerAgent21breakpointActionSoundEi called");
    return NULL;
}

void* _ZThn16_N9Inspector22InspectorDebuggerAgent8didPauseERN3JSC9ExecStateENS1_7JSValueES4_(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector22InspectorDebuggerAgent8didPauseERN3JSC9ExecStateENS1_7JSValueES4_ called");
    return NULL;
}

void* _ZThn16_N9Inspector22InspectorDebuggerAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector22InspectorDebuggerAgentD0Ev called");
    return NULL;
}

void* _ZThn16_N9Inspector22InspectorDebuggerAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector22InspectorDebuggerAgentD1Ev called");
    return NULL;
}

void* _ZThn16_N9Inspector28InspectorScriptProfilerAgent12stopTrackingERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector28InspectorScriptProfilerAgent12stopTrackingERN3WTF6StringE called");
    return NULL;
}

void* _ZThn16_N9Inspector28InspectorScriptProfilerAgent13startTrackingERN3WTF6StringEPKb(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector28InspectorScriptProfilerAgent13startTrackingERN3WTF6StringEPKb called");
    return NULL;
}

void* _ZThn16_N9Inspector28InspectorScriptProfilerAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector28InspectorScriptProfilerAgentD0Ev called");
    return NULL;
}

void* _ZThn16_N9Inspector28InspectorScriptProfilerAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZThn16_N9Inspector28InspectorScriptProfilerAgentD1Ev called");
    return NULL;
}

void* _ZThn24_N9Inspector18InspectorHeapAgent17didGarbageCollectEN3JSC15CollectionScopeE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector18InspectorHeapAgent17didGarbageCollectEN3JSC15CollectionScopeE called");
    return NULL;
}

void* _ZThn24_N9Inspector18InspectorHeapAgent18willGarbageCollectEv(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector18InspectorHeapAgent18willGarbageCollectEv called");
    return NULL;
}

void* _ZThn24_N9Inspector18InspectorHeapAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector18InspectorHeapAgentD0Ev called");
    return NULL;
}

void* _ZThn24_N9Inspector18InspectorHeapAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector18InspectorHeapAgentD1Ev called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent13setBreakpointERN3WTF6StringERKNS_15InspectorObjectEPS5_PS2_RNS1_6RefPtrINS_8Protocol8Debugger8LocationEEE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent13setBreakpointERN3WTF6StringERKNS_15InspectorObjectEPS5_PS2_RNS1_6RefPtrINS_8Protocol8Debugger8LocationEEE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent15getScriptSourceERN3WTF6StringERKS2_PS2_(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent15getScriptSourceERN3WTF6StringERKS2_PS2_ called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent15searchInContentERN3WTF6StringERKS2_S5_PKbS7_RNS1_6RefPtrINS_8Protocol5ArrayINS9_12GenericTypes11SearchMatchEEEEE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent15searchInContentERN3WTF6StringERKS2_S5_PKbS7_RNS1_6RefPtrINS_8Protocol5ArrayINS9_12GenericTypes11SearchMatchEEEEE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent16removeBreakpointERN3WTF6StringERKS2_(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent16removeBreakpointERN3WTF6StringERKS2_ called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent17setOverlayMessageERN3WTF6StringEPKS2_(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent17setOverlayMessageERN3WTF6StringEPKS2_ called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent18continueToLocationERN3WTF6StringERKNS_15InspectorObjectE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent18continueToLocationERN3WTF6StringERKNS_15InspectorObjectE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent18getFunctionDetailsERN3WTF6StringERKS2_RNS1_6RefPtrINS_8Protocol8Debugger15FunctionDetailsEEE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent18getFunctionDetailsERN3WTF6StringERKS2_RNS1_6RefPtrINS_8Protocol8Debugger15FunctionDetailsEEE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent18setBreakpointByUrlERN3WTF6StringEiPKS2_S5_PKiPKNS_15InspectorObjectEPS2_RNS1_6RefPtrINS_8Protocol5ArrayINSD_8Debugger8LocationEEEEE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent18setBreakpointByUrlERN3WTF6StringEiPKS2_S5_PKiPKNS_15InspectorObjectEPS2_RNS1_6RefPtrINS_8Protocol5ArrayINSD_8Debugger8LocationEEEEE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent19evaluateOnCallFrameERN3WTF6StringERKS2_S5_PS4_PKbS8_S8_S8_S8_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNSA_9OptOutputIbEEPNSF_IiEE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent19evaluateOnCallFrameERN3WTF6StringERKS2_S5_PS4_PKbS8_S8_S8_S8_RNS1_6RefPtrINS_8Protocol7Runtime12RemoteObjectEEEPNSA_9OptOutputIbEEPNSF_IiEE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent20setBreakpointsActiveERN3WTF6StringEb(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent20setBreakpointsActiveERN3WTF6StringEb called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent20setPauseOnAssertionsERN3WTF6StringEb(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent20setPauseOnAssertionsERN3WTF6StringEb called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent20setPauseOnExceptionsERN3WTF6StringERKS2_(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent20setPauseOnExceptionsERN3WTF6StringERKS2_ called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent23setAsyncStackTraceDepthERN3WTF6StringEi(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent23setAsyncStackTraceDepthERN3WTF6StringEi called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent24continueUntilNextRunLoopERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent24continueUntilNextRunLoopERN3WTF6StringE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent5pauseERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent5pauseERN3WTF6StringE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent6enableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent6enableERN3WTF6StringE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent6resumeERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent6resumeERN3WTF6StringE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent7disableERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent7disableERN3WTF6StringE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent7stepOutERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent7stepOutERN3WTF6StringE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent8stepIntoERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent8stepIntoERN3WTF6StringE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgent8stepOverERN3WTF6StringE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgent8stepOverERN3WTF6StringE called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgentD0Ev called");
    return NULL;
}

void* _ZThn24_N9Inspector22InspectorDebuggerAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector22InspectorDebuggerAgentD1Ev called");
    return NULL;
}

void* _ZThn24_N9Inspector28InspectorScriptProfilerAgent17didEvaluateScriptEdN3JSC15ProfilingReasonE(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector28InspectorScriptProfilerAgent17didEvaluateScriptEdN3JSC15ProfilingReasonE called");
    return NULL;
}

void* _ZThn24_N9Inspector28InspectorScriptProfilerAgent18willEvaluateScriptEv(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector28InspectorScriptProfilerAgent18willEvaluateScriptEv called");
    return NULL;
}

void* _ZThn24_N9Inspector28InspectorScriptProfilerAgentD0Ev(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector28InspectorScriptProfilerAgentD0Ev called");
    return NULL;
}

void* _ZThn24_N9Inspector28InspectorScriptProfilerAgentD1Ev(void)
{
    if (verbose) puts("STUB: _ZThn24_N9Inspector28InspectorScriptProfilerAgentD1Ev called");
    return NULL;
}

void* _ZThn24_NK9Inspector28InspectorScriptProfilerAgent18isAlreadyProfilingEv(void)
{
    if (verbose) puts("STUB: _ZThn24_NK9Inspector28InspectorScriptProfilerAgent18isAlreadyProfilingEv called");
    return NULL;
}
