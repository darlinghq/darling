// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static OSErr selector(OSType code, long* response)
{
	*response = (long) code;
	return noErr;
}

static Boolean textAtIndex(UInt32 index, void* list, void* refcon, CFStringRef* result, UCTypeSelectOptions* options)
{
	*result = index == 0 ? CFSTR("a") : CFSTR("b");
	*options = 0;
	return true;
}

static unsigned assertions;
static void handleAssert(OSType sig, UInt32 opts, const char* assertion, const char* exception, const char* error,
	const char* file, long line, void* value, ConstStr255Param output)
{
	if (value == &assertions && line == 5 && output[0])
		++assertions;
}

static void* remote(void* context) { return context; }

static void debugOption(SInt32 selector, UInt32 command, Boolean* enabled)
{
	*enabled = selector == 7 && command == 1;
}

int main(void)
{
	long response;
	SelectorFunctionUPP sel = NewSelectorFunctionUPP(selector);
	CHECK(InvokeSelectorFunctionUPP(47, &response, sel) == noErr && response == 47);
	DisposeSelectorFunctionUPP(sel);

	CFStringRef item = NULL;
	UCTypeSelectOptions options = 0;
	IndexToUCStringUPP index = NewIndexToUCStringUPP(textAtIndex);
	CHECK(InvokeIndexToUCStringUPP(1, NULL, NULL, &item, &options, index) && CFEqual(item, CFSTR("b")));
	DisposeIndexToUCStringUPP(index);

	const Str255 message = {1, 'x'};
	DebugAssertOutputHandlerUPP handler = NewDebugAssertOutputHandlerUPP(handleAssert);
	InvokeDebugAssertOutputHandlerUPP(0, 0, "", "", "", "", 5, &assertions, message, handler);
	CHECK(assertions == 1);
	InstallDebugAssertOutputHandler(handler);
	DebugAssert(0, 0, "assertion", "", "", "test", 5, &assertions);
	InstallDebugAssertOutputHandler(NULL);
	DisposeDebugAssertOutputHandlerUPP(handler);
	CHECK(assertions == 2);
	Boolean enabled = false;
	DebugComponentCallbackUPP debugUPP = NewDebugComponentCallbackUPP(debugOption);
	InvokeDebugComponentCallbackUPP(7, 1, &enabled, debugUPP);
	DisposeDebugComponentCallbackUPP(debugUPP);
	CHECK(enabled);

	CHECK(MPRemoteCallCFM(remote, &assertions, kMPAnyRemoteContext) == &assertions);
	CHECK(MPRemoteCallCFM(NULL, NULL, kMPAnyRemoteContext) == NULL);
	UInt8 bytes[2] = {0x12, 0x34};
	MPDataToCode(bytes, sizeof(bytes));
	MakeDataExecutable(bytes, sizeof(bytes));
	CHECK(bytes[0] == 0x12 && bytes[1] == 0x34);
	OSErr status = WriteParam();
	CHECK(status == noErr || status == prWrErr);
	status = InitUtil();
	CHECK(status == noErr || status == prInitErr);

	ThreadID thread, current;
	CHECK(MacGetCurrentThread(&thread) == noErr && GetCurrentThread(&current) == noErr && thread == current);
	CHECK(MacGetCurrentThread(NULL) == paramErr);

	CHECK(S64BitwiseNot(0) == -1 && U64BitwiseNot(0) == ~(UInt64) 0);
	CHECK(U32SetU(((UInt64) 1 << 32) + 32) == 32);
	CHECK(MacCompareString(message, message, NULL) == 0);
	Str15 key = {1, 'x'};
	Handle base, value;
	CHECK(PtrToHand("x", &base, 1) == noErr);
	CHECK(PtrToHand("y", &value, 1) == noErr);
	CHECK(MacReplaceText(base, value, key) == 1 && GetHandleSize(base) == 1 && **base == 'y');
	DisposeHandle(base);
	DisposeHandle(value);

	// Under a debugger these calls can trap. Run them in a child.
	for (int named = 0; named < 2; ++named)
	{
		pid_t child = fork();
		CHECK(child != -1);
		if (child == 0)
		{
			// the trap must not leave a core file behind
			const struct rlimit none = {0, 0};
			setrlimit(RLIMIT_CORE, &none);
			if (named)
				SysBreakStr(message);
			else
				SysBreak();
			_exit(0);
		}
		int status;
		CHECK(waitpid(child, &status, 0) == child);
		CHECK((WIFEXITED(status) && WEXITSTATUS(status) == 0) || (WIFSIGNALED(status) && WTERMSIG(status) == SIGTRAP));
	}
	return 0;
}
