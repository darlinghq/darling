// Copyright (C) 2026 Lubos Dolezel
//
// AE: an event addressed with a process serial number (typeProcessSerialNumber). A program that sends an
// event to itself, as a classic program does to open documents, addresses it with the serial number of its own
// process; the event runs the handler in the calling thread. The serial number kCurrentProcess names the sender,
// kNoProcess and kSystemProcess name no application (procNotFound), a malformed address is errAEWrongDataType.
// Contract: Apple Event Manager Reference (AECreateDesc, typeProcessSerialNumber, AESend), Processes.
#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#define kClass 'tstC'
#define kID 'tstI'

static int g_calls;

static OSErr handler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	g_calls++;
	return noErr;
}

static OSStatus sendTo(DescType type, const void* data, Size size)
{
	AEDesc address = { typeNull, NULL }, event = { typeNull, NULL };
	OSStatus status;

	if (AECreateDesc(type, data, size, &address) != noErr)
		return paramErr;
	if (AECreateAppleEvent(kClass, kID, &address, kAutoGenerateReturnID, kAnyTransactionID, &event) != noErr)
		return paramErr;
	status = AESend(&event, NULL, kAENoReply, kAENormalPriority, kAEDefaultTimeout, NULL, NULL);
	AEDisposeDesc(&event);
	AEDisposeDesc(&address);
	return status;
}

int main(void)
{
	ProcessSerialNumber self, none = { 0, kNoProcess }, system = { 0, kSystemProcess }, current = { 0, kCurrentProcess };
	UInt32 shortData = 0;

	CHECK(AEInstallEventHandler(kClass, kID, NewAEEventHandlerUPP(handler), 0, false) == noErr);
	CHECK(GetCurrentProcess(&self) == noErr);

	// The serial number of the process itself
	CHECK(sendTo(typeProcessSerialNumber, &self, sizeof(self)) == noErr && g_calls == 1);
	// kCurrentProcess: the sender
	CHECK(sendTo(typeProcessSerialNumber, &current, sizeof(current)) == noErr && g_calls == 2);
	// No application
	CHECK(sendTo(typeProcessSerialNumber, &none, sizeof(none)) == procNotFound && g_calls == 2);
	CHECK(sendTo(typeProcessSerialNumber, &system, sizeof(system)) == procNotFound && g_calls == 2);
	// A serial number that is not one
	CHECK(sendTo(typeProcessSerialNumber, &shortData, sizeof(shortData)) == errAEWrongDataType && g_calls == 2);

	printf(g_failures ? "FAIL ae_send_psn_target\n" : "PASS ae_send_psn_target\n");
	return g_failures != 0;
}
