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

typedef void(*DebugAssertOutputHandlerUPP)(OSType componentSignature, UInt32 options, const char *assertionString,
	const char *exceptionLabelString, const char *errorString, const char *fileName,
	long lineNumber, ConstStr255Param outputMsg);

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
