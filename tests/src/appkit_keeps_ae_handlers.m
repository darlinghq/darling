// Copyright (C) 2026 Lubos Dolezel
//
// AppKit: the standard Apple event handlers (open and print documents, open and reopen application, get URL) that the
// application object installs do not replace a handler the program installed for the same event before the application
// object was made, as a program that mixes toolkits has (a Carbon program that uses Navigation Services makes the
// application object for the file panel). An event without a handler of the program gets the standard one.
// (Apple Event Manager Reference: AEInstallEventHandler, AEGetEventHandler; NSApplication.)
#import <AppKit/AppKit.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_calls;

static OSErr programHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	g_calls += refcon == (SRefCon) 0x1234 ? 1 : 100;
	return noErr;
}

int main(void)
{
	@autoreleasepool {
		AEEventHandlerUPP handler = NULL;
		SRefCon refcon = 0;

		CHECK(AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, NewAEEventHandlerUPP(programHandler), (SRefCon) 0x1234, false) == noErr);
		CHECK(AEGetEventHandler(kCoreEventClass, kAEOpenApplication, &handler, &refcon, false) == errAEHandlerNotFound);

		[NSApplication sharedApplication];

		// The program's handler stays, with its reference constant
		CHECK(AEGetEventHandler(kCoreEventClass, kAEOpenDocuments, &handler, &refcon, false) == noErr);
		CHECK(handler == programHandler && refcon == (SRefCon) 0x1234);
		// An event that the program has no handler for gets the standard one
		handler = NULL;
		CHECK(AEGetEventHandler(kCoreEventClass, kAEOpenApplication, &handler, &refcon, false) == noErr && handler != NULL);
		CHECK(handler != programHandler);
		CHECK(AEGetEventHandler(kCoreEventClass, kAEPrintDocuments, &handler, &refcon, false) == noErr);

		// The event of the program reaches its handler
		AEDesc address, event;
		pid_t pid = getpid();

		CHECK(AECreateDesc(typeKernelProcessID, &pid, sizeof(pid), &address) == noErr);
		CHECK(AECreateAppleEvent(kCoreEventClass, kAEOpenDocuments, &address, kAutoGenerateReturnID, kAnyTransactionID, &event) == noErr);
		CHECK(AESendMessage(&event, NULL, kAENoReply, kAEDefaultTimeout) == noErr);
		CHECK(g_calls == 1);
		AEDisposeDesc(&event);
		AEDisposeDesc(&address);
	}
	printf(g_failures ? "FAIL appkit_keeps_ae_handlers\n" : "PASS appkit_keeps_ae_handlers\n");
	return g_failures != 0;
}
