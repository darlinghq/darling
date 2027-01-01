// Copyright (C) 2026 Lubos Dolezel
//
// AE: the current event while a handler runs, suspending and resuming it, installed coercion handlers, arrays and
// the interaction level. Events are sent by the process to itself. Contract: Apple Event Manager Reference
// (AEGetTheCurrentEvent, AESuspendTheCurrentEvent, AEResumeTheCurrentEvent, AEInstallCoercionHandler, AEPutArray,
// AEGetArray, AEInteractWithUser).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#define kClass 'tstC'
#define kCurrent 'curr'
#define kSuspend 'susp'

static AppleEvent g_savedEvent, g_savedReply;
static int g_resumed;

static OSErr currentHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	AppleEvent current;
	CHECK(AEGetTheCurrentEvent(&current) == noErr);
	CHECK(current.descriptorType == event->descriptorType && current.dataHandle == event->dataHandle);
	// This process sent the event, so it may interact at any level
	CHECK(AESetInteractionAllowed(kAEInteractWithSelf) == noErr);
	CHECK(AEInteractWithUser(kAEDefaultTimeout, NULL, NULL) == noErr);
	CHECK(AESetInteractionAllowed(kAEInteractWithLocal) == noErr);
	return noErr;
}

static OSErr suspendHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	CHECK(AEDuplicateDesc(event, &g_savedEvent) == noErr);
	g_savedReply = *reply;
	// The copy is not the current event: nothing happens
	CHECK(AESuspendTheCurrentEvent(&g_savedEvent) == noErr);
	AEDisposeDesc(&g_savedEvent);
	g_savedEvent = *event;
	CHECK(AESuspendTheCurrentEvent(event) == noErr);
	return noErr;
}

static OSErr resumeHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	AppleEvent current;
	CHECK(refcon == (SRefCon) 0x55);
	CHECK(AEGetTheCurrentEvent(&current) == noErr);
	CHECK(current.dataHandle == event->dataHandle);
	g_resumed++;
	return noErr;
}

