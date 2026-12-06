/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The x86_64 side of ppc_ae (ae.c): answers 'TEST'/'ECHO' with "echo: <text>" and data of the types the Apple Event
 * Manager flips between byte orders (and of a type of its own, with a flipper installed), counts 'TEST'/'NORE', then
 * sends 'TEST'/'BACK' to its parent and checks the reply. Exits with 0 when the reply was right and NORE came,
 * 1 otherwise, 2 when nothing happened within a minute.
 */

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int g_result = 2;
static int g_noReplyCount;

static void copyText(const AppleEvent* event, char* buffer, size_t size)
{
	DescType type;
	Size actual = 0;
	buffer[0] = 0;
	if (AEGetParamPtr(event, keyDirectObject, typeUTF8Text, &type, buffer, size - 1, &actual) == noErr)
		buffer[actual < (Size) size ? actual : (Size) size - 1] = 0;
}

static void callBack(CFRunLoopTimerRef timer, void* info)
{
	AEAddressDesc target;
	AppleEvent event, reply;
	SInt32 parent = getppid();
	char text[256] = "";

	AEInitializeDesc(&reply);
	AECreateDesc(typeKernelProcessID, &parent, sizeof(parent), &target);
	AECreateAppleEvent('TEST', 'BACK', &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	AEDisposeDesc(&target);
	AEPutParamPtr(&event, keyDirectObject, typeUTF8Text, "from x86_64", 11);
	OSStatus status = AESendMessage(&event, &reply, kAEWaitReply, 30 * 60);
	copyText(&reply, text, sizeof(text));
	printf("ae_peer: BACK: %d, reply \"%s\", NORE %d\n", (int) status, text, g_noReplyCount);
	g_result = (status == noErr && strcmp(text, "back: from x86_64") == 0 && g_noReplyCount == 1) ? 0 : 1;
	AEDisposeDesc(&event);
	AEDisposeDesc(&reply);
	CFRunLoopStop(CFRunLoopGetMain());
}

// 'Cust': two 32-bit numbers, flipped between byte orders by the flipper installed for it
static OSStatus flipCust(uint32_t domain, uint32_t type, int16_t id, void* data, unsigned long length, Boolean isNative,
	void* opaque)
{
	UInt32* words = (UInt32*) data;
	for (unsigned long i = 0; i < length / 4; i++)
		words[i] = Endian32_Swap(words[i]);
	return noErr;
}

static OSErr echoHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	char text[256], answer[300];
	copyText(event, text, sizeof(text));
	snprintf(answer, sizeof(answer), "echo: %s", text);
	AEPutParamPtr(reply, keyDirectObject, typeUTF8Text, answer, strlen(answer));

	// The sender's 'Cust' data, as this process reads it, and data of standard types
	UInt32 cust[2] = { 0, 0 };
	DescType type;
	Size size = 0;
	AEGetParamPtr(event, 'cust', 'Cust', &type, cust, sizeof(cust), &size);
	SInt32 sum = (SInt32) (cust[0] * 10 + cust[1]);
	AEPutParamPtr(reply, 'sum ', typeSInt32, &sum, sizeof(sum));
	SInt32 number = 0x01020304;
	AEPutParamPtr(reply, 'numb', typeSInt32, &number, sizeof(number));
	double real = 2.5;
	AEPutParamPtr(reply, 'real', typeIEEE64BitFloatingPoint, &real, sizeof(real));
	UniChar unicode[] = { 'h', 0xe9 };
	AEPutParamPtr(reply, 'utxt', typeUnicodeText, unicode, sizeof(unicode));
	return noErr;
}

static OSErr noReplyHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	g_noReplyCount++;
	// The parent waits for nothing from this one; BACK goes once it is in.
	CFRunLoopTimerRef timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 0.2, 0, 0, 0, callBack, NULL);
	CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
	CFRelease(timer);
	return noErr;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	CoreEndianInstallFlipper(kCoreEndianAppleEventManagerDomain, 'Cust', flipCust, NULL);
	AEInstallEventHandler('TEST', 'ECHO', NewAEEventHandlerUPP(echoHandler), 0, false);
	AEInstallEventHandler('TEST', 'NORE', NewAEEventHandlerUPP(noReplyHandler), 0, false);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 60, false);
	return g_result;
}
