#ifndef _CS_DEBUGGING_H
#define _CS_DEBUGGING_H
#include <CoreServices/MacTypes.h>
#include <AssertMacros.h>

#ifdef __cplusplus
extern "C" {
#endif

extern void DebugAssert(OSType componentSignature, UInt32 options, const char *assertionString,
	const char *exceptionLabelString, const char *errorString, const char *fileName,
	long lineNumber, void *value);

typedef void(*DebugAssertOutputHandlerProcPtr)(OSType componentSignature, UInt32 options, const char *assertionString,
	const char *exceptionLabelString, const char *errorString, const char *fileName,
	long lineNumber, void *value, ConstStr255Param outputMsg);
typedef DebugAssertOutputHandlerProcPtr DebugAssertOutputHandlerUPP;

#if !__LP64__
typedef void (*DebugComponentCallbackProcPtr)(SInt32 optionSelectorNum, UInt32 command, Boolean* optionSetting);
typedef DebugComponentCallbackProcPtr DebugComponentCallbackUPP;
enum { kComponentDebugOption = 0, kGetDebugOption = 1, kSetDebugOption = 2 };
OSStatus NewDebugComponent(OSType componentSignature, ConstStr255Param componentName, DebugComponentCallbackUPP componentCallback);
OSStatus NewDebugOption(OSType componentSignature, SInt32 optionSelectorNum, ConstStr255Param optionName);
OSStatus DisposeDebugComponent(OSType componentSignature);
OSStatus GetDebugComponentInfo(UInt32 index, OSType* componentSignature, Str255 componentName);
OSStatus GetDebugOptionInfo(UInt32 index, OSType componentSignature, SInt32* optionSelectorNum, Str255 optionName, Boolean* optionSetting);
OSStatus SetDebugOptionValue(OSType componentSignature, SInt32 optionSelectorNum, Boolean newOptionSetting);
DebugComponentCallbackUPP NewDebugComponentCallbackUPP(DebugComponentCallbackProcPtr userRoutine);
void DisposeDebugComponentCallbackUPP(DebugComponentCallbackUPP userUPP);
void InvokeDebugComponentCallbackUPP(SInt32 optionSelectorNum, UInt32 command, Boolean* optionSetting,
	DebugComponentCallbackUPP userUPP);

DebugAssertOutputHandlerUPP NewDebugAssertOutputHandlerUPP(DebugAssertOutputHandlerProcPtr userRoutine);
void DisposeDebugAssertOutputHandlerUPP(DebugAssertOutputHandlerUPP userUPP);
void InvokeDebugAssertOutputHandlerUPP(OSType componentSignature, UInt32 options, const char* assertionString,
	const char* exceptionLabelString, const char* errorString, const char* fileName, long lineNumber, void* value,
	ConstStr255Param outputMsg, DebugAssertOutputHandlerUPP userUPP);
#endif

extern void InstallDebugAssertOutputHandler(DebugAssertOutputHandlerUPP handler);

extern UInt32 TaskLevel(void);

extern void DebugStr(ConstStr255Param msg);
// Enters the debugger, like DebugStr without a message
extern void Debugger(void);

extern const char* GetMacOSStatusErrorString(OSStatus err);
extern const char* GetMacOSStatusCommentString(OSStatus err);

#ifdef __cplusplus
}
#endif

#endif
