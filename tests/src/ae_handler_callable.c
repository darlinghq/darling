// Copyright (C) 2026 Lubos Dolezel
//
// A procedure pointer a PEF program gives to the Apple Event Manager is a routine descriptor or a transition vector, not a function
// (Inside Macintosh: PowerPC System Software, Mixed Mode Manager). The Apple Event Manager calls its handlers through the
// converter the launcher installs (_MixedModeSetCallableHook). Here the converter turns two addresses of data into functions.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

struct MixedModeCallableHook
{
	void* ctx;
	void* (*callable)(void* ctx, void* proc);
};
extern void _MixedModeSetCallableHook(const struct MixedModeCallableHook* hook);

static int failures = 0, handled = 0, coerced = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static int fakeHandler, fakeCoercion, fakeAccessor, fakeCount, fakeGrow, fakeCompletion;
static int accessed = 0, completed = 0;

static OSErr handler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	handled++;
	return noErr;
}

static OSErr coercion(const AEDesc* from, DescType to, SRefCon refcon, AEDesc* result)
{
	coerced++;
	return AECreateDesc(to, "x", 1, result);
}

static OSErr accessor(DescType wanted, const AEDesc* container, DescType containerClass, DescType form, const AEDesc* data,
	AEDesc* value, SRefCon refcon)
{
	accessed++;
	return noErr;
}

static OSErr countProc(DescType wanted, DescType containerClass, const AEDesc* container, long* result)
{
	*result = 42;
	return noErr;
}

static long growZone(Size needed)
{
	return 7;
}

static void completion(void* block)
{
	completed++;
}

static void* callable(void* ctx, void* proc)
{
	if (proc == &fakeHandler)
		return (void*) handler;
	if (proc == &fakeCoercion)
		return (void*) coercion;
	if (proc == &fakeAccessor)
		return (void*) accessor;
	if (proc == &fakeCount)
		return (void*) countProc;
	if (proc == &fakeGrow)
		return (void*) growZone;
	if (proc == &fakeCompletion)
		return (void*) completion;
	return proc;
}

int main(void)
{
	struct MixedModeCallableHook hook = { NULL, callable };
	_MixedModeSetCallableHook(&hook);

	CHECK(AEInstallEventHandler('tSt1', 'tSt2', (AEEventHandlerUPP) &fakeHandler, 0, false) == noErr);
	pid_t self = getpid();
	AEAddressDesc target;
	AppleEvent event, reply;
	CHECK(AECreateDesc(typeKernelProcessID, &self, sizeof(self), &target) == noErr);
	CHECK(AECreateAppleEvent('tSt1', 'tSt2', &target, kAutoGenerateReturnID, kAnyTransactionID, &event) == noErr);
	CHECK(AESendMessage(&event, &reply, kAEWaitReply, kAEDefaultTimeout) == noErr);
	CHECK(handled == 1);

	AEDesc from, to;
	CHECK(AEInstallCoercionHandler('tSt3', 'tSt4', (AECoercionHandlerUPP) &fakeCoercion, 0, true, false) == noErr);
	CHECK(AECreateDesc('tSt3', "y", 1, &from) == noErr);
	CHECK(AECoerceDesc(&from, 'tSt4', &to) == noErr);
	CHECK(coerced == 1);

	AEDesc token;
	CHECK(AEInstallObjectAccessor('tSt5', 'tSt3', (OSLAccessorUPP) &fakeAccessor, 0, false) == noErr);
	CHECK(AECallObjectAccessor('tSt5', &from, 'tSt3', 'name', &from, &token) == noErr);
	CHECK(accessed == 1);
	long count = 0;
	CHECK(InvokeOSLCountUPP('tSt5', 'tSt3', &from, &count, (OSLCountUPP) &fakeCount) == noErr);
	CHECK(count == 42);

	CHECK(InvokeGrowZoneUPP(1, (GrowZoneUPP) &fakeGrow) == 7);

	// The File Manager's asynchronous calls run the completion routine of the parameter block
	FSForkIOParam pb;
	memset(&pb, 0, sizeof(pb));
	pb.forkRefNum = -1;
	pb.ioCompletion = (IOCompletionUPP) &fakeCompletion;
	PBReadForkAsync(&pb);
	CHECK(completed == 1);

	if (failures)
		return 1;
	printf("PASS ae_handler_callable\n");
	return 0;
}
