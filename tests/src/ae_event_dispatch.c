// Copyright (C) 2026 Lubos Dolezel
//
// AE: the procedure pointers of the event handler callback, the special handler dispatch
// table (the pre-dispatch handler), and the order in which the application's dispatch table is searched: the
// most specific entry only.
// Events are sent by the process to itself with AESend() and wait for the reply, which runs the handlers in
// the calling thread. Contract: Apple Event Manager Reference (AEInstallEventHandler, AEInstallSpecialHandler).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#define kClass 'tstC'
#define kID 'tstI'

static char g_calls[64];
static int g_callCount;
static OSErr g_preResult = errAEEventNotHandled, g_exactResult = noErr, g_classResult = noErr, g_wildResult = noErr;

static void note(char c)
{
	if (g_callCount < (int) sizeof(g_calls) - 1)
		g_calls[g_callCount++] = c;
	g_calls[g_callCount] = 0;
}

static OSErr preHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon) { note('p'); return g_preResult; }
static OSErr exactHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	note('e');
	CHECK(refcon == (SRefCon) 0x1234);
	return g_exactResult;
}
static OSErr classHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon) { note('c'); return g_classResult; }
static OSErr wildHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon) { note('w'); return g_wildResult; }

static OSStatus send(AEEventClass cls, AEEventID id)
{
	SInt32 pid = getpid();
	AEDesc target;
	AppleEvent event, reply;

	AECreateDesc(typeKernelProcessID, &pid, sizeof(pid), &target);
	AECreateAppleEvent(cls, id, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	AEDisposeDesc(&target);
	g_callCount = 0;
	g_calls[0] = 0;
	OSStatus status = AESendMessage(&event, &reply, kAEWaitReply, kAEDefaultTimeout);
	if (status == noErr) {
		SInt32 error = 0;
		DescType type;
		Size size;
		// The error of the handler comes back as keyErrorNumber
		if (AEGetParamPtr(&reply, keyErrorNumber, typeSInt32, &type, &error, sizeof(error), &size) == noErr)
			status = error;
		AEDisposeDesc(&reply);
	}
	AEDisposeDesc(&event);
	return status;
}

static void test_upps(void)
{
	AEEventHandlerUPP upp = NewAEEventHandlerUPP(exactHandler);
	CHECK(upp != NULL);
	g_callCount = 0;
	CHECK(InvokeAEEventHandlerUPP(NULL, NULL, (SRefCon) 0x1234, upp) == noErr);
	CHECK(strcmp(g_calls, "e") == 0);
	DisposeAEEventHandlerUPP(upp);
}

static void test_special_handlers(void)
{
	AEEventHandlerUPP handler = NULL;

	CHECK(AEGetSpecialHandler(keyPreDispatch, &handler, false) == errAEHandlerNotFound);
	CHECK(handler == NULL);
	CHECK(AEInstallSpecialHandler(keyPreDispatch, preHandler, false) == noErr);
	CHECK(AEGetSpecialHandler(keyPreDispatch, &handler, false) == noErr && handler == preHandler);
	// Another table
	CHECK(AEGetSpecialHandler(keyPreDispatch, &handler, true) == errAEHandlerNotFound);
	// A handler that is not the installed one does not remove it, and the call succeeds
	CHECK(AERemoveSpecialHandler(keyPreDispatch, wildHandler, false) == noErr);
	CHECK(AEGetSpecialHandler(keyPreDispatch, &handler, false) == noErr);
	CHECK(AERemoveSpecialHandler(keyPreDispatch, preHandler, false) == noErr);
	CHECK(AEGetSpecialHandler(keyPreDispatch, &handler, false) == errAEHandlerNotFound);
	CHECK(AERemoveSpecialHandler(keyPreDispatch, NULL, false) == errAEHandlerNotFound);
	// NULL names the entry by its class alone
	CHECK(AEInstallSpecialHandler(keyPreDispatch, preHandler, false) == noErr);
	CHECK(AERemoveSpecialHandler(keyPreDispatch, NULL, false) == noErr);
}

static void test_dispatch(void)
{
	// Nothing installed
	CHECK(send(kClass, kID) == errAEEventNotHandled);

	CHECK(AEInstallEventHandler(kClass, kID, exactHandler, (SRefCon) 0x1234, false) == noErr);
	CHECK(AEInstallEventHandler(kClass, typeWildCard, classHandler, 0, false) == noErr);
	CHECK(AEInstallEventHandler(typeWildCard, typeWildCard, wildHandler, 0, false) == noErr);

	// The exact entry is the one that is called
	CHECK(send(kClass, kID) == noErr);
	CHECK(strcmp(g_calls, "e") == 0);

	// Only the best entry is called: its errAEEventNotHandled is the answer (the next table is the system's)
	g_exactResult = errAEEventNotHandled;
	CHECK(send(kClass, kID) == errAEEventNotHandled);
	CHECK(strcmp(g_calls, "e") == 0);

	// Another error is the answer too
	g_exactResult = errAEWrongDataType;
	CHECK(send(kClass, kID) == errAEWrongDataType);
	CHECK(strcmp(g_calls, "e") == 0);
	g_exactResult = noErr;

	// An event of another ID is for the class entry
	CHECK(send(kClass, 'othr') == noErr);
	CHECK(strcmp(g_calls, "c") == 0);
	// Another class: the entry for any class and ID
	CHECK(send('othc', kID) == noErr);
	CHECK(strcmp(g_calls, "w") == 0);

	// The pre-dispatch handler is first; it handles the event unless it answers errAEEventNotHandled
	CHECK(AEInstallSpecialHandler(keyPreDispatch, preHandler, false) == noErr);
	CHECK(send(kClass, kID) == noErr);
	CHECK(strcmp(g_calls, "pe") == 0);
	g_preResult = noErr;
	CHECK(send(kClass, kID) == noErr);
	CHECK(strcmp(g_calls, "p") == 0);
	g_preResult = errAEEventNotHandled;
	CHECK(AERemoveSpecialHandler(keyPreDispatch, preHandler, false) == noErr);

	// A handler that is not the installed one does not remove the entry
	CHECK(AERemoveEventHandler(kClass, kID, wildHandler, false) == noErr);
	CHECK(send(kClass, kID) == noErr && strcmp(g_calls, "e") == 0);

	// Removed entries are not called
	CHECK(AERemoveEventHandler(kClass, kID, exactHandler, false) == noErr);
	CHECK(send(kClass, kID) == noErr);
	CHECK(strcmp(g_calls, "c") == 0);
	CHECK(AERemoveEventHandler(kClass, typeWildCard, classHandler, false) == noErr);
	CHECK(AERemoveEventHandler(typeWildCard, typeWildCard, wildHandler, false) == noErr);
	CHECK(send(kClass, kID) == errAEEventNotHandled);
}

int main(void)
{
	test_upps();
	test_special_handlers();
	test_dispatch();
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