static OSStatus send(AEEventID id, AESendMode mode)
{
	SInt32 pid = getpid();
	AEDesc target;
	AppleEvent event, reply;

	AECreateDesc(typeKernelProcessID, &pid, sizeof(pid), &target);
	AECreateAppleEvent(kClass, id, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	AEDisposeDesc(&target);
	OSStatus status = AESendMessage(&event, &reply, mode, kAEDefaultTimeout);
	AEDisposeDesc(&event);
	if (status != errAETimeout)
		AEDisposeDesc(&reply);
	return status;
}

static void test_current_event(void)
{
	AppleEvent current;

	CHECK(AEGetTheCurrentEvent(&current) == noErr);
	CHECK(current.descriptorType == typeNull && current.dataHandle == NULL);
	CHECK(AEInstallEventHandler(kClass, kCurrent, currentHandler, 0, false) == noErr);
	CHECK(send(kCurrent, kAEWaitReply) == noErr);
	CHECK(AEGetTheCurrentEvent(&current) == noErr);
	CHECK(current.descriptorType == typeNull);

	CHECK(AEInstallEventHandler(kClass, kSuspend, suspendHandler, 0, false) == noErr);
	// A process that suspends its own event does not leave the sender waiting
	CHECK(send(kSuspend, kAEWaitReply) == errAETimeout);
	CHECK(AEResumeTheCurrentEvent(&g_savedEvent, &g_savedReply, resumeHandler, (SRefCon) 0x55) == noErr);
	CHECK(g_resumed == 1);
	CHECK(AEResumeTheCurrentEvent(&g_savedEvent, &g_savedReply, (AEEventHandlerUPP) kAENoDispatch, 0) != noErr);
}

static int g_coercions;

static OSErr coerceFromDesc(const AEDesc* desc, DescType toType, SRefCon refcon, AEDesc* result)
{
	SInt32 value = 0;
	CHECK(refcon == (SRefCon) 7);
	g_coercions++;
	AEGetDescData(desc, &value, sizeof(value));
	value++;
	return AECreateDesc(toType, &value, sizeof(value), result);
}

static OSErr coerceFromPtr(DescType type, const void* data, Size size, DescType toType, SRefCon refcon, AEDesc* result)
{
	g_coercions++;
	CHECK(type == 'frmP' && size == 4 && memcmp(data, "abcd", 4) == 0);
	return AECreateDesc(toType, "ptr!", 4, result);
}

static void test_coercion_handlers(void)
{
	SInt32 one = 1, value = 0;
	AEDesc desc, result;
	AECoercionHandlerUPP handler = NULL;
	SRefCon refcon = 0;
	Boolean isDesc = false;
	char text[4] = { 0 };

	AECreateDesc('frmD', &one, sizeof(one), &desc);
	CHECK(AECoerceDesc(&desc, 'toTy', &result) == errAECoercionFail);
	CHECK(AEInstallCoercionHandler('frmD', 'toTy', NewAECoerceDescUPP(coerceFromDesc), (SRefCon) 7, true, false) == noErr);
	CHECK(AEGetCoercionHandler('frmD', 'toTy', &handler, &refcon, &isDesc, false) == noErr);
	CHECK(handler == coerceFromDesc && refcon == (SRefCon) 7 && isDesc);
	CHECK(AECoerceDesc(&desc, 'toTy', &result) == noErr);
	CHECK(result.descriptorType == 'toTy' && AEGetDescData(&result, &value, sizeof(value)) == noErr && value == 2);
	AEDisposeDesc(&result);
	CHECK(AERemoveCoercionHandler('frmD', 'toTy', coerceFromDesc, false) == noErr);
	CHECK(AECoerceDesc(&desc, 'toTy', &result) == errAECoercionFail);
	CHECK(AEGetCoercionHandler('frmD', 'toTy', &handler, &refcon, &isDesc, false) == errAEHandlerNotFound);
	CHECK(g_coercions == 1);
	AEDisposeDesc(&desc);

	// A pointer handler for any source type
	CHECK(AEInstallCoercionHandler(typeWildCard, 'toTy', (AECoercionHandlerUPP) coerceFromPtr, 0, false, false) == noErr);
	CHECK(AECoercePtr('frmP', "abcd", 4, 'toTy', &result) == noErr);
	CHECK(AEGetDescData(&result, text, 4) == noErr && memcmp(text, "ptr!", 4) == 0);
	AEDisposeDesc(&result);
	CHECK(AERemoveCoercionHandler(typeWildCard, 'toTy', NULL, false) == noErr);
}

static void test_arrays(void)
{
	// Three items of three bytes: word aligned in a data array, adjacent in a packed one
	static const char aligned[] = { 'a', 'b', 'c', 0, 'd', 'e', 'f', 0, 'g', 'h', 'i', 0 };
	static const char packed[] = "abcdefghi";
	char out[16];
	AEDescList list;
	DescType type;
	Size size;
	long count, items;

	CHECK(AECreateList(NULL, 0, false, &list) == noErr);
	CHECK(AEPutArray(&list, kAEDataArray, (const AEArrayData*) aligned, 'blob', 3, 3) == noErr);
	CHECK(AECountItems(&list, &items) == noErr && items == 3);
	memset(out, 0, sizeof(out));
	CHECK(AEGetArray(&list, kAEDataArray, (AEArrayDataPointer) out, sizeof(out), &type, &size, &count) == noErr);
	CHECK(type == 'blob' && size == 3 && count == 3 && memcmp(out, aligned, 11) == 0);

	// The array replaces the items of the list
	CHECK(AEPutArray(&list, kAEPackedArray, (const AEArrayData*) packed, 'blob', 3, 3) == noErr);
	CHECK(AECountItems(&list, &items) == noErr && items == 3);
	memset(out, 0, sizeof(out));
	CHECK(AEGetArray(&list, kAEPackedArray, (AEArrayDataPointer) out, sizeof(out), &type, &size, &count) == noErr);
	CHECK(type == 'blob' && size == 3 && count == 3 && memcmp(out, packed, 9) == 0);
	CHECK(AEGetArray(&list, kAEPackedArray, (AEArrayDataPointer) out, 7, &type, &size, &count) == noErr && count == 2);
	AEDisposeDesc(&list);
}

int main(void)
{
	long version = 0;

	test_current_event();
	test_coercion_handlers();
	test_arrays();
	CHECK(AEManagerInfo(keyAEVersion, &version) == noErr && version != 0);
	printf("%s\n", g_failures ? "FAILED" : "PASSED");
	return g_failures != 0;
}
